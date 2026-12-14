#include "SchDoc.h"

#include "SchInternal.h"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <random>

namespace {

using namespace sch;

bool wireHas(const Sexpr& root, glm::vec2 p, float eps) {
	for (const Sexpr& c : root.kids) {
		if (!headed(c, "wire") && !headed(c, "bus") && !headed(c, "bus_entry")) {
			continue;
		}
		const Sexpr* pts = child(c, "pts");
		if (!pts) {
			continue;
		}
		for (const Sexpr& xy : pts->kids) {
			if (headed(xy, "xy") && closeTo(p, nthf(xy, 1), nthf(xy, 2), eps)) {
				return true;
			}
		}
	}
	return false;
}

std::string newUuid() {
	std::random_device rd;
	std::mt19937 rng(rd());
	std::uniform_int_distribution<int> dist(0, 15);
	std::string hex;
	hex.reserve(32);
	for (int i = 0; i < 32; ++i) {
		int v = dist(rng);
		if (i == 12) {
			v = 4;
		}
		if (i == 16) {
			v = (v & 3) | 8;
		}
		hex.push_back("0123456789abcdef"[v]);
	}
	std::string out;
	out.reserve(36);
	for (int i = 0; i < 32; ++i) {
		if (i == 8 || i == 12 || i == 16 || i == 20) {
			out.push_back('-');
		}
		out.push_back(hex[static_cast<size_t>(i)]);
	}
	return out;
}

std::string sheetUuid(SchSheet& d) {
	if (const Sexpr* u = child(d.root, "uuid")) {
		const std::string id = nth(*u, 1);
		if (!id.empty()) {
			return id;
		}
	}
	const std::string id = newUuid();
	d.root.kids.push_back(listNode({atomNode("uuid"), atomNode(id)}));
	return id;
}

std::string projectName(const SchSheet& d) {
	std::string name = pathStem(d.path);
	return name.empty() ? std::string("sheet") : name;
}

void splitRef(const std::string& ref, std::string& prefix, int& num, bool& digits) {
	size_t i = ref.size();
	while (i > 0 && std::isdigit(static_cast<unsigned char>(ref[i - 1]))) {
		--i;
	}
	prefix = ref.substr(0, i);
	digits = i < ref.size();
	num = 0;
	if (!digits) {
		return;
	}
	try {
		num = std::stoi(ref.substr(i));
	} catch (...) {
		num = 0;
	}
}

std::string nextRef(const SchSheet& d, const std::string& seed) {
	std::string prefix;
	int num = 0;
	bool digits = false;
	splitRef(seed, prefix, num, digits);
	if (prefix.empty()) {
		prefix = "U";
	}
	int maxn = 0;
	for (const Sexpr& c : d.root.kids) {
		if (!headed(c, "symbol")) {
			continue;
		}
		for (const Sexpr& p : c.kids) {
			if (!headed(p, "property") || nth(p, 1) != "Reference") {
				continue;
			}
			std::string rp;
			int rn = 0;
			bool rd = false;
			splitRef(nth(p, 2), rp, rn, rd);
			if (rd && rp == prefix && rn > maxn) {
				maxn = rn;
			}
		}
	}
	return prefix + std::to_string(maxn + 1);
}

struct PropRec {
	std::string key;
	std::string val;
	float x = 0.f;
	float y = 0.f;
	float rot = 0.f;
	float size = 1.27f;
	bool hide = false;
};

std::vector<PropRec> propsFrom(const SchSheet& d, const Sexpr& def, float x, float y) {
	std::vector<PropRec> out;
	for (const Sexpr& p : def.kids) {
		if (!headed(p, "property")) {
			continue;
		}
		PropRec rec;
		rec.key = nth(p, 1);
		rec.val = nth(p, 2);
		if (rec.key.empty()) {
			continue;
		}
		if (rec.key == "Reference") {
			rec.val = nextRef(d, rec.val);
		}
		rec.size = fontMm(p);
		rec.hide = hidden(p);
		if (const Sexpr* at = child(p, "at")) {
			rec.x = x + nthf(*at, 1);
			rec.y = y + nthf(*at, 2);
			rec.rot = nthf(*at, 3);
		} else {
			rec.x = x + 2.54f;
			rec.y = y;
		}
		out.push_back(std::move(rec));
	}
	return out;
}

Sexpr propNode(const PropRec& rec) {
	Sexpr effects = listNode(
		{atomNode("effects"),
		 listNode({atomNode("font"), listNode({atomNode("size"), atomNode(formatMm(rec.size)),
											   atomNode(formatMm(rec.size))})})});
	if (rec.hide) {
		effects.kids.push_back(listNode({atomNode("hide"), atomNode("yes")}));
	}
	return listNode({atomNode("property"), atomNode(rec.key), atomNode(rec.val),
					 listNode({atomNode("at"), atomNode(formatMm(rec.x)), atomNode(formatMm(rec.y)),
							   atomNode(formatMm(rec.rot))}),
					 std::move(effects)});
}

Sexpr* lastSymbol(SchSheet& d) {
	Sexpr* s = nullptr;
	for (Sexpr& c : d.root.kids) {
		if (headed(c, "symbol")) {
			s = &c;
		}
	}
	return s;
}

int countRef(const SchSheet& d, const std::string& ref) {
	int n = 0;
	for (const Sexpr& c : d.root.kids) {
		if (headed(c, "symbol") && refOf(c) == ref) {
			++n;
		}
	}
	return n;
}

} // namespace

