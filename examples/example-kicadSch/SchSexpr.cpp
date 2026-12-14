#include "SchSexpr.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ostream>

namespace sch {

namespace {

void skipWs(const std::string& s, size_t& i) {
	while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) {
		++i;
	}
}

bool bareAtom(const std::string& a) {
	if (a.empty()) {
		return false;
	}
	for (char c : a) {
		const unsigned char u = static_cast<unsigned char>(c);
		if (!(std::isalnum(u) || c == '_' || c == '.' || c == ':' || c == '~' || c == '+' ||
			  c == '-' || c == '/')) {
			return false;
		}
	}
	return true;
}

} // namespace

void Box::add(float x, float y) {
	if (!ok) {
		x0 = x1 = x;
		y0 = y1 = y;
		ok = true;
		return;
	}
	x0 = (std::min)(x0, x);
	y0 = (std::min)(y0, y);
	x1 = (std::max)(x1, x);
	y1 = (std::max)(y1, y);
}

Sexpr parseSexpr(const std::string& s, size_t& i, bool& ok) {
	skipWs(s, i);
	Sexpr n;
	if (!ok || i >= s.size()) {
		ok = false;
		return n;
	}
	if (s[i] == '(') {
		++i;
		n.list = true;
		skipWs(s, i);
		while (ok && i < s.size() && s[i] != ')') {
			n.kids.push_back(parseSexpr(s, i, ok));
			skipWs(s, i);
		}
		if (!ok || i >= s.size() || s[i] != ')') {
			ok = false;
			return n;
		}
		++i;
		return n;
	}
	if (s[i] == '"') {
		++i;
		while (i < s.size() && s[i] != '"') {
			if (s[i] == '\\' && i + 1 < s.size()) {
				n.atom.push_back(s[i + 1]);
				i += 2;
				continue;
			}
			n.atom.push_back(s[i++]);
		}
		if (i >= s.size()) {
			ok = false;
			return n;
		}
		++i;
		return n;
	}
	const size_t start = i;
	while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i])) && s[i] != '(' &&
		   s[i] != ')') {
		++i;
	}
	if (start == i) {
		ok = false;
		return n;
	}
	n.atom = s.substr(start, i - start);
	return n;
}

void printSexpr(std::ostream& o, const Sexpr& n, int indent) {
	if (!n.list) {
		if (bareAtom(n.atom)) {
			o << n.atom;
			return;
		}
		o << '"';
		for (char c : n.atom) {
			if (c == '"' || c == '\\') {
				o << '\\';
			}
			o << c;
		}
		o << '"';
		return;
	}
	o << '(';
	for (size_t k = 0; k < n.kids.size(); ++k) {
		if (k) {
			if (n.kids[k].list) {
				o << '\n' << std::string(static_cast<size_t>(indent + 1), '\t');
			} else {
				o << ' ';
			}
		}
		printSexpr(o, n.kids[k], indent + 1);
	}
	o << ')';
}

Sexpr atomNode(std::string a) {
	Sexpr s;
	s.atom = std::move(a);
	return s;
}

Sexpr listNode(std::vector<Sexpr> kids) {
	Sexpr s;
	s.list = true;
	s.kids = std::move(kids);
	return s;
}

bool headed(const Sexpr& n, const char* name) {
	return n.list && !n.kids.empty() && !n.kids[0].list && n.kids[0].atom == name;
}

const Sexpr* child(const Sexpr& n, const char* name) {
	if (!n.list) {
		return nullptr;
	}
	for (const Sexpr& c : n.kids) {
		if (headed(c, name)) {
			return &c;
		}
	}
	return nullptr;
}

Sexpr* child(Sexpr& n, const char* name) {
	return const_cast<Sexpr*>(child(static_cast<const Sexpr&>(n), name));
}

std::string nth(const Sexpr& n, size_t i) {
	if (!n.list || n.kids.size() <= i || n.kids[i].list) {
		return {};
	}
	return n.kids[i].atom;
}

float nthf(const Sexpr& n, size_t i) {
	try {
		return std::stof(nth(n, i));
	} catch (...) {
		return 0.f;
	}
}

std::string formatMm(float v) {
	char buf[32];
	std::snprintf(buf, sizeof(buf), "%.4f", static_cast<double>(v));
	std::string s = buf;
	while (s.size() > 1 && s.back() == '0') {
		s.pop_back();
	}
	if (!s.empty() && s.back() == '.') {
		s.pop_back();
	}
	if (s == "-0") {
		return "0";
	}
	return s;
}

void setNum(Sexpr& n, size_t i, float v) {
	if (n.list && n.kids.size() > i && !n.kids[i].list) {
		n.kids[i].atom = formatMm(v);
	}
}

bool hidden(const Sexpr& n) {
	if (const Sexpr* hide = child(n, "hide")) {
		if (nth(*hide, 1) == "yes") {
			return true;
		}
	}
	const Sexpr* effects = child(n, "effects");
	if (!effects) {
		return false;
	}
	const Sexpr* hide = child(*effects, "hide");
	return hide && nth(*hide, 1) == "yes";
}

float fontMm(const Sexpr& n) {
	const Sexpr* effects = child(n, "effects");
	const Sexpr* font = effects ? child(*effects, "font") : nullptr;
	const Sexpr* size = font ? child(*font, "size") : nullptr;
	if (!size) {
		return 1.27f;
	}
	const float h = nthf(*size, 1);
	return h > 0.f ? h : 1.27f;
}

float strokeMm(const Sexpr& n) {
	const Sexpr* stroke = child(n, "stroke");
	const Sexpr* width = stroke ? child(*stroke, "width") : nullptr;
	if (!width) {
		return 0.15f;
	}
	const float w = nthf(*width, 1);
	return w > 0.f ? w : 0.15f;
}

