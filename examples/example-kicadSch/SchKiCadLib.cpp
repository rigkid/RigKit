#include "SchInternal.h"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace sch {

namespace {

bool isDir(const std::filesystem::path& p) {
	std::error_code ec;
	return std::filesystem::is_directory(p, ec);
}

std::string findSymbolDir() {
	const char* vars[] = {"KICAD10_SYMBOL_DIR", "KICAD9_SYMBOL_DIR", "KICAD8_SYMBOL_DIR",
						  "KICAD_SYMBOL_DIR"};
	for (const char* v : vars) {
		if (const char* e = std::getenv(v)) {
			if (isDir(e)) {
				return e;
			}
		}
	}
#ifdef _WIN32
	if (const char* pf = std::getenv("ProgramFiles")) {
		std::error_code ec;
		const std::filesystem::path root = std::filesystem::path(pf) / "KiCad";
		if (isDir(root)) {
			for (const auto& ent : std::filesystem::directory_iterator(root, ec)) {
				const auto sym = ent.path() / "share" / "kicad" / "symbols";
				if (isDir(sym)) {
					return sym.string();
				}
			}
		}
	}
#else
	if (isDir("/usr/share/kicad/symbols")) {
		return "/usr/share/kicad/symbols";
	}
#endif
	return {};
}

std::string expandUri(const std::string& uri, const std::string& symbolDir) {
	std::string out;
	for (size_t i = 0; i < uri.size(); ++i) {
		if (uri[i] == '$' && i + 1 < uri.size() && uri[i + 1] == '{') {
			const auto end = uri.find('}', i + 2);
			if (end == std::string::npos) {
				out.push_back(uri[i]);
				continue;
			}
			const std::string var = uri.substr(i + 2, end - (i + 2));
			if (const char* env = std::getenv(var.c_str()); env && env[0]) {
				out += env;
			} else if (var.find("SYMBOL_DIR") != std::string::npos) {
				out += symbolDir;
			}
			i = end;
			continue;
		}
		out.push_back(uri[i]);
	}
	return out;
}

void readTable(const std::filesystem::path& table, const std::string& symbolDir,
			   std::unordered_map<std::string, std::string>& uris) {
	std::error_code ec;
	if (!std::filesystem::is_regular_file(table, ec)) {
		return;
	}
	std::ifstream in(table, std::ios::binary);
	if (!in) {
		return;
	}
	std::stringstream buf;
	buf << in.rdbuf();
	std::string text = buf.str();
	size_t i = 0;
	if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) {
		i = 3;
	}
	bool ok = true;
	Sexpr root = parseSexpr(text, i, ok);
	if (!ok) {
		return;
	}
	for (const Sexpr& c : root.kids) {
		if (!headed(c, "lib")) {
			continue;
		}
		const Sexpr* name = child(c, "name");
		const Sexpr* uri = child(c, "uri");
		if (!name || !uri) {
			continue;
		}
		const std::string nick = nth(*name, 1);
		if (nick.empty() || uris.count(nick)) {
			continue;
		}
		uris.emplace(nick, expandUri(nth(*uri, 1), symbolDir));
	}
}

Sexpr* loadLibFile(SchSheet& d, const std::string& path) {
	if (path.empty()) {
		return nullptr;
	}
	if (auto it = d.libByPath.find(path); it != d.libByPath.end()) {
		return it->second;
	}
	std::ifstream in(std::filesystem::path(path), std::ios::binary);
	if (!in) {
		spdlog::warn("symbol library missing: {}", path);
		return nullptr;
	}
	std::stringstream buf;
	buf << in.rdbuf();
	std::string text = buf.str();
	size_t i = 0;
	bool ok = true;
	Sexpr parsed = parseSexpr(text, i, ok);
	if (!ok || !parsed.list) {
		spdlog::warn("symbol library did not parse: {}", path);
		return nullptr;
	}
	d.libStorage.push_back(std::move(parsed));
	Sexpr* stored = &d.libStorage.back();
	d.libByPath.emplace(path, stored);
	return stored;
}