void SchDoc::press(float kx, float ky) {
	m->drag = {};
	m->selected = nullptr;
	Sexpr* hit = nullptr;
	for (Sexpr& c : m->root.kids) {
		if (!headed(c, "symbol")) {
			continue;
		}
		const Box box = boundsOf(*m, c);
		if (kx >= box.x0 && kx <= box.x1 && ky >= box.y0 && ky <= box.y1) {
			hit = &c;
		}
	}
	if (!hit) {
		const std::string childPath = sheetFileAt(*m, kx, ky);
		if (!childPath.empty() && childPath != m->path) {
			if (!openSheet(childPath)) {
				spdlog::error("{}", m->error);
			}
		}
		return;
	}
	m->selected = hit;
	const Sexpr* at = child(*hit, "at");
	if (!at) {
		return;
	}
	SchSheet::Drag& drag = m->drag;
	drag.active = true;
	drag.inst = hit;
	drag.startX = nthf(*at, 1);
	drag.startY = nthf(*at, 2);
	drag.startKx = kx;
	drag.startKy = ky;
	const std::vector<glm::vec2> tips = pinTips(*m, *hit);
	std::vector<const Sexpr*> used;
	auto fresh = [&](const Sexpr* p) {
		if (std::find(used.begin(), used.end(), p) != used.end()) {
			return false;
		}
		used.push_back(p);
		return true;
	};
	for (const glm::vec2& tip : tips) {
		for (Sexpr& c : m->root.kids) {
			if (!headed(c, "wire") && !headed(c, "bus") && !headed(c, "bus_entry")) {
				continue;
			}
			Sexpr* pts = child(c, "pts");
			if (!pts) {
				continue;
			}
			for (Sexpr& xy : pts->kids) {
				if (headed(xy, "xy") && closeTo(tip, nthf(xy, 1), nthf(xy, 2), kPinEps) &&
					fresh(&xy)) {
					drag.ends.push_back({&xy, tip});
				}
			}
		}
		for (Sexpr& c : m->root.kids) {
			const bool rider = headed(c, "junction") || headed(c, "label") ||
							   headed(c, "global_label") || headed(c, "hierarchical_label") ||
							   headed(c, "no_connect") || headed(c, "text");
			if (!rider) {
				continue;
			}
			Sexpr* atNode = child(c, "at");
			if (atNode && closeTo(tip, nthf(*atNode, 1), nthf(*atNode, 2), kPinEps) &&
				fresh(atNode)) {
				drag.riders.push_back({atNode, nthf(*atNode, 1), nthf(*atNode, 2)});
			}
		}
	}
	for (Sexpr& c : hit->kids) {
		if (!headed(c, "property")) {
			continue;
		}
		Sexpr* atNode = child(c, "at");
		if (atNode && fresh(atNode)) {
			drag.riders.push_back({atNode, nthf(*atNode, 1), nthf(*atNode, 2)});
		}
	}
}