int fillKind(const Sexpr& n) {
	const Sexpr* fill = child(n, "fill");
	const Sexpr* type = fill ? child(*fill, "type") : nullptr;
	if (!type) {
		return 0;
	}
	const std::string t = nth(*type, 1);
	if (t == "background") {
		return 1;
	}
	if (t == "outline") {
		return 2;
	}
	return 0;
}

std::string localName(const std::string& libId) {
	const auto c = libId.rfind(':');
	return c == std::string::npos ? libId : libId.substr(c + 1);
}

bool splitSub(const std::string& name, std::string& base, int& unit, int& style) {
	const auto s = name.rfind('_');
	if (s == std::string::npos || s == 0) {
		return false;
	}
	const auto u = name.rfind('_', s - 1);
	if (u == std::string::npos) {
		return false;
	}
	try {
		unit = std::stoi(name.substr(u + 1, s - u - 1));
		style = std::stoi(name.substr(s + 1));
	} catch (...) {
		return false;
	}
	base = name.substr(0, u);
	return true;
}

glm::vec2 applyXf(const Xf& xf, float lx, float ly) {
	if (xf.mx) {
		lx = -lx;
	}
	if (xf.my) {
		ly = -ly;
	}
	if (!xf.on) {
		return {lx, ly};
	}
	const float r = xf.deg * kPi / 180.f;
	const float c = std::cos(r);
	const float s = std::sin(r);
	return {xf.x + lx * c - ly * s, xf.y + lx * s + ly * c};
}

Xf readXf(const Sexpr& inst) {
	Xf xf;
	xf.on = true;
	if (const Sexpr* at = child(inst, "at")) {
		xf.x = nthf(*at, 1);
		xf.y = nthf(*at, 2);
		xf.deg = nthf(*at, 3);
	}
	if (const Sexpr* mirror = child(inst, "mirror")) {
		for (size_t i = 1; i < mirror->kids.size(); ++i) {
			if (mirror->kids[i].list) {
				continue;
			}
			if (mirror->kids[i].atom == "x") {
				xf.mx = true;
			}
			if (mirror->kids[i].atom == "y") {
				xf.my = true;
			}
		}
	}
	return xf;
}

int readUnit(const Sexpr& inst) {
	if (const Sexpr* u = child(inst, "unit")) {
		const int n = static_cast<int>(nthf(*u, 1));
		return n > 0 ? n : 1;
	}
	return 1;
}

int readStyle(const Sexpr& inst) {
	if (const Sexpr* c = child(inst, "convert")) {
		const int n = static_cast<int>(nthf(*c, 1));
		return n > 0 ? n : 1;
	}
	return 1;
}

std::vector<glm::vec2> xyList(const Sexpr& pts) {
	std::vector<glm::vec2> v;
	for (const Sexpr& c : pts.kids) {
		if (headed(c, "xy")) {
			v.push_back({nthf(c, 1), nthf(c, 2)});
		}
	}
	return v;
}

float paperW(const std::string& name) {
	if (name == "A3") {
		return 420.f;
	}
	if (name == "A2") {
		return 594.f;
	}
	if (name == "A1") {
		return 841.f;
	}
	if (name == "A0") {
		return 1189.f;
	}
	if (name == "A") {
		return 279.4f;
	}
	if (name == "B") {
		return 431.8f;
	}
	if (name == "C") {
		return 558.8f;
	}
	if (name == "D") {
		return 863.6f;
	}
	if (name == "E") {
		return 1117.6f;
	}
	if (name == "USLetter") {
		return 279.4f;
	}
	if (name == "USLegal") {
		return 355.6f;
	}
	return 297.f;
}

float paperH(const std::string& name) {
	if (name == "A3") {
		return 297.f;
	}
	if (name == "A2") {
		return 420.f;
	}
	if (name == "A1") {
		return 594.f;
	}
	if (name == "A0") {
		return 841.f;
	}
	if (name == "A") {
		return 215.9f;
	}
	if (name == "B") {
		return 279.4f;
	}
	if (name == "C") {
		return 431.8f;
	}
	if (name == "D") {
		return 558.8f;
	}
	if (name == "E") {
		return 863.6f;
	}
	if (name == "USLetter") {
		return 215.9f;
	}
	if (name == "USLegal") {
		return 215.9f;
	}
	return 210.f;
}

bool closeTo(glm::vec2 a, float x, float y, float eps) {
	return std::fabs(a.x - x) <= eps && std::fabs(a.y - y) <= eps;
}

float snapTo(float v, float grid) {
	if (grid <= 1e-6f) {
		return v;
	}
	return std::round(v / grid) * grid;
}

std::string lowerStr(std::string s) {
	for (char& c : s) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return s;
}

std::string refOf(const Sexpr& inst) {
	for (const Sexpr& p : inst.kids) {
		if (headed(p, "property") && nth(p, 1) == "Reference") {
			return nth(p, 2);
		}
	}
	return {};
}

std::string libIdOf(const Sexpr& inst) {
	const Sexpr* id = child(inst, "lib_id");
	return id ? nth(*id, 1) : std::string();
}

std::string sheetProp(const Sexpr& sheet, const char* key) {
	for (const Sexpr& p : sheet.kids) {
		if (headed(p, "property") && nth(p, 1) == key) {
			return nth(p, 2);
		}
	}
	return {};
}

int countSymbols(const Sexpr& root) {
	int n = 0;
	for (const Sexpr& c : root.kids) {
		if (headed(c, "symbol")) {
			++n;
		}
	}
	return n;
}

} // namespace sch