void emitPoly(Out& o, std::vector<glm::vec2> pts, float w, int fill) {
	if (pts.size() < 2) {
		return;
	}
	if (fill && o.poly) {
		o.poly(pts, w, fill);
	}
	if (o.line) {
		for (size_t i = 1; i < pts.size(); ++i) {
			o.line(pts[i - 1].x, pts[i - 1].y, pts[i].x, pts[i].y, w);
		}
	}
}

void emitArc(Out& o, float ax, float ay, float bx, float by, float cx, float cy, float w) {
	const float d = 2.f * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
	if (std::fabs(d) < 1e-6f) {
		if (o.line) {
			o.line(ax, ay, bx, by, w);
			o.line(bx, by, cx, cy, w);
		}
		return;
	}
	const float a2 = ax * ax + ay * ay;
	const float b2 = bx * bx + by * by;
	const float c2 = cx * cx + cy * cy;
	const float ux = (a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by)) / d;
	const float uy = (a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax)) / d;
	auto ang = [&](float x, float y) { return std::atan2(y - uy, x - ux); };
	auto norm = [](float a) {
		const float pi2 = kPi * 2.f;
		while (a < 0.f) {
			a += pi2;
		}
		while (a >= pi2) {
			a -= pi2;
		}
		return a;
	};
	const float as = ang(ax, ay);
	const float am = ang(bx, by);
	const float ae = ang(cx, cy);
	const float dse = norm(ae - as);
	float sweep = dse;
	if (norm(am - as) > dse) {
		sweep = dse - kPi * 2.f;
	}
	std::vector<glm::vec2> pts;
	constexpr int kN = 16;
	pts.reserve(kN + 1);
	const float r = std::hypot(ax - ux, ay - uy);
	for (int i = 0; i <= kN; ++i) {
		const float t = as + sweep * (static_cast<float>(i) / kN);
		pts.push_back({ux + r * std::cos(t), uy + r * std::sin(t)});
	}
	emitPoly(o, std::move(pts), w, 0);
}

void emitBezier(Out& o, const std::vector<glm::vec2>& p, float w) {
	if (p.size() < 4) {
		emitPoly(o, p, w, 0);
		return;
	}
	std::vector<glm::vec2> pts;
	constexpr int kN = 12;
	for (int i = 0; i <= kN; ++i) {
		const float t = static_cast<float>(i) / kN;
		const float u = 1.f - t;
		pts.push_back(u * u * u * p[0] + 3.f * u * u * t * p[1] + 3.f * u * t * t * p[2] +
					  t * t * t * p[3]);
	}
	emitPoly(o, std::move(pts), w, 0);
}

int rankName(const std::string& lowerName, const std::string& rest) {
	if (rest.empty()) {
		return 1;
	}
	if (lowerName == rest) {
		return 0;
	}
	if (lowerName.compare(0, rest.size(), rest) == 0) {
		return 1;
	}
	if (lowerName.find(rest) != std::string::npos) {
		return 2;
	}
	return 3;
}

bool topLevelSymbol(const std::string& line, std::string& name) {
	if (line.size() < 12 || line[0] != '\t' || line[1] == '\t') {
		return false;
	}
	static const char head[] = "(symbol \"";
	constexpr size_t hlen = sizeof(head) - 1;
	if (line.compare(1, hlen, head) != 0) {
		return false;
	}
	name.clear();
	for (size_t i = 1 + hlen; i < line.size(); ++i) {
		if (line[i] == '"') {
			return !name.empty();
		}
		if (line[i] == '\\' && i + 1 < line.size()) {
			name.push_back(line[++i]);
			continue;
		}
		name.push_back(line[i]);
	}
	return false;
}