void SchDoc::dragTo(float kx, float ky) {
	SchSheet::Drag& drag = m->drag;
	if (!drag.active || !drag.inst) {
		return;
	}
	Sexpr* at = child(*drag.inst, "at");
	if (!at) {
		return;
	}
	const float nx = snapTo(drag.startX + (kx - drag.startKx), m->gridMm);
	const float ny = snapTo(drag.startY + (ky - drag.startKy), m->gridMm);
	const float dx = nx - drag.startX;
	const float dy = ny - drag.startY;
	setNum(*at, 1, nx);
	setNum(*at, 2, ny);
	for (SchSheet::End& e : drag.ends) {
		setNum(*e.xy, 1, e.tip.x + dx);
		setNum(*e.xy, 2, e.tip.y + dy);
	}
	for (SchSheet::Rider& r : drag.riders) {
		setNum(*r.at, 1, r.x + dx);
		setNum(*r.at, 2, r.y + dy);
	}
}

void SchDoc::release() {
	m->drag.active = false;
}

bool SchDoc::dragging() const {
	return m->drag.active;
}

bool SchDoc::connectionsSurviveGridChange() {
	Sexpr* inst = nullptr;
	for (Sexpr& c : m->root.kids) {
		if (!headed(c, "symbol")) {
			continue;
		}
		for (const glm::vec2& tip : pinTips(*m, c)) {
			if (wireHas(m->root, tip, kPinEps)) {
				inst = &c;
				break;
			}
		}
		if (inst) {
			break;
		}
	}
	if (!inst) {
		m->error = "no pin sat on a wire";
		return false;
	}
	const Sexpr* at = child(*inst, "at");
	if (!at) {
		m->error = "symbol has no position";
		return false;
	}
	const float x = nthf(*at, 1);
	const float y = nthf(*at, 2);
	setGrid(2.54f);
	press(x, y);
	if (!dragging()) {
		m->error = "symbol did not pick up";
		return false;
	}
	dragTo(x + 3.f, y);
	release();
	const Sexpr* at2 = child(*inst, "at");
	const float x2 = at2 ? nthf(*at2, 1) : x;
	const float y2 = at2 ? nthf(*at2, 2) : y;
	if (std::fabs(x2 - x) < 0.01f && std::fabs(y2 - y) < 0.01f) {
		m->error = "symbol did not move";
		return false;
	}
	int still = 0;
	for (const glm::vec2& tip : pinTips(*m, *inst)) {
		if (wireHas(m->root, tip, 0.001f)) {
			++still;
		}
	}
	if (still < 1) {
		m->error = "a pin left its wire when the grid changed";
		return false;
	}
	return true;
}

bool SchDoc::probeInstalledLibraries() {
	if (m->symbolDir.empty() && m->libUri.empty()) {
		loadTables(*m, {});
	}
	if (m->symbolDir.empty() && !m->libUri.count("Device")) {
		spdlog::info("no KiCad symbol libraries on this machine - library probe skipped");
		return true;
	}
	if (!m->libUri.count("Device") && !m->symbolDir.empty()) {
		m->libUri.emplace("Device", m->symbolDir + "/Device.kicad_sym");
	}
	Sexpr* sym = resolveId(*m, "Device:R");
	if (!sym) {
		m->error = "KiCad libraries are present but Device:R did not resolve";
		return false;
	}
	spdlog::info("KiCad library ok - Device:R from {}", m->libUri["Device"]);
	return true;
}

void SchDoc::openChooser() {
	if (!m->place.listed) {
		listLibraries(*m);
		m->place.listed = true;
	}
	m->place.open = true;
	n->open = false;
	refreshHits(*m);
}

void SchDoc::closeChooser() {
	m->place.open = false;
}

void SchDoc::cancelPlace() {
	m->place.open = false;
	m->place.armed = false;
	m->place.armedId.clear();
}

bool SchDoc::choosing() const {
	return m->place.open;
}

bool SchDoc::placingSymbol() const {
	return m->place.armed && !m->place.open;
}

void SchDoc::typeChar(char c) {
	if (!queryChar(c) || m->place.query.size() >= 80) {
		return;
	}
	m->place.query.push_back(c);
	refreshHits(*m);
}

void SchDoc::backspace() {
	if (m->place.query.empty()) {
		return;
	}
	m->place.query.pop_back();
	refreshHits(*m);
}

