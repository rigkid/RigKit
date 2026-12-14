#include "SchDoc.h"

#include "SchInternal.h"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {

using namespace sch;

std::string canonicalPath(const std::string& path) {
	namespace fs = std::filesystem;
	std::error_code ec;
	fs::path canon = fs::weakly_canonical(fs::path(path), ec);
	if (ec) {
		canon = fs::absolute(fs::path(path), ec).lexically_normal();
	}
	return canon.string();
}

bool fileExists(const std::filesystem::path& p) {
	std::error_code ec;
	return std::filesystem::is_regular_file(p, ec);
}

std::string findProjectRootSch(const std::string& anyPath) {
	namespace fs = std::filesystem;
	fs::path dir = fs::path(anyPath).parent_path();
	for (int up = 0; up < 4 && !dir.empty(); ++up) {
		std::error_code ec;
		for (const auto& ent : fs::directory_iterator(dir, ec)) {
			if (ent.path().extension() != ".kicad_pro") {
				continue;
			}
			fs::path sch = ent.path();
			sch.replace_extension(".kicad_sch");
			if (fileExists(sch)) {
				return canonicalPath(sch.string());
			}
		}
		if (!dir.has_parent_path() || dir == dir.parent_path()) {
			break;
		}
		dir = dir.parent_path();
	}
	return canonicalPath(anyPath);
}

std::string expandMod(std::string file, const std::filesystem::path& projectDir) {
	const std::string token = "${KIPRJMOD}";
	const auto at = file.find(token);
	if (at == std::string::npos) {
		return file;
	}
	std::string rest = file.substr(at + token.size());
	while (!rest.empty() && (rest[0] == '/' || rest[0] == '\\')) {
		rest.erase(rest.begin());
	}
	return (projectDir / rest).string();
}

std::string resolveSheetFile(const std::string& hostSheet, const std::string& file,
							 const std::filesystem::path& projectDir) {
	namespace fs = std::filesystem;
	const std::string expanded = expandMod(file, projectDir);
	fs::path rel(expanded);
	fs::path full = rel.is_absolute() ? rel : fs::path(hostSheet).parent_path() / rel;
	return canonicalPath(full.string());
}

bool quotedProp(const std::string& line, const char* key, std::string& out) {
	const std::string needle = std::string("(property \"") + key + "\" \"";
	const auto at = line.find(needle);
	if (at == std::string::npos) {
		return false;
	}
	out.clear();
	for (size_t i = at + needle.size(); i < line.size(); ++i) {
		if (line[i] == '"') {
			return true;
		}
		if (line[i] == '\\' && i + 1 < line.size()) {
			out.push_back(line[++i]);
			continue;
		}
		out.push_back(line[i]);
	}
	return false;
}

struct ChildRef {
	std::string name;
	std::string file;
};

std::vector<ChildRef> scanChildSheets(const std::filesystem::path& file) {
	std::vector<ChildRef> out;
	std::ifstream in{file};
	if (!in) {
		return out;
	}
	std::vector<std::string> names;
	std::vector<std::string> files;
	std::string line;
	while (std::getline(in, line)) {
		std::string value;
		if (quotedProp(line, "Sheetname", value)) {
			names.push_back(value);
		}
		if (quotedProp(line, "Sheetfile", value)) {
			files.push_back(value);
		}
	}
	const size_t n = (std::min)(names.size(), files.size());
	out.reserve(n);
	for (size_t i = 0; i < n; ++i) {
		if (!files[i].empty()) {
			out.push_back({names[i].empty() ? files[i] : names[i], files[i]});
		}
	}
	return out;
}