void scanSymbolNames(const std::string& path, std::vector<std::string>& out) {
	std::ifstream in{std::filesystem::path(path)};
	if (!in) {
		return;
	}
	std::string line;
	while (std::getline(in, line)) {
		std::string name;
		if (topLevelSymbol(line, name)) {
			out.push_back(std::move(name));
		}
	}
}

std::string canonicalNick(const SchSheet& d, const std::string& typed) {
	const std::string low = lowerStr(typed);
	for (const std::string& n : d.place.nicks) {
		if (lowerStr(n) == low) {
			return n;
		}
	}
	return {};
}

void ensureNames(SchSheet& d, const std::string& nick) {
	if (d.place.names.count(nick)) {
		return;
	}
	std::vector<std::string> out;
	auto uit = d.libUri.find(nick);
	if (uit != d.libUri.end()) {
		scanSymbolNames(uit->second, out);
	} else if (!d.symbolDir.empty()) {
		scanSymbolNames(d.symbolDir + "/" + nick + ".kicad_sym", out);
	}
	if (const Sexpr* libs = child(d.root, "lib_symbols")) {
		const std::string prefix = nick + ":";
		for (const Sexpr& c : libs->kids) {
			if (!headed(c, "symbol")) {
				continue;
			}
			const std::string id = nth(c, 1);
			if (id.compare(0, prefix.size(), prefix) == 0) {
				out.push_back(id.substr(prefix.size()));
			}
		}
	}
	std::sort(out.begin(), out.end());
	out.erase(std::unique(out.begin(), out.end()), out.end());
	spdlog::info("{} symbols in {}", out.size(), nick);
	d.place.names.emplace(nick, std::move(out));
}

bool isEmbedded(const SchSheet& d, const std::string& id) {
	const Sexpr* libs = child(d.root, "lib_symbols");
	if (!libs) {
		return false;
	}
	for (const Sexpr& c : libs->kids) {
		if (headed(c, "symbol") && nth(c, 1) == id) {
			return true;
		}
	}
	return false;
}

Sexpr* ensureLibs(SchSheet& d) {
	if (Sexpr* existing = child(d.root, "lib_symbols")) {
		return existing;
	}
	Sexpr node = listNode({atomNode("lib_symbols")});
	size_t at = 1;
	for (size_t i = 0; i < d.root.kids.size(); ++i) {
		if (headed(d.root.kids[i], "paper") || headed(d.root.kids[i], "uuid") ||
			headed(d.root.kids[i], "version") || headed(d.root.kids[i], "generator")) {
			at = i + 1;
		}
	}
	if (at > d.root.kids.size()) {
		at = d.root.kids.size();
	}
	d.root.kids.insert(d.root.kids.begin() + static_cast<std::ptrdiff_t>(at), std::move(node));
	return child(d.root, "lib_symbols");
}

} // namespace

void loadTables(SchSheet& d, const std::string& schDir) {
	d.symbolDir = findSymbolDir();
	std::vector<std::filesystem::path> tables;
	tables.push_back(std::filesystem::path(schDir) / "sym-lib-table");
	if (const char* appdata = std::getenv("APPDATA")) {
		const std::filesystem::path base(appdata);
		tables.push_back(base / "kicad" / "10.0" / "sym-lib-table");
		tables.push_back(base / "kicad" / "9.0" / "sym-lib-table");
	}
	if (const char* home = std::getenv("HOME")) {
		const std::filesystem::path base(home);
		tables.push_back(base / ".config" / "kicad" / "10.0" / "sym-lib-table");
		tables.push_back(base / ".config" / "kicad" / "9.0" / "sym-lib-table");
	}
	if (!d.symbolDir.empty()) {
		auto sym = std::filesystem::path(d.symbolDir);
		tables.push_back(sym.parent_path() / "template" / "sym-lib-table");
	}
	for (const auto& t : tables) {
		readTable(t, d.symbolDir, d.libUri);
	}
}