void SchDoc::moveChoice(int delta) {
	if (m->place.hits.empty() || delta == 0) {
		return;
	}
	const int count = static_cast<int>(m->place.hits.size());
	int i = m->place.index + delta;
	if (i < 0) {
		i = count - 1;
	}
	if (i >= count) {
		i = 0;
	}
	m->place.index = i;
}

void SchDoc::confirmChoice() {
	if (m->place.hits.empty()) {
		return;
	}
	const std::string hit = m->place.hits[static_cast<size_t>(m->place.index)];
	if (!hit.empty() && hit.back() == ':') {
		m->place.query = hit;
		refreshHits(*m);
		return;
	}
	if (!resolveId(*m, hit)) {
		m->error = "symbol not in the library: " + hit;
		spdlog::warn("{}", m->error);
		return;
	}
	m->place.armedId = hit;
	m->place.armed = true;
	m->place.open = false;
	m->error.clear();
	spdlog::info("armed {} - click the sheet to place, esc to stop", hit);
}

bool SchDoc::pressChooser(float sx, float sy) {
	if (!m->place.open) {
		return false;
	}
	const float x0 = m->place.panelX;
	const float y0 = m->place.panelY;
	const float h = m->place.rowH * static_cast<float>(pickerRows(m->place));
	const bool inside = sx >= x0 && sx <= x0 + m->place.panelW && sy >= y0 && sy <= y0 + h;
	if (!inside) {
		m->place.open = false;
		return true;
	}
	const int row = static_cast<int>((sy - y0) / m->place.rowH);
	const int hit = row - 2;
	if (hit >= 0 && hit < static_cast<int>(m->place.hits.size())) {
		m->place.index = hit;
		confirmChoice();
	}
	return true;
}

void SchDoc::aim(float kx, float ky) {
	m->place.aimX = kx;
	m->place.aimY = ky;
}

bool SchDoc::placeLibrarySymbol(const std::string& id, float x, float y) {
	m->error.clear();
	m->drag = {};
	m->selected = nullptr;
	if (!headed(m->root, "kicad_sch")) {
		m->error = "nothing loaded";
		return false;
	}
	const std::string sheet = sheetUuid(*m);
	indexEmbedded(*m);
	if (!embedOne(*m, id, 0)) {
		m->error = "could not read " + id;
		return false;
	}
	Sexpr* def = resolveId(*m, id);
	if (!def) {
		m->error = "could not read " + id;
		return false;
	}
	x = snapTo(x, m->gridMm);
	y = snapTo(y, m->gridMm);
	const std::string sim = flagOf(*def, "exclude_from_sim", "no");
	const std::string bom = flagOf(*def, "in_bom", "yes");
	const std::string board = flagOf(*def, "on_board", "yes");
	const std::string dnp = flagOf(*def, "dnp", "no");
	std::vector<PropRec> props = propsFrom(*m, *def, x, y);
	bool hasRef = false;
	bool hasValue = false;
	for (const PropRec& p : props) {
		if (p.key == "Reference") {
			hasRef = true;
		}
		if (p.key == "Value") {
			hasValue = true;
		}
	}
	if (!hasRef) {
		std::string seed;
		for (const Sexpr& c : m->root.kids) {
			if (!headed(c, "symbol") || libIdOf(c) != id) {
				continue;
			}
			seed = refOf(c);
			if (!seed.empty()) {
				break;
			}
		}
		if (seed.empty()) {
			for (char ch : localName(id)) {
				if (!std::isalpha(static_cast<unsigned char>(ch))) {
					break;
				}
				seed.push_back(ch);
			}
		}
		if (seed.empty()) {
			seed = "U";
		}
		PropRec rec;
		rec.key = "Reference";
		rec.val = nextRef(*m, seed);
		rec.x = x + 2.54f;
		rec.y = y + 2.54f;
		props.insert(props.begin(), rec);
	}
	if (!hasValue) {
		PropRec rec;
		rec.key = "Value";
		rec.val = localName(id);
		rec.x = x + 2.54f;
		rec.y = y - 2.54f;
		props.push_back(rec);
	}
	std::vector<std::string> pins;
	collectPins(*def, pins, parentLookup(*m, id), 0);
	std::string ref = "U1";
	for (const PropRec& p : props) {
		if (p.key == "Reference") {
			ref = p.val;
			break;
		}
	}
	const std::string symUuid = newUuid();
	Sexpr inst = listNode(
		{atomNode("symbol"), listNode({atomNode("lib_id"), atomNode(id)}),
		 listNode({atomNode("at"), atomNode(formatMm(x)), atomNode(formatMm(y)), atomNode("0")}),
		 listNode({atomNode("unit"), atomNode("1")}),
		 listNode({atomNode("exclude_from_sim"), atomNode(sim)}),
		 listNode({atomNode("in_bom"), atomNode(bom)}),
		 listNode({atomNode("on_board"), atomNode(board)}),
		 listNode({atomNode("dnp"), atomNode(dnp)}),
		 listNode({atomNode("uuid"), atomNode(symUuid)})});
	for (const PropRec& p : props) {
		inst.kids.push_back(propNode(p));
	}
	for (const std::string& pinNum : pins) {
		inst.kids.push_back(listNode({atomNode("pin"), atomNode(pinNum),
									  listNode({atomNode("uuid"), atomNode(newUuid())})}));
	}
	inst.kids.push_back(
		listNode({atomNode("instances"),
				  listNode({atomNode("project"), atomNode(projectName(*m)),
							listNode({atomNode("path"), atomNode("/" + sheet),
									  listNode({atomNode("reference"), atomNode(ref)}),
									  listNode({atomNode("unit"), atomNode("1")})})})}));
	m->root.kids.push_back(std::move(inst));
	indexEmbedded(*m);
	m->selected = lastSymbol(*m);
	spdlog::info("placed {} as {}", id, ref);
	return true;
}