void walkSheets(const std::string& path, const std::string& name, int depth,
				const std::filesystem::path& projectDir, std::vector<std::string>& chain,
				std::vector<SheetLink>& out) {
	if (depth > 16 || out.size() > 200) {
		return;
	}
	const std::string key = canonicalPath(path);
	for (const std::string& seen : chain) {
		if (seen == key) {
			return;
		}
	}
	std::string label = name.empty() ? std::filesystem::path(key).stem().string() : name;
	out.push_back({label, key, depth});
	if (!fileExists(key)) {
		return;
	}
	chain.push_back(key);
	for (const ChildRef& childRef : scanChildSheets(key)) {
		const std::string childPath = resolveSheetFile(key, childRef.file, projectDir);
		walkSheets(childPath, childRef.name, depth + 1, projectDir, chain, out);
	}
	chain.pop_back();
}

std::vector<SheetLink> buildSheetTree(const std::string& anyPath) {
	std::vector<SheetLink> out;
	if (anyPath.empty()) {
		return out;
	}
	const std::string root = findProjectRootSch(anyPath);
	const auto projectDir = std::filesystem::path(root).parent_path();
	std::vector<std::string> chain;
	const std::string rootName = std::filesystem::path(root).stem().string();
	walkSheets(root, rootName, 0, projectDir, chain, out);
	return out;
}

void readPage(SchSheet& d) {
	const Sexpr* paper = child(d.root, "paper");
	if (!paper) {
		return;
	}
	const std::string name = nth(*paper, 1);
	if (paper->kids.size() >= 4 && !paper->kids[2].list && !paper->kids[3].list) {
		d.pageW = nthf(*paper, 2);
		d.pageH = nthf(*paper, 3);
		return;
	}
	d.pageW = paperW(name);
	d.pageH = paperH(name);
}

bool loadSheet(SchSheet& d, const std::string& path) {
	d.error.clear();
	d.path = canonicalPath(path);
	d.drag = {};
	d.selected = nullptr;
	d.place = {};
	d.byId.clear();
	d.libUri.clear();
	d.libByPath.clear();
	d.libStorage.clear();
	d.backedUp = false;
	std::ifstream in(std::filesystem::path(d.path), std::ios::binary);
	if (!in) {
		d.error = "could not open " + path;
		return false;
	}
	std::stringstream buf;
	buf << in.rdbuf();
	d.bytes = buf.str();
	size_t i = 0;
	if (d.bytes.size() >= 3 && static_cast<unsigned char>(d.bytes[0]) == 0xEF) {
		i = 3;
	}
	bool ok = true;
	d.root = parseSexpr(d.bytes, i, ok);
	if (!ok || !headed(d.root, "kicad_sch")) {
		d.error = "not a kicad_sch: " + path;
		return false;
	}
	readPage(d);
	loadTables(d, std::filesystem::path(d.path).parent_path().string());
	indexEmbedded(d);
	int symbols = 0;
	int fetched = 0;
	for (Sexpr& c : d.root.kids) {
		if (!headed(c, "symbol")) {
			continue;
		}
		++symbols;
		const Sexpr* id = child(c, "lib_id");
		if (!id) {
			continue;
		}
		const std::string libId = nth(*id, 1);
		if (!d.byId.count(libId)) {
			if (resolveId(d, libId)) {
				++fetched;
			}
		}
	}
	spdlog::info("sheet {}  {} x {} mm  {} symbols  {} from libraries  grid {} mm", d.path, d.pageW,
				 d.pageH, symbols, fetched, d.gridMm);
	return true;
}

} // namespace

namespace sch {

std::string pathStem(const std::string& path) {
	return std::filesystem::path(path).stem().string();
}

std::string sheetFileAt(const SchSheet& d, float kx, float ky) {
	if (d.path.empty()) {
		return {};
	}
	const auto projectDir = std::filesystem::path(findProjectRootSch(d.path)).parent_path();
	std::string found;
	for (const Sexpr& c : d.root.kids) {
		if (!headed(c, "sheet")) {
			continue;
		}
		const Sexpr* at = child(c, "at");
		const Sexpr* size = child(c, "size");
		if (!at || !size) {
			continue;
		}
		const float x = nthf(*at, 1);
		const float y = nthf(*at, 2);
		const float w = nthf(*size, 1);
		const float h = nthf(*size, 2);
		if (kx < x || kx > x + w || ky > y || ky < y - h) {
			continue;
		}
		const std::string file = sheetProp(c, "Sheetfile");
		if (!file.empty()) {
			found = resolveSheetFile(d.path, file, projectDir);
		}
	}
	return found;
}

} // namespace sch