void indexEmbedded(SchSheet& d) {
	d.byId.clear();
	const Sexpr* libs = child(d.root, "lib_symbols");
	if (!libs) {
		return;
	}
	for (Sexpr& c : const_cast<Sexpr*>(libs)->kids) {
		if (headed(c, "symbol")) {
			d.byId[nth(c, 1)] = &c;
		}
	}
}

Sexpr* resolveId(SchSheet& d, const std::string& id) {
	if (auto it = d.byId.find(id); it != d.byId.end()) {
		return it->second;
	}
	const auto colon = id.find(':');
	if (colon == std::string::npos) {
		return nullptr;
	}
	const std::string nick = id.substr(0, colon);
	const std::string name = id.substr(colon + 1);
	auto uit = d.libUri.find(nick);
	if (uit == d.libUri.end() && !d.symbolDir.empty()) {
		d.libUri.emplace(nick, d.symbolDir + "/" + nick + ".kicad_sym");
		uit = d.libUri.find(nick);
	}
	if (uit == d.libUri.end()) {
		return nullptr;
	}
	Sexpr* file = loadLibFile(d, uit->second);
	if (!file) {
		return nullptr;
	}
	for (Sexpr& c : file->kids) {
		if (headed(c, "symbol") && nth(c, 1) == name) {
			d.byId.emplace(id, &c);
			return &c;
		}
	}
	spdlog::warn("symbol {} not in {}", id, uit->second);
	return nullptr;
}

ParentLookup parentLookup(SchSheet& d, const std::string& libId) {
	const auto colon = libId.find(':');
	const std::string nick = colon == std::string::npos ? std::string() : libId.substr(0, colon);
	return [&d, nick](const std::string& shortName) -> const Sexpr* {
		if (nick.empty()) {
			return resolveId(d, shortName);
		}
		return resolveId(d, nick + ":" + shortName);
	};
}

Out sheetOut(const Xf& xf, const std::function<void(glm::vec2, glm::vec2, float)>& seg,
			 const std::function<void(const std::vector<glm::vec2>&, float, int)>& poly,
			 const std::function<void(glm::vec2)>& pin) {
	Out o;
	o.line = [=](float x0, float y0, float x1, float y1, float w) {
		seg(applyXf(xf, x0, y0), applyXf(xf, x1, y1), w);
	};
	o.poly = [=](const std::vector<glm::vec2>& pts, float w, int fill) {
		std::vector<glm::vec2> s;
		s.reserve(pts.size());
		for (const glm::vec2& p : pts) {
			s.push_back(applyXf(xf, p.x, p.y));
		}
		poly(s, w, fill);
	};
	o.pin = [=](float x, float y) { pin(applyXf(xf, x, y)); };
	return o;
}

