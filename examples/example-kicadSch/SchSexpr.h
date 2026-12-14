#pragma once

#include <glm/vec2.hpp>

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

namespace sch {

constexpr float kPi = 3.14159265f;
constexpr float kPinEps = 0.02f;

struct Sexpr {
	bool list = false;
	std::string atom;
	std::vector<Sexpr> kids;
};

struct Xf {
	float x = 0.f;
	float y = 0.f;
	float deg = 0.f;
	bool mx = false;
	bool my = false;
	bool on = false;
};

struct Box {
	float x0 = 0.f;
	float y0 = 0.f;
	float x1 = 0.f;
	float y1 = 0.f;
	bool ok = false;

	void add(float x, float y);
};

Sexpr parseSexpr(const std::string& s, size_t& i, bool& ok);
void printSexpr(std::ostream& o, const Sexpr& n, int indent);

Sexpr atomNode(std::string a);
Sexpr listNode(std::vector<Sexpr> kids);

bool headed(const Sexpr& n, const char* name);
const Sexpr* child(const Sexpr& n, const char* name);
Sexpr* child(Sexpr& n, const char* name);

std::string nth(const Sexpr& n, size_t i);
float nthf(const Sexpr& n, size_t i);
std::string formatMm(float v);
void setNum(Sexpr& n, size_t i, float v);

bool hidden(const Sexpr& n);
float fontMm(const Sexpr& n);
float strokeMm(const Sexpr& n);
int fillKind(const Sexpr& n);

std::string localName(const std::string& libId);
bool splitSub(const std::string& name, std::string& base, int& unit, int& style);

glm::vec2 applyXf(const Xf& xf, float lx, float ly);
Xf readXf(const Sexpr& inst);
int readUnit(const Sexpr& inst);
int readStyle(const Sexpr& inst);

std::vector<glm::vec2> xyList(const Sexpr& pts);

float paperW(const std::string& name);
float paperH(const std::string& name);

bool closeTo(glm::vec2 a, float x, float y, float eps);
float snapTo(float v, float grid);
std::string lowerStr(std::string s);

std::string refOf(const Sexpr& inst);
std::string libIdOf(const Sexpr& inst);
std::string sheetProp(const Sexpr& sheet, const char* key);
int countSymbols(const Sexpr& root);

} // namespace sch
