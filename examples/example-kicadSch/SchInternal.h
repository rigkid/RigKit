#pragma once

#include "SchSexpr.h"

#include <functional>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct SheetLink {
	std::string name;
	std::string path;
	int depth = 0;
};

struct SchSheet {
	sch::Sexpr root;
	std::string bytes;
	std::string path;
	std::string error;
	float pageW = 297.f;
	float pageH = 210.f;
	float gridMm = 1.27f;
	bool backedUp = false;
	std::string symbolDir;
	std::unordered_map<std::string, std::string> libUri;
	std::list<sch::Sexpr> libStorage;
	std::unordered_map<std::string, sch::Sexpr*> libByPath;
	std::unordered_map<std::string, sch::Sexpr*> byId;

	struct End {
		sch::Sexpr* xy = nullptr;
		glm::vec2 tip{0.f};
	};
	struct Rider {
		sch::Sexpr* at = nullptr;
		float x = 0.f;
		float y = 0.f;
	};
	struct Drag {
		bool active = false;
		sch::Sexpr* inst = nullptr;
		float startX = 0.f;
		float startY = 0.f;
		float startKx = 0.f;
		float startKy = 0.f;
		std::vector<End> ends;
		std::vector<Rider> riders;
	} drag;

	sch::Sexpr* selected = nullptr;

	struct Place {
		bool open = false;
		bool armed = false;
		bool listed = false;
		std::string query;
		std::string armedId;
		int index = 0;
		std::vector<std::string> hits;
		std::vector<std::string> nicks;
		std::unordered_map<std::string, std::vector<std::string>> names;
		float aimX = 0.f;
		float aimY = 0.f;
		float panelX = 8.f;
		float panelY = 8.f;
		float panelW = 420.f;
		float rowH = 18.f;
	} place;
};

struct SchNav {
	bool open = false;
	bool refit = false;
	int index = 0;
	float gridMm = 1.27f;
	float panelX = 8.f;
	float panelY = 8.f;
	float panelW = 460.f;
	float rowH = 18.f;
	std::vector<SheetLink> rows;
	std::vector<std::string> stack;
	std::unordered_map<std::string, std::unique_ptr<SchSheet>> cache;
};

namespace sch {

struct Out {
	std::function<void(float, float, float, float, float)> line;
	std::function<void(const std::vector<glm::vec2>&, float, int)> poly;
	std::function<void(float, float)> pin;
};

using ParentLookup = std::function<const Sexpr*(const std::string&)>;

// SchKiCadLib.cpp
void loadTables(SchSheet& d, const std::string& schDir);
void indexEmbedded(SchSheet& d);
Sexpr* resolveId(SchSheet& d, const std::string& id);
ParentLookup parentLookup(SchSheet& d, const std::string& libId);

Out sheetOut(const Xf& xf, const std::function<void(glm::vec2, glm::vec2, float)>& seg,
			 const std::function<void(const std::vector<glm::vec2>&, float, int)>& poly,
			 const std::function<void(glm::vec2)>& pin);
void emitOne(const Sexpr& n, Out& o);
void visitDef(const Sexpr& def, int unit, int style, Out& o, const ParentLookup& parent = {},
			  int depth = 0);

std::vector<glm::vec2> pinTips(SchSheet& d, Sexpr& inst);
Box boundsOf(SchSheet& d, Sexpr& inst);

bool queryChar(char c);
void listLibraries(SchSheet& d);
void refreshHits(SchSheet& d);

bool embeddedBody(const SchSheet& d, const std::string& id);
bool embedOne(SchSheet& d, const std::string& id, int depth);
std::string flagOf(const Sexpr& def, const char* name, const char* fallback);
void collectPins(const Sexpr& def, std::vector<std::string>& out, const ParentLookup& parent,
				 int depth);

// SchRender.cpp
int pickerRows(const SchSheet::Place& p);
int navFirst(const SchNav& nav);
int navVisible(const SchNav& nav);

// SchDoc.cpp
std::string pathStem(const std::string& path);
std::string sheetFileAt(const SchSheet& d, float kx, float ky);

} // namespace sch