void emitOne(const Sexpr& n, Out& o) {
	if (headed(n, "polyline")) {
		const Sexpr* pts = child(n, "pts");
		if (!pts) {
			return;
		}
		auto v = xyList(*pts);
		const float w = strokeMm(n);
		const int fill = fillKind(n);
		if (fill && o.poly) {
			o.poly(v, w, fill);
		}
		for (size_t i = 1; i < v.size() && o.line; ++i) {
			o.line(v[i - 1].x, v[i - 1].y, v[i].x, v[i].y, w);
		}
		return;
	}
	if (headed(n, "rectangle")) {
		const Sexpr* a = child(n, "start");
		const Sexpr* b = child(n, "end");
		if (!a || !b) {
			return;
		}
		const float x0 = nthf(*a, 1);
		const float y0 = nthf(*a, 2);
		const float x1 = nthf(*b, 1);
		const float y1 = nthf(*b, 2);
		std::vector<glm::vec2> v{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}};
		const float w = strokeMm(n);
		if (o.poly) {
			o.poly(v, w, fillKind(n));
		}
		if (o.line) {
			for (size_t i = 1; i < v.size(); ++i) {
				o.line(v[i - 1].x, v[i - 1].y, v[i].x, v[i].y, w);
			}
		}
		return;
	}
	if (headed(n, "circle")) {
		const Sexpr* c = child(n, "center");
		const Sexpr* rad = child(n, "radius");
		if (!c || !rad) {
			return;
		}
		const float cx = nthf(*c, 1);
		const float cy = nthf(*c, 2);
		const float r = nthf(*rad, 1);
		std::vector<glm::vec2> v;
		constexpr int kN = 24;
		for (int i = 0; i <= kN; ++i) {
			const float t = 2.f * kPi * static_cast<float>(i) / kN;
			v.push_back({cx + r * std::cos(t), cy + r * std::sin(t)});
		}
		const float w = strokeMm(n);
		if (o.poly) {
			o.poly(v, w, fillKind(n));
		}
		if (o.line) {
			for (size_t i = 1; i < v.size(); ++i) {
				o.line(v[i - 1].x, v[i - 1].y, v[i].x, v[i].y, w);
			}
		}
		return;
	}
	if (headed(n, "arc")) {
		const Sexpr* a = child(n, "start");
		const Sexpr* b = child(n, "mid");
		const Sexpr* c = child(n, "end");
		if (!a || !b || !c) {
			return;
		}
		emitArc(o, nthf(*a, 1), nthf(*a, 2), nthf(*b, 1), nthf(*b, 2), nthf(*c, 1), nthf(*c, 2),
				strokeMm(n));
		return;
	}
	if (headed(n, "bezier")) {
		const Sexpr* pts = child(n, "pts");
		if (!pts) {
			return;
		}
		emitBezier(o, xyList(*pts), strokeMm(n));
		return;
	}
	if (headed(n, "pin")) {
		const Sexpr* at = child(n, "at");
		const Sexpr* len = child(n, "length");
		if (!at) {
			return;
		}
		const float x = nthf(*at, 1);
		const float y = nthf(*at, 2);
		const float ang = nthf(*at, 3) * kPi / 180.f;
		const float L = len ? nthf(*len, 1) : 0.f;
		if (o.line) {
			o.line(x, y, x + std::cos(ang) * L, y + std::sin(ang) * L, 0.15f);
		}
		if (o.pin) {
			o.pin(x, y);
		}
	}
}

void visitDef(const Sexpr& def, int unit, int style, Out& o, const ParentLookup& parent,
			  int depth) {
	if (depth > 6) {
		return;
	}
	if (parent) {
		if (const Sexpr* ext = child(def, "extends")) {
			if (const Sexpr* p = parent(nth(*ext, 1))) {
				visitDef(*p, unit, style, o, parent, depth + 1);
			}
		}
	}
	const std::string local = localName(nth(def, 1));
	for (const Sexpr& c : def.kids) {
		if (!headed(c, "symbol")) {
			continue;
		}
		std::string base;
		int u = 0;
		int st = 0;
		if (!splitSub(nth(c, 1), base, u, st)) {
			continue;
		}
		if (base != local || st != style || !(u == 0 || u == unit)) {
			continue;
		}
		for (const Sexpr& g : c.kids) {
			emitOne(g, o);
		}
	}
}

std::vector<glm::vec2> pinTips(SchSheet& d, Sexpr& inst) {
	std::vector<glm::vec2> tips;
	const Sexpr* id = child(inst, "lib_id");
	const std::string libId = id ? nth(*id, 1) : std::string();
	Sexpr* def = id ? resolveId(d, libId) : nullptr;
	if (!def) {
		return tips;
	}
	Xf xf = readXf(inst);
	Out o = sheetOut(
		xf, [](glm::vec2, glm::vec2, float) {}, [](const std::vector<glm::vec2>&, float, int) {},
		[&](glm::vec2 p) { tips.push_back(p); });
	visitDef(*def, readUnit(inst), readStyle(inst), o, parentLookup(d, libId));
	return tips;
}