SchDoc::SchDoc() : m(std::make_unique<SchSheet>()), n(std::make_unique<SchNav>()) {}

SchDoc::~SchDoc() = default;

bool SchDoc::load(const std::string& path) {
	n->cache.clear();
	n->stack.clear();
	n->rows.clear();
	n->open = false;
	n->index = 0;
	if (!loadSheet(*m, path)) {
		return false;
	}
	m->gridMm = n->gridMm;
	n->stack.push_back(m->path);
	return true;
}

bool SchDoc::save(const std::string& path) {
	if (!headed(m->root, "kicad_sch")) {
		m->error = "nothing loaded";
		return false;
	}
	namespace fs = std::filesystem;
	const fs::path dest(path.empty() ? m->path : path);
	if (!m->backedUp && !m->bytes.empty()) {
		const fs::path bak = dest.string() + ".bak";
		std::error_code ec;
		if (!fs::exists(bak, ec)) {
			std::ofstream out(bak, std::ios::binary);
			out << m->bytes;
		}
		m->backedUp = true;
	}
	std::ofstream out(dest, std::ios::binary);
	if (!out) {
		m->error = "could not write " + dest.string();
		return false;
	}
	printSexpr(out, m->root, 0);
	out << '\n';
	m->path = dest.string();
	spdlog::info("wrote {}", m->path);
	return true;
}

const std::string& SchDoc::path() const {
	return m->path;
}

const std::string& SchDoc::error() const {
	return m->error;
}

float SchDoc::pageW() const {
	return m->pageW;
}

float SchDoc::pageH() const {
	return m->pageH;
}

float SchDoc::grid() const {
	return m->gridMm;
}

void SchDoc::setGrid(float mm) {
	if (mm > 0.f) {
		m->gridMm = mm;
		n->gridMm = mm;
	}
}

void SchDoc::refreshSheetList() {
	n->rows = buildSheetTree(m->path);
	const std::string here = m->path;
	n->index = 0;
	for (int i = 0; i < static_cast<int>(n->rows.size()); ++i) {
		if (n->rows[static_cast<size_t>(i)].path == here) {
			n->index = i;
			break;
		}
	}
}

bool SchDoc::showSheet(const std::string& path, bool push) {
	const std::string key = canonicalPath(path);
	if (key.empty()) {
		m->error = "missing sheet path";
		return false;
	}
	if (m->path == key && headed(m->root, "kicad_sch")) {
		return true;
	}
	std::unique_ptr<SchSheet> next;
	auto it = n->cache.find(key);
	if (it != n->cache.end()) {
		next = std::move(it->second);
		n->cache.erase(it);
	} else {
		next = std::make_unique<SchSheet>();
		next->gridMm = n->gridMm;
		if (!loadSheet(*next, key)) {
			m->error = next->error;
			return false;
		}
	}
	next->gridMm = n->gridMm;
	if (!m->path.empty() && headed(m->root, "kicad_sch")) {
		auto parked = std::move(m);
		n->cache[parked->path] = std::move(parked);
	}
	m = std::move(next);
	if (push && (n->stack.empty() || n->stack.back() != m->path)) {
		n->stack.push_back(m->path);
	}
	n->refit = true;
	if (n->open) {
		refreshSheetList();
	}
	spdlog::info("opened {}", std::filesystem::path(m->path).filename().string());
	return true;
}

bool SchDoc::openSheet(const std::string& path) {
	return showSheet(path, true);
}

bool SchDoc::goBack() {
	if (n->stack.size() < 2) {
		return false;
	}
	const std::string prev = n->stack[n->stack.size() - 2];
	if (!showSheet(prev, false)) {
		return false;
	}
	n->stack.pop_back();
	spdlog::info("back to {}", std::filesystem::path(m->path).filename().string());
	return true;
}