bool SchDoc::placeAtCursor() {
	if (!m->place.armed || m->place.armedId.empty()) {
		return false;
	}
	return placeLibrarySymbol(m->place.armedId, m->place.aimX, m->place.aimY);
}

bool SchDoc::placeSmoke() {
	std::string embedded;
	for (Sexpr& c : m->root.kids) {
		if (!headed(c, "symbol") || pinTips(*m, c).empty()) {
			continue;
		}
		embedded = libIdOf(c);
		if (!embedded.empty()) {
			break;
		}
	}
	const bool device = resolveId(*m, "Device:R") != nullptr;
	if (embedded.empty() && !device) {
		m->error = "nothing to place";
		return false;
	}
	auto drop = [&](const std::string& id, float x, float y) {
		const int before = countSymbols(m->root);
		openChooser();
		m->place.query.clear();
		for (char c : id) {
			typeChar(c);
		}
		confirmChoice();
		if (!placingSymbol() || m->place.armedId != id) {
			if (m->place.hits.empty()) {
				m->error = "chooser had no match for " + id;
			} else if (m->place.armedId != id) {
				m->error = "chooser armed " + m->place.armedId + " instead of " + id;
			}
			spdlog::error("{}", m->error);
			for (const std::string& h : m->place.hits) {
				spdlog::error("  {}", h);
			}
			return false;
		}
		aim(x, y);
		if (!placeAtCursor()) {
			return false;
		}
		if (countSymbols(m->root) != before + 1) {
			m->error = "place did not add a symbol";
			return false;
		}
		Sexpr* s = lastSymbol(*m);
		if (!s || libIdOf(*s) != id) {
			m->error = "placed the wrong symbol";
			return false;
		}
		const size_t pins = pinTips(*m, *s).size();
		if (pins < 1 || (id == "Device:R" && pins < 2)) {
			m->error = id + " lost its pins";
			return false;
		}
		if (!embeddedBody(*m, id)) {
			m->error = "symbol drawing was not stored in the sheet";
			return false;
		}
		const std::string ref = refOf(*s);
		if (ref.empty() || countRef(*m, ref) != 1) {
			m->error = "reference " + ref + " is not unique";
			return false;
		}
		return true;
	};
	if (!embedded.empty() && embedded != "Device:R") {
		if (!drop(embedded, 24.f, 36.f)) {
			return false;
		}
	}
	const std::string lib = device ? std::string("Device:R") : embedded;
	if (!drop(lib, 50.f, 36.f) || !drop(lib, 76.f, 36.f)) {
		return false;
	}
	spdlog::info("place ok");
	return true;
}