Box boundsOf(SchSheet& d, Sexpr& inst) {
	Box box;
	const Sexpr* id = child(inst, "lib_id");
	const std::string libId = id ? nth(*id, 1) : std::string();
	Sexpr* def = id ? resolveId(d, libId) : nullptr;
	Xf xf = readXf(inst);
	if (def) {
		Out o = sheetOut(
			xf,
			[&](glm::vec2 a, glm::vec2 b, float) {
				box.add(a.x, a.y);
				box.add(b.x, b.y);
			},
			[&](const std::vector<glm::vec2>& pts, float, int) {
				for (const glm::vec2& p : pts) {
					box.add(p.x, p.y);
				}
			},
			[&](glm::vec2 p) { box.add(p.x, p.y); });
		visitDef(*def, readUnit(inst), readStyle(inst), o, parentLookup(d, libId));
	}
	if (!box.ok) {
		box.add(xf.x - 4.f, xf.y - 4.f);
		box.add(xf.x + 4.f, xf.y + 4.f);
	} else {
		box.x0 -= 0.8f;
		box.y0 -= 0.8f;
		box.x1 += 0.8f;
		box.y1 += 0.8f;
	}
	return box;
}

bool queryChar(char c) {
	const unsigned char u = static_cast<unsigned char>(c);
	if (std::isalnum(u)) {
		return true;
	}
	return c == ':' || c == '_' || c == '-' || c == '+' || c == '.' || c == '/' || c == '~';
}

void listLibraries(SchSheet& d) {
	d.place.nicks.clear();
	std::unordered_map<std::string, int> seen;
	auto add = [&](const std::string& n) {
		if (n.empty() || seen.count(n)) {
			return;
		}
		seen[n] = 1;
		d.place.nicks.push_back(n);
	};
	for (const auto& kv : d.libUri) {
		add(kv.first);
	}
	if (!d.symbolDir.empty()) {
		std::error_code ec;
		for (const auto& ent : std::filesystem::directory_iterator(d.symbolDir, ec)) {
			if (ent.path().extension() != ".kicad_sym") {
				continue;
			}
			const std::string nick = ent.path().stem().string();
			if (!d.libUri.count(nick)) {
				d.libUri.emplace(nick, ent.path().string());
			}
			add(nick);
		}
	}
	if (const Sexpr* libs = child(d.root, "lib_symbols")) {
		for (const Sexpr& c : libs->kids) {
			if (!headed(c, "symbol")) {
				continue;
			}
			const std::string id = nth(c, 1);
			const auto colon = id.find(':');
			if (colon != std::string::npos && colon > 0) {
				add(id.substr(0, colon));
			}
		}
	}
	std::sort(d.place.nicks.begin(), d.place.nicks.end(),
			  [](const std::string& a, const std::string& b) { return lowerStr(a) < lowerStr(b); });
	spdlog::info("{} symbol libraries", d.place.nicks.size());
}

void refreshHits(SchSheet& d) {
	d.place.hits.clear();
	d.place.index = 0;
	const std::string q = lowerStr(d.place.query);
	const auto colon = q.find(':');
	struct Ranked {
		int rank = 0;
		std::string label;
	};
	std::vector<Ranked> ranked;
	if (colon == std::string::npos) {
		for (const std::string& nick : d.place.nicks) {
			const int rank = rankName(lowerStr(nick), q);
			if (rank < 3) {
				ranked.push_back({rank, nick + ":"});
			}
		}
	} else {
		const std::string nick = canonicalNick(d, d.place.query.substr(0, colon));
		if (!nick.empty()) {
			ensureNames(d, nick);
			const std::string rest = q.substr(colon + 1);
			auto it = d.place.names.find(nick);
			if (it != d.place.names.end()) {
				for (const std::string& name : it->second) {
					const int rank = rankName(lowerStr(name), rest);
					if (rank < 3) {
						ranked.push_back({rank, nick + ":" + name});
					}
				}
			}
		}
	}
	std::sort(ranked.begin(), ranked.end(), [](const Ranked& a, const Ranked& b) {
		if (a.rank != b.rank) {
			return a.rank < b.rank;
		}
		return lowerStr(a.label) < lowerStr(b.label);
	});
	if (ranked.size() > 14) {
		ranked.resize(14);
	}
	for (const Ranked& h : ranked) {
		d.place.hits.push_back(h.label);
	}
}