void SchDoc::toggleSheets() {
	n->open = !n->open;
	if (!n->open) {
		return;
	}
	m->place.open = false;
	refreshSheetList();
	spdlog::info("{} sheets in this project", n->rows.size());
}

bool SchDoc::sheetsOpen() const {
	return n->open;
}

void SchDoc::moveSheet(int delta) {
	if (n->rows.empty() || delta == 0) {
		return;
	}
	const int count = static_cast<int>(n->rows.size());
	int i = n->index + delta;
	if (i < 0) {
		i = count - 1;
	}
	if (i >= count) {
		i = 0;
	}
	n->index = i;
}

void SchDoc::confirmSheet() {
	if (n->rows.empty()) {
		n->open = false;
		return;
	}
	const SheetLink& link = n->rows[static_cast<size_t>(n->index)];
	n->open = false;
	if (link.path == m->path) {
		return;
	}
	if (!openSheet(link.path)) {
		spdlog::error("{}", m->error);
	}
}

bool SchDoc::pressSheets(float sx, float sy) {
	if (!n->open) {
		return false;
	}
	const int vis = navVisible(*n);
	const float h = n->rowH * static_cast<float>(vis + 2);
	const bool inside =
		sx >= n->panelX && sx <= n->panelX + n->panelW && sy >= n->panelY && sy <= n->panelY + h;
	if (!inside) {
		n->open = false;
		return true;
	}
	const int row = static_cast<int>((sy - n->panelY) / n->rowH);
	const int hit = navFirst(*n) + (row - 1);
	if (row >= 1 && row < vis + 1 && hit >= 0 && hit < static_cast<int>(n->rows.size())) {
		n->index = hit;
		confirmSheet();
	}
	return true;
}

bool SchDoc::consumeRefit() {
	const bool fit = n->refit;
	n->refit = false;
	return fit;
}

bool SchDoc::hierarchySmoke() {
	const std::string home = m->path;
	const int symbols = countSymbols(m->root);
	if (m->symbolDir.empty()) {
		spdlog::info("no KiCad install - hierarchy probe skipped");
		return true;
	}
	const auto demo = std::filesystem::path(m->symbolDir).parent_path() / "demos" /
					  "complex_hierarchy" / "complex_hierarchy.kicad_sch";
	if (!fileExists(demo)) {
		spdlog::info("hierarchy demo not installed - probe skipped");
		return true;
	}
	if (!openSheet(demo.string())) {
		return false;
	}
	const std::vector<SheetLink> tree = buildSheetTree(m->path);
	int children = 0;
	std::string childPath;
	std::string childName;
	for (const SheetLink& link : tree) {
		if (link.depth < 1) {
			continue;
		}
		++children;
		if (childPath.empty()) {
			childPath = link.path;
			childName = link.name;
		}
	}
	if (children < 2 || childPath.empty()) {
		m->error = "hierarchy demo did not list its child sheets";
		return false;
	}
	const std::string hit = sheetFileAt(*m, 90.f, 90.f);
	if (hit.empty() || std::filesystem::path(hit).filename() != "ampli_ht.kicad_sch") {
		m->error = "click on the ampli sheet did not resolve ampli_ht.kicad_sch";
		return false;
	}
	if (!openSheet(childPath)) {
		return false;
	}
	if (std::filesystem::path(m->path).filename() != "ampli_ht.kicad_sch") {
		m->error = "opened " + m->path + " instead of ampli_ht.kicad_sch";
		return false;
	}
	if (!goBack() || std::filesystem::path(m->path).filename() != "complex_hierarchy.kicad_sch") {
		m->error = "back from a child did not return to the root sheet";
		return false;
	}
	if (!goBack() || m->path != home) {
		m->error = "back from the demo did not return to the open sheet";
		return false;
	}
	if (countSymbols(m->root) != symbols) {
		m->error = "leaving a sheet and coming back dropped edits";
		return false;
	}
	spdlog::info("hierarchy ok - {} ({} child sheets, first {})", demo.filename().string(),
				 children, childName);
	return true;
}