bool embeddedBody(const SchSheet& d, const std::string& id) {
	const Sexpr* libs = child(d.root, "lib_symbols");
	if (!libs) {
		return false;
	}
	for (const Sexpr& c : libs->kids) {
		if (!headed(c, "symbol") || nth(c, 1) != id) {
			continue;
		}
		if (child(c, "extends")) {
			return true;
		}
		for (const Sexpr& g : c.kids) {
			if (headed(g, "symbol")) {
				return true;
			}
		}
	}
	return false;
}

bool embedOne(SchSheet& d, const std::string& id, int depth) {
	if (depth > 6 || id.empty()) {
		return false;
	}
	if (isEmbedded(d, id)) {
		return true;
	}
	Sexpr* def = resolveId(d, id);
	if (!def) {
		return false;
	}
	std::string parentShort;
	if (const Sexpr* ext = child(*def, "extends")) {
		parentShort = nth(*ext, 1);
	}
	if (!parentShort.empty()) {
		const auto colon = id.find(':');
		const std::string nick = colon == std::string::npos ? std::string() : id.substr(0, colon);
		const std::string parentId = nick.empty() ? parentShort : nick + ":" + parentShort;
		if (!embedOne(d, parentId, depth + 1)) {
			return false;
		}
		def = resolveId(d, id);
		if (!def) {
			return false;
		}
	}
	if (isEmbedded(d, id)) {
		return true;
	}
	Sexpr* libs = ensureLibs(d);
	if (!libs) {
		return false;
	}
	Sexpr copy = *def;
	if (copy.list && copy.kids.size() > 1 && !copy.kids[1].list) {
		copy.kids[1].atom = id;
	}
	libs->kids.push_back(std::move(copy));
	indexEmbedded(d);
	return isEmbedded(d, id);
}

std::string flagOf(const Sexpr& def, const char* name, const char* fallback) {
	if (const Sexpr* f = child(def, name)) {
		const std::string v = nth(*f, 1);
		if (!v.empty()) {
			return v;
		}
	}
	return fallback;
}

void collectPins(const Sexpr& def, std::vector<std::string>& out, const ParentLookup& parent,
				 int depth) {
	if (depth > 6) {
		return;
	}
	if (parent) {
		if (const Sexpr* ext = child(def, "extends")) {
			if (const Sexpr* p = parent(nth(*ext, 1))) {
				collectPins(*p, out, parent, depth + 1);
			}
		}
	}
	const std::string local = localName(nth(def, 1));
	for (const Sexpr& c : def.kids) {
		if (!headed(c, "symbol")) {
			continue;
		}
		std::string base;
		int unit = 0;
		int style = 0;
		if (!splitSub(nth(c, 1), base, unit, style)) {
			continue;
		}
		if (base != local || style != 1 || !(unit == 0 || unit == 1)) {
			continue;
		}
		for (const Sexpr& g : c.kids) {
			if (!headed(g, "pin")) {
				continue;
			}
			const Sexpr* number = child(g, "number");
			if (!number) {
				continue;
			}
			const std::string n = nth(*number, 1);
			if (n.empty() || std::find(out.begin(), out.end(), n) != out.end()) {
				continue;
			}
			out.push_back(n);
		}
	}
}

} // namespace sch
