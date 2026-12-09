#include "app.h"

#include "GraphLayout.h"
#include "rigGraphLayout.h"
#include "rigPdfWrite.h"

#include "core/json.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "packs/rigColorspace/src/rigColorspace.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "CAnchor.h"
#include "CAssetRef.h"
#include "CDrawStyle.h"
#include "CLayer.h"
#include "CPage.h"
#include "CPath.h"
#include "CProject.h"
#include "CRectangle.h"
#include "CRelationship.h"
#include "CText.h"
#include "CTransform.h"
#include "DocumentEnvelope.h"
#include "rig/create.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <spdlog/spdlog.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

namespace fs = std::filesystem;
using rigkit::MEcs;
using rigkit::ecs::CDrawStyle;

constexpr float kPageW = 297.f; // A4 landscape (mm)
constexpr float kPageH = 210.f;
constexpr float kMarginX = 12.f;
constexpr float kMarginTop = 12.f;
constexpr float kMarginBot = 10.f;
constexpr float kContentW = kPageW - kMarginX * 2.f;
constexpr float kHeaderH = 16.f;
constexpr float kFooterH = 7.f;

enum class PackRole {
	Data,
	Trunk,
	Ui,
	Leaf,
};

struct PackInfo {
	std::string name;
	std::string version;
	std::string description;
	std::vector<std::string> deps;
	std::vector<std::string> dependents;
	std::vector<std::string> optDeps;
	std::vector<std::string> optDependents;
	std::string section;
	PackRole role = PackRole::Leaf;
	bool isHostBasic = false;
};

struct Rgba {
	float r = 0.f, g = 0.f, b = 0.f, a = 1.f;
};

constexpr Rgba kPaper{0.985f, 0.982f, 0.968f, 1.f};
constexpr Rgba kInk{0.12f, 0.14f, 0.18f, 1.f};
constexpr Rgba kMuted{0.40f, 0.44f, 0.50f, 1.f};
constexpr Rgba kRule{0.82f, 0.84f, 0.87f, 1.f};
constexpr Rgba kEdgeInk{0.34f, 0.40f, 0.48f, 1.f};
constexpr Rgba kOptEdgeInk{0.24f, 0.52f, 0.58f, 1.f};

constexpr Rgba kDataFill{0.99f, 0.94f, 0.84f, 1.f};
constexpr Rgba kDataStroke{0.76f, 0.48f, 0.12f, 1.f};

constexpr Rgba kTrunkFill{0.89f, 0.94f, 0.99f, 1.f};
constexpr Rgba kTrunkStroke{0.20f, 0.46f, 0.72f, 1.f};

constexpr Rgba kUiFill{0.93f, 0.90f, 0.98f, 1.f};
constexpr Rgba kUiStroke{0.48f, 0.31f, 0.70f, 1.f};

constexpr Rgba kLeafFill{0.94f, 0.95f, 0.96f, 1.f};
constexpr Rgba kLeafStroke{0.45f, 0.50f, 0.56f, 1.f};

constexpr Rgba kHostBasicStroke{0.11f, 0.14f, 0.20f, 1.f};

const std::vector<std::string>& sectionOrder() {
	static const std::vector<std::string> kOrder = {
		"Core & Host UI",
		"3D, Mesh & Sim",
		"Nodes, Scripting, AI & CAD",
		"Plot, Vector & Layout",
		"Pixel & Generative Image",
		"Audio, Music & Show",
		"I/O, Network & FGF Print",
		"GPU, Raster, Fonts & Assets",
		"Other",
	};
	return kOrder;
}

std::string sectionForPack(const std::string& id) {
	static const std::unordered_map<std::string, std::string> kMap = {
		// Core & Host UI
		{"rigComponent", "Core & Host UI"},
		{"rigSystems", "Core & Host UI"},
		{"rigProjectComponent", "Core & Host UI"},
		{"rigProject", "Core & Host UI"},
		{"rigGui", "Core & Host UI"},
		{"rigImGui", "Core & Host UI"},
		{"rigImTui", "Core & Host UI"},
		{"rigDocumentShell", "Core & Host UI"},
		{"rigGraphLayout", "Core & Host UI"},

		// 3D, Mesh & Sim
		{"rigRender3D", "3D, Mesh & Sim"},
		{"rigVaseRenderer", "3D, Mesh & Sim"},
		{"rigObj", "3D, Mesh & Sim"},
		{"rigAssimp", "3D, Mesh & Sim"},
		{"rigMeshEdit", "3D, Mesh & Sim"},
		{"rigAtlas", "3D, Mesh & Sim"},
		{"rigSimComponent", "3D, Mesh & Sim"},
		{"rigPhysics", "3D, Mesh & Sim"},
		{"rigJolt", "3D, Mesh & Sim"},

		// Nodes, Scripting, AI & CAD
		{"rigNodeComponent", "Nodes, Scripting, AI & CAD"},
		{"rigNode", "Nodes, Scripting, AI & CAD"},
		{"rigNodeEditor", "Nodes, Scripting, AI & CAD"},
		{"rigMarkdown", "Nodes, Scripting, AI & CAD"},
		{"rigCodeEditor", "Nodes, Scripting, AI & CAD"},
		{"rigAcp", "Nodes, Scripting, AI & CAD"},
		{"rigAgentty", "Nodes, Scripting, AI & CAD"},
		{"rigLlmComponent", "Nodes, Scripting, AI & CAD"},
		{"rigLlm", "Nodes, Scripting, AI & CAD"},
		{"rigLlama", "Nodes, Scripting, AI & CAD"},
		{"rigLlmUi", "Nodes, Scripting, AI & CAD"},
		{"rigColibri", "Nodes, Scripting, AI & CAD"},
		{"rigVisionComponent", "Nodes, Scripting, AI & CAD"},
		{"rigHailo", "Nodes, Scripting, AI & CAD"},
		{"rigPython", "Nodes, Scripting, AI & CAD"},
		{"rigCadComponent", "Nodes, Scripting, AI & CAD"},
		{"rigManifold", "Nodes, Scripting, AI & CAD"},
		{"rigCad", "Nodes, Scripting, AI & CAD"},
		{"rigSolveSpace", "Nodes, Scripting, AI & CAD"},

		// Plot, Vector & Layout
		{"rigPlotComponent", "Plot, Vector & Layout"},
		{"rigColorspace", "Plot, Vector & Layout"},
		{"rigCompositor", "Plot, Vector & Layout"},
		{"rigSvg", "Plot, Vector & Layout"},
		{"rigViewWrite", "Plot, Vector & Layout"},
		{"rigPdfWrite", "Plot, Vector & Layout"},
		{"rigPdfRead", "Plot, Vector & Layout"},
		{"rigIdml", "Plot, Vector & Layout"},
		{"rigStoryComponent", "Plot, Vector & Layout"},
		{"rigLayoutComponent", "Plot, Vector & Layout"},
		{"rigLayout", "Plot, Vector & Layout"},
		{"rigDxf", "Plot, Vector & Layout"},
		{"rigGCode", "Plot, Vector & Layout"},
		{"rigGrbl", "Plot, Vector & Layout"},
		{"rigPlotter", "Plot, Vector & Layout"},
		{"rigPlotterUi", "Plot, Vector & Layout"},
		{"rigVectorUi", "Plot, Vector & Layout"},
		{"rigPlotFinders", "Plot, Vector & Layout"},
		{"rigPotrace", "Plot, Vector & Layout"},
		{"rigPlotStamp", "Plot, Vector & Layout"},
		{"rigTrace", "Plot, Vector & Layout"},
		{"rigTraceUi", "Plot, Vector & Layout"},
		{"rigComposition", "Plot, Vector & Layout"},
		{"rigPictureGate", "Plot, Vector & Layout"},
		{"rigPlotProcessors", "Plot, Vector & Layout"},
		{"rigPlotGenerators", "Plot, Vector & Layout"},
		{"rigVectorEditor", "Plot, Vector & Layout"},
		{"rigArtboards", "Plot, Vector & Layout"},

		// Pixel & Generative Image
		{"rigPixelComponent", "Pixel & Generative Image"},
		{"rigPixelFx", "Pixel & Generative Image"},
		{"rigPainty", "Pixel & Generative Image"},
		{"rigPixel", "Pixel & Generative Image"},
		{"rigPixelUi", "Pixel & Generative Image"},
		{"rigPixelPlotter", "Pixel & Generative Image"},
		{"rigPixelPlotterUi", "Pixel & Generative Image"},
		{"rigPsd", "Pixel & Generative Image"},
		{"rigGenImageComponent", "Pixel & Generative Image"},
		{"rigGenImage", "Pixel & Generative Image"},
		{"rigStableDiffusion", "Pixel & Generative Image"},

		// Audio, Music & Show
		{"rigShowComponent", "Audio, Music & Show"},
		{"rigMusicComponent", "Audio, Music & Show"},
		{"rigAnimComponent", "Audio, Music & Show"},
		{"rigAudio", "Audio, Music & Show"},
		{"rigScope", "Audio, Music & Show"},
		{"rigOpen303", "Audio, Music & Show"},
		{"rigDexed", "Audio, Music & Show"},
		{"rigAudioUi", "Audio, Music & Show"},
		{"rigMidi", "Audio, Music & Show"},
		{"rigVolca", "Audio, Music & Show"},
		{"rigAbletonLink", "Audio, Music & Show"},

		// I/O, Network & FGF Print
		{"rigSerial", "I/O, Network & FGF Print"},
		{"rigDmx", "I/O, Network & FGF Print"},
		{"rigOsc", "I/O, Network & FGF Print"},
		{"rigEspnow", "I/O, Network & FGF Print"},
		{"rigSacn", "I/O, Network & FGF Print"},
		{"rigEnttec", "I/O, Network & FGF Print"},
		{"rigNet", "I/O, Network & FGF Print"},
		{"rigNetScan", "I/O, Network & FGF Print"},
		{"rigJoystick", "I/O, Network & FGF Print"},
		{"rigTouch", "I/O, Network & FGF Print"},
		{"rigCast", "I/O, Network & FGF Print"},
		{"rigScreenCast", "I/O, Network & FGF Print"},
		{"rigEthereum", "I/O, Network & FGF Print"},
		{"rigPrintComponent", "I/O, Network & FGF Print"},
		{"rigSlice", "I/O, Network & FGF Print"},
		{"rigPBD", "I/O, Network & FGF Print"},
		{"rigMoonraker", "I/O, Network & FGF Print"},
		{"rigWebView", "I/O, Network & FGF Print"},

		// GPU, Raster, Fonts & Assets
		{"rigRendering", "GPU, Raster, Fonts & Assets"},
		{"rigGL", "GPU, Raster, Fonts & Assets"},
		{"rigBlend2D", "GPU, Raster, Fonts & Assets"},
		{"rigImage", "GPU, Raster, Fonts & Assets"},
		{"rigVideo", "GPU, Raster, Fonts & Assets"},
		{"rigOpenCV", "GPU, Raster, Fonts & Assets"},
		{"rigTrueType", "GPU, Raster, Fonts & Assets"},
		{"rigVarFont", "GPU, Raster, Fonts & Assets"},
		{"rigFontComponent", "GPU, Raster, Fonts & Assets"},
		{"rigUfo", "GPU, Raster, Fonts & Assets"},
		{"rigFont", "GPU, Raster, Fonts & Assets"},
		{"rigAssetLib", "GPU, Raster, Fonts & Assets"},
		{"rigAssetUi", "GPU, Raster, Fonts & Assets"},
		{"rigSQLite", "GPU, Raster, Fonts & Assets"},
	};
	if (const auto it = kMap.find(id); it != kMap.end()) {
		return it->second;
	}
	return "Other";
}

bool endsWith(const std::string& s, const std::string& suffix) {
	return s.size() >= suffix.size() &&
		   s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool isDataPack(const std::string& id) {
	return endsWith(id, "Component") || id == "rigColorspace" || id == "rigComposition";
}

bool isUiPack(const std::string& id) {
	return endsWith(id, "Ui") || id == "rigImGui" || id == "rigImTui" || id == "rigNodeEditor" ||
		   id == "rigCodeEditor" || id == "rigDocumentShell" || id == "rigAgentty";
}

bool isHostBasicPack(const std::string& id) {
	return id == "rigComponent" || id == "rigSystems" || id == "rigProjectComponent" ||
		   id == "rigProject" || id == "rigGui" || id == "rigImGui";
}

fs::path findPacksDir(const std::string& explicitDir) {
	if (!explicitDir.empty() && fs::is_directory(explicitDir)) {
		return fs::path(explicitDir);
	}
	// Walk upward from the executable directory and cwd looking for `packs/rigComponent/pack.json`.
	const std::vector<fs::path> seeds = {
		fs::path(AppPaths::getExecutableDir()),
		fs::current_path(),
	};
	for (const auto& seed : seeds) {
		fs::path cur = seed;
		for (int depth = 0; depth < 8 && !cur.empty(); ++depth) {
			const fs::path candidate = cur / "packs";
			if (fs::is_regular_file(candidate / "rigComponent" / "pack.json")) {
				return candidate;
			}
			const fs::path parent = cur.parent_path();
			if (parent == cur) {
				break;
			}
			cur = parent;
		}
	}
	return {};
}

std::map<std::string, PackInfo> scanPacks(const fs::path& packsDir) {
	std::map<std::string, PackInfo> packs;
	if (!fs::is_directory(packsDir)) {
		return packs;
	}
	for (const auto& entry : fs::directory_iterator(packsDir)) {
		if (!entry.is_directory()) {
			continue;
		}
		const fs::path manifest = entry.path() / "pack.json";
		if (!fs::is_regular_file(manifest)) {
			continue;
		}
		std::ifstream in(manifest);
		if (!in) {
			continue;
		}
		try {
			const nlohmann::json j = nlohmann::json::parse(in);
			PackInfo info;
			info.name = j.value("name", entry.path().filename().string());
			info.version = j.value("version", std::string{});
			info.description = j.value("description", std::string{});
			if (j.contains("dependencies") && j["dependencies"].is_array()) {
				std::unordered_set<std::string> seen;
				for (const auto& dep : j["dependencies"]) {
					std::string depName;
					if (dep.is_object()) {
						depName = dep.value("name", std::string{});
					} else if (dep.is_string()) {
						depName = dep.get<std::string>();
					}
					if (!depName.empty() && depName != info.name && seen.insert(depName).second) {
						info.deps.push_back(depName);
					}
				}
			}
			info.section = sectionForPack(info.name);
			info.isHostBasic = isHostBasicPack(info.name);
			packs[info.name] = std::move(info);
		} catch (const std::exception& exc) {
			spdlog::warn("packTree: failed to parse '{}': {}", manifest.string(), exc.what());
		}
	}

	// Compute reverse edges (dependents) and classify roles.
	for (const auto& [name, info] : packs) {
		for (const auto& dep : info.deps) {
			if (auto it = packs.find(dep); it != packs.end()) {
				it->second.dependents.push_back(name);
			}
		}
	}
	for (auto& [name, info] : packs) {
		std::sort(info.deps.begin(), info.deps.end());
		std::sort(info.dependents.begin(), info.dependents.end());
		if (isDataPack(name)) {
			info.role = PackRole::Data;
		} else if (isUiPack(name)) {
			info.role = PackRole::Ui;
		} else if (info.dependents.size() >= 2) {
			info.role = PackRole::Trunk;
		} else {
			info.role = PackRole::Leaf;
		}
	}

	// Hard reachability helper so optional CMake hooks skip redundant or reverse-cycle links.
	auto hardReachable = [&](const std::string& src, const std::string& dst) -> bool {
		std::unordered_set<std::string> vis;
		std::vector<std::string> stack{src};
		vis.insert(src);
		while (!stack.empty()) {
			const std::string cur = std::move(stack.back());
			stack.pop_back();
			const auto it = packs.find(cur);
			if (it == packs.end()) {
				continue;
			}
			for (const auto& nxt : it->second.dependents) {
				if (nxt == dst) {
					return true;
				}
				if (vis.insert(nxt).second) {
					stack.push_back(nxt);
				}
			}
		}
		return false;
	};

	// Scan CMakeLists.txt for soft/optional `if(TARGET rig...)` pack links.
	static const std::regex kOptTargetRe(
		R"(\b(?:else)?if\s*\(\s*TARGET\s+(rig[A-Za-z0-9_]+)\s*\))");
	for (auto& [name, info] : packs) {
		const fs::path cm = packsDir / name / "CMakeLists.txt";
		if (!fs::is_regular_file(cm)) {
			continue;
		}
		std::ifstream in(cm);
		if (!in) {
			continue;
		}
		std::string clean;
		std::string line;
		while (std::getline(in, line)) {
			if (const auto hash = line.find('#'); hash != std::string::npos) {
				line.erase(hash);
			}
			clean += line;
			clean += '\n';
		}
		std::set<std::string> found;
		for (std::sregex_iterator it(clean.begin(), clean.end(), kOptTargetRe), end; it != end;
			 ++it) {
			const std::string target = (*it)[1].str();
			if (target == name || packs.find(target) == packs.end()) {
				continue;
			}
			if (std::binary_search(info.deps.begin(), info.deps.end(), target)) {
				continue;
			}
			// Skip if already implied transitively by hard deps or if it would invert a hard edge.
			if (hardReachable(target, name) || hardReachable(name, target)) {
				continue;
			}
			found.insert(target);
		}
		for (const auto& dep : found) {
			info.optDeps.push_back(dep);
			packs[dep].optDependents.push_back(name);
		}
	}
	for (auto& [name, info] : packs) {
		std::sort(info.optDeps.begin(), info.optDeps.end());
		std::sort(info.optDependents.begin(), info.optDependents.end());
	}
	return packs;
}

void setOrder(MEcs& ecs, entt::entity e, int order) {
	if (!ecs.hasComponent<rigkit::ecs::CLayer>(e)) {
		ecs.addComponent(e, rigkit::ecs::CLayer{});
	}
	ecs.getComponent<rigkit::ecs::CLayer>(e).order = order;
}

CDrawStyle makeBoxStyle(const Rgba& fill, const Rgba& stroke, float strokeW) {
	CDrawStyle s;
	s.hasFill = fill.a > 0.f;
	s.setFillColor(fill.r, fill.g, fill.b, fill.a);
	s.hasStroke = strokeW > 0.f && stroke.a > 0.f;
	s.setStrokeColor(stroke.r, stroke.g, stroke.b, stroke.a);
	s.strokeWidth = strokeW;
	return s;
}

entt::entity addRect(MEcs& ecs, entt::entity page, float x, float y, float w, float h,
					 const CDrawStyle& style, int order, const std::string& name) {
	auto e = rig::makeRect(ecs, x, y, w, h, style, name);
	rig::parentTo(ecs, e, page);
	setOrder(ecs, e, order);
	return e;
}

entt::entity addText(MEcs& ecs, entt::entity page, entt::entity fontEnt, float x, float baselineY,
					 float fontSizeMm, const std::string& str, const Rgba& color, int order,
					 const std::string& name, float weight = 0.f) {
	auto e = ecs.createEntity(name);
	rigkit::ecs::CText run;
	run.text = str;
	run.font = fontEnt;
	run.fontSize = fontSizeMm;
	run.rgba = {color.r, color.g, color.b, color.a};
	run.useKerning = true;
	if (weight > 0.f) {
		run.axes.push_back({0x77676874, weight}); // 'wght'
	}
	ecs.addComponent(e, run);
	rigkit::ecs::CTransform xf;
	xf.position = {x, baselineY, 0.f};
	ecs.addComponent(e, xf);
	rig::parentTo(ecs, e, page);
	setOrder(ecs, e, order);
	return e;
}

entt::entity addPolylineArrow(MEcs& ecs, entt::entity page, const std::vector<glm::vec2>& pts,
							  const Rgba& color, float strokeW, float arrowLen, int order,
							  const std::string& name, bool dashed = false) {
	if (pts.size() < 2) {
		return entt::null;
	}
	auto e = ecs.createEntity(name);
	rigkit::ecs::CPath shaft;
	shaft.commands.push_back({rigkit::ecs::CPath::Cmd::MoveTo, pts[0], {}, {}});
	for (size_t i = 1; i < pts.size(); ++i) {
		shaft.commands.push_back({rigkit::ecs::CPath::Cmd::LineTo, pts[i], {}, {}});
	}

	auto makeArrowHead = [&](rigkit::ecs::CPath& dst) {
		const glm::vec2 tip = pts.back();
		const glm::vec2 prev = pts[pts.size() - 2];
		const glm::vec2 dir = tip - prev;
		const float len = std::hypot(dir.x, dir.y);
		if (len > 1e-3f && arrowLen > 0.f) {
			const glm::vec2 u = dir / len;
			const glm::vec2 n = {-u.y, u.x};
			const glm::vec2 left = tip - u * arrowLen + n * (arrowLen * 0.45f);
			const glm::vec2 right = tip - u * arrowLen - n * (arrowLen * 0.45f);
			dst.commands.push_back({rigkit::ecs::CPath::Cmd::MoveTo, left, {}, {}});
			dst.commands.push_back({rigkit::ecs::CPath::Cmd::LineTo, tip, {}, {}});
			dst.commands.push_back({rigkit::ecs::CPath::Cmd::LineTo, right, {}, {}});
		}
	};

	auto style = rig::stroke(color.r, color.g, color.b, color.a, strokeW);
	if (dashed) {
		style.dashPattern = {1.8f, 1.3f};
		ecs.addComponent(e, shaft);
		ecs.addComponent(e, style);
		rig::parentTo(ecs, e, page);
		setOrder(ecs, e, order);

		// Keep arrowhead solid so dash phase never clips the tip.
		auto headEnt = ecs.createEntity(name + "-hd");
		rigkit::ecs::CPath head;
		makeArrowHead(head);
		ecs.addComponent(headEnt, head);
		ecs.addComponent(headEnt, rig::stroke(color.r, color.g, color.b, color.a, strokeW));
		rig::parentTo(ecs, headEnt, page);
		setOrder(ecs, headEnt, order);
		return e;
	}

	makeArrowHead(shaft);
	ecs.addComponent(e, shaft);
	ecs.addComponent(e, style);
	rig::parentTo(ecs, e, page);
	setOrder(ecs, e, order);
	return e;
}

void roleColors(PackRole role, bool hostBasic, Rgba& fill, Rgba& stroke, float& strokeW) {
	switch (role) {
	case PackRole::Data:
		fill = kDataFill;
		stroke = kDataStroke;
		break;
	case PackRole::Trunk:
		fill = kTrunkFill;
		stroke = kTrunkStroke;
		break;
	case PackRole::Ui:
		fill = kUiFill;
		stroke = kUiStroke;
		break;
	case PackRole::Leaf:
	default:
		fill = kLeafFill;
		stroke = kLeafStroke;
		break;
	}
	strokeW = hostBasic ? 0.55f : 0.30f;
	if (hostBasic) {
		stroke = kHostBasicStroke;
	}
}

std::string truncateText(const std::string& s, size_t maxChars) {
	if (s.size() <= maxChars) {
		return s;
	}
	if (maxChars <= 3) {
		return s.substr(0, maxChars);
	}
	return s.substr(0, maxChars - 3) + "...";
}

std::string joinList(const std::vector<std::string>& items, const std::string& sep,
					 size_t maxItems) {
	std::string out;
	const size_t count = std::min(items.size(), maxItems);
	for (size_t i = 0; i < count; ++i) {
		if (i > 0) {
			out += sep;
		}
		out += items[i];
	}
	if (items.size() > maxItems) {
		out += sep + "+" + std::to_string(items.size() - maxItems);
	}
	return out;
}

entt::entity createSheet(MEcs& ecs, entt::entity fontEnt, int pageIndex, int totalPages,
						 const std::string& title, const std::string& subtitle) {
	auto page = ecs.createEntity("page-" + std::to_string(pageIndex));
	rigkit::ecs::CPage sheet;
	sheet.name = title;
	sheet.index = pageIndex;
	sheet.unit = "mm";
	sheet.width = kPageW;
	sheet.height = kPageH;
	ecs.addComponent(page, sheet);

	rigkit::ecs::CAnchor anchor;
	anchor.point = rigkit::ecs::CAnchor::kPointTopLeft;
	ecs.addComponent(page, anchor);

	// Paper backdrop.
	addRect(ecs, page, 0.f, 0.f, kPageW, kPageH, rig::fill(kPaper.r, kPaper.g, kPaper.b), 0,
			"paper-" + std::to_string(pageIndex));

	// Header title, subtitle, and rule.
	addText(ecs, page, fontEnt, kMarginX, kMarginTop + 5.0f, 5.2f, title, kInk, 40,
			"title-" + std::to_string(pageIndex), 650.f);
	if (!subtitle.empty()) {
		addText(ecs, page, fontEnt, kMarginX, kMarginTop + 9.8f, 2.7f, subtitle, kMuted, 40,
				"sub-" + std::to_string(pageIndex));
	}
	addRect(ecs, page, kMarginX, kMarginTop + 12.2f, kContentW, 0.3f,
			rig::fill(kRule.r, kRule.g, kRule.b), 40, "rule-top-" + std::to_string(pageIndex));

	// Footer rule + page number.
	const float footerY = kPageH - kMarginBot;
	addRect(ecs, page, kMarginX, footerY - 4.5f, kContentW, 0.25f,
			rig::fill(kRule.r, kRule.g, kRule.b), 40, "rule-bot-" + std::to_string(pageIndex));
	addText(ecs, page, fontEnt, kMarginX, footerY - 0.8f, 2.3f,
			"RigKit Pack Tree  |  RigWorks POD (.rig) -> rigGraphLayout -> rigPdfWrite", kMuted, 40,
			"foot-l-" + std::to_string(pageIndex));
	addText(ecs, page, fontEnt, kPageW - kMarginX - 24.f, footerY - 0.8f, 2.3f,
			"Page " + std::to_string(pageIndex + 1) + " / " + std::to_string(totalPages), kMuted,
			40, "foot-r-" + std::to_string(pageIndex));
	return page;
}

void drawLegendStrip(MEcs& ecs, entt::entity page, entt::entity fontEnt, float x, float y,
					 bool showOptional) {
	struct Item {
		const char* label;
		PackRole role;
		bool basic;
		float advance;
	};
	const Item items[] = {
		{"Data (*Component)", PackRole::Data, false, 36.f},
		{"Trunk (2+ deps)", PackRole::Trunk, false, 32.f},
		{"UI Chrome", PackRole::Ui, false, 26.f},
		{"Code / Leaf", PackRole::Leaf, false, 27.f},
		{"Host Basic", PackRole::Trunk, true, 26.f},
	};
	float cx = x;
	int idx = 0;
	for (const auto& item : items) {
		Rgba fill, stroke;
		float sw = 0.3f;
		roleColors(item.role, item.basic, fill, stroke, sw);
		addRect(ecs, page, cx, y, 4.2f, 3.4f, makeBoxStyle(fill, stroke, sw), 35,
				"leg-box-" + std::to_string(idx));
		addText(ecs, page, fontEnt, cx + 5.6f, y + 2.75f, 2.3f, item.label, kInk, 35,
				"leg-txt-" + std::to_string(idx));
		cx += item.advance;
		++idx;
	}
	// Solid arrow key.
	addPolylineArrow(ecs, page, {{cx, y + 1.8f}, {cx + 9.0f, y + 1.8f}}, kEdgeInk, 0.30f, 1.5f, 35,
					 "leg-hard-arr", false);
	addText(ecs, page, fontEnt, cx + 10.6f, y + 2.75f, 2.3f, "pack.json dep (trunk to leaf)",
			kMuted, 35, "leg-hard-txt");
	cx += 57.f;

	if (showOptional) {
		addPolylineArrow(ecs, page, {{cx, y + 1.8f}, {cx + 9.0f, y + 1.8f}}, kOptEdgeInk, 0.30f,
						 1.5f, 35, "leg-opt-arr", true);
		addText(ecs, page, fontEnt, cx + 10.6f, y + 2.75f, 2.3f,
				"Optional CMake hook (--no-optional)", kOptEdgeInk, 35, "leg-opt-txt");
	}
}

struct GraphNodeMeta {
	const PackInfo* info = nullptr;
	std::string subtitle;
};

struct GraphEdge {
	int from = 0;
	int to = 0;
	bool optional = false;
};

/// Remove any edge (u, v) when another path u -> ... -> v (length >= 2) exists.
std::vector<std::pair<int, int>> transitiveReduce(int numNodes,
												  const std::vector<std::pair<int, int>>& edges) {
	std::vector<std::vector<int>> adj(static_cast<size_t>(numNodes));
	for (const auto& [u, v] : edges) {
		if (u >= 0 && v >= 0 && u < numNodes && v < numNodes && u != v) {
			adj[static_cast<size_t>(u)].push_back(v);
		}
	}
	std::vector<std::pair<int, int>> out;
	out.reserve(edges.size());
	std::vector<int> vis(static_cast<size_t>(numNodes), 0);
	int stamp = 0;

	for (const auto& [u, v] : edges) {
		if (u < 0 || v < 0 || u >= numNodes || v >= numNodes || u == v) {
			continue;
		}
		++stamp;
		std::vector<int> stack;
		for (int nxt : adj[static_cast<size_t>(u)]) {
			if (nxt != v && vis[static_cast<size_t>(nxt)] != stamp) {
				vis[static_cast<size_t>(nxt)] = stamp;
				stack.push_back(nxt);
			}
		}
		bool reachable = false;
		while (!stack.empty()) {
			const int cur = stack.back();
			stack.pop_back();
			if (cur == v) {
				reachable = true;
				break;
			}
			for (int nxt : adj[static_cast<size_t>(cur)]) {
				if (vis[static_cast<size_t>(nxt)] != stamp) {
					vis[static_cast<size_t>(nxt)] = stamp;
					stack.push_back(nxt);
				}
			}
		}
		if (!reachable) {
			out.emplace_back(u, v);
		}
	}
	return out;
}

/// Run Sugiyama layout over `nodes`, fit into `[areaX, areaY, areaW, areaH]`, and emit ECS POD.
void emitDagDiagram(MEcs& ecs, entt::entity page, entt::entity fontEnt, int pageIdx,
					const std::vector<GraphNodeMeta>& nodes, const std::vector<GraphEdge>& edges,
					float areaX, float areaY, float areaW, float areaH) {
	if (nodes.empty()) {
		return;
	}

	rigkit::graph::GraphLayoutInput in;
	in.nodes.reserve(nodes.size());
	for (const auto& n : nodes) {
		const float titleChars = static_cast<float>(n.info->name.size());
		const float subChars = static_cast<float>(n.subtitle.size());
		const float w =
			std::clamp(std::max(titleChars * 2.05f + 6.5f, subChars * 1.25f + 5.5f), 26.f, 56.f);
		const float h = n.subtitle.empty() ? 8.2f : 11.8f;
		in.nodes.push_back({w, h});
	}
	in.edges.reserve(edges.size());
	for (const auto& e : edges) {
		in.edges.push_back({e.from, e.to});
	}

	auto computeScale = [&](const rigkit::graph::GraphLayoutResult& r) -> float {
		if (r.width <= 0.f || r.height <= 0.f) {
			return 1.f;
		}
		return std::min({1.f, areaW / r.width, areaH / r.height});
	};

	rigkit::graph::LayoutOptions optsTB;
	optsTB.direction = rigkit::graph::Direction::TopToBottom;
	optsTB.nodeSpacing = 5.0f;
	optsTB.rankSpacing = 12.0f;
	optsTB.componentSpacing = 9.0f;
	optsTB.virtualNodeSize = 2.5f;
	optsTB.maxRowWidth = areaW;

	auto laidTB = rigkit::graph::layoutDag(in, optsTB);
	const float scaleTB = computeScale(laidTB);

	// For very wide fan-out DAGs, try LeftToRight and pick it when it improves legibility.
	rigkit::graph::LayoutOptions optsLR = optsTB;
	optsLR.direction = rigkit::graph::Direction::LeftToRight;
	optsLR.nodeSpacing = 3.5f;
	optsLR.rankSpacing = 14.0f;
	optsLR.maxRowWidth = 0.f;
	auto laidLR = rigkit::graph::layoutDag(in, optsLR);
	const float scaleLR = computeScale(laidLR);

	const bool useLR = (scaleLR > scaleTB * 1.15f);
	const auto& laid = useLR ? laidLR : laidTB;
	const float scale = useLR ? scaleLR : scaleTB;

	const float drawW = laid.width * scale;
	const float drawH = laid.height * scale;
	const float ox = areaX + std::max(0.f, (areaW - drawW) * 0.5f);
	const float oy = areaY + std::max(0.f, (areaH - drawH) * 0.5f);

	const float arrowLen = std::clamp(1.8f * scale, 0.9f, 2.0f);
	const float edgeW = std::clamp(0.28f * scale, 0.16f, 0.32f);

	for (size_t i = 0; i < laid.edges.size(); ++i) {
		const bool isOpt = (i < edges.size()) && edges[i].optional;
		std::vector<glm::vec2> pts;
		pts.reserve(laid.edges[i].points.size());
		for (const auto& p : laid.edges[i].points) {
			pts.push_back({ox + p.x * scale, oy + p.y * scale});
		}
		addPolylineArrow(ecs, page, pts, isOpt ? kOptEdgeInk : kEdgeInk, edgeW, arrowLen,
						 isOpt ? 9 : 10, "p" + std::to_string(pageIdx) + "-e-" + std::to_string(i),
						 isOpt);
	}

	for (size_t i = 0; i < laid.nodes.size(); ++i) {
		const auto& box = laid.nodes[i];
		const auto& meta = nodes[i];
		const float bx = ox + box.x * scale;
		const float by = oy + box.y * scale;
		const float bw = box.width * scale;
		const float bh = box.height * scale;

		Rgba fill, stroke;
		float sw = 0.3f;
		roleColors(meta.info->role, meta.info->isHostBasic, fill, stroke, sw);
		addRect(ecs, page, bx, by, bw, bh, makeBoxStyle(fill, stroke, sw * std::max(scale, 0.65f)),
				20, "p" + std::to_string(pageIdx) + "-n-" + meta.info->name);

		const float padX = std::max(1.0f, 2.2f * scale);
		const float availW = std::max(2.f, bw - padX * 2.f);
		const float maxTitleByW =
			availW / (std::max<float>(1.f, static_cast<float>(meta.info->name.size())) * 0.56f);
		const float titleSize = std::min({2.85f * scale, maxTitleByW, bh * 0.42f});
		const float titleBaseY =
			meta.subtitle.empty() ? (by + bh * 0.5f + titleSize * 0.34f) : (by + bh * 0.44f);
		addText(ecs, page, fontEnt, bx + padX, titleBaseY, titleSize, meta.info->name, kInk, 30,
				"p" + std::to_string(pageIdx) + "-t-" + meta.info->name,
				meta.info->isHostBasic ? 650.f : 0.f);

		if (!meta.subtitle.empty()) {
			const float maxSubByW =
				availW / (std::max<float>(1.f, static_cast<float>(meta.subtitle.size())) * 0.54f);
			const float subSize = std::min({1.85f * scale, maxSubByW, bh * 0.28f});
			const float subBaseY = by + bh * 0.81f;
			addText(ecs, page, fontEnt, bx + padX, subBaseY, subSize, meta.subtitle, kMuted, 30,
					"p" + std::to_string(pageIdx) + "-s-" + meta.info->name);
		}
	}
}

} // namespace

PackTreeApp::PackTreeApp() {
	settings().appName = "example-packTree";
}

void PackTreeApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	rigkit::IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke-pack-tree")) {
		m_smoke = true;
	}
	if (args.hasFlag("all-edges")) {
		m_allEdges = true;
	}
	if (args.hasFlag("no-optional")) {
		m_showOptional = false;
	}
	if (args.hasFlag("optional")) {
		m_showOptional = true;
	}
	if (auto v = args.getValue("packs-dir")) {
		m_packsDir = *v;
	}
	if (auto v = args.getValue("out")) {
		m_outDir = *v;
	}
	if (args.hasFlag("help") || args.hasFlag("h")) {
		std::cout << "example-packTree - RigKit pack map to .rig + PDF via rigGraphLayout + "
					 "rigPdfWrite\n\n"
				  << "  --smoke-pack-tree  Generate files, validate output, and exit\n"
				  << "  --all-edges        Keep transitively redundant pack.json shortcut edges\n"
				  << "  --no-optional      Hide dashed optional CMake (if(TARGET ...)) edges\n"
				  << "  --optional         Show dashed optional CMake edges (default)\n"
				  << "  --packs-dir <dir>  Directory containing <pack>/pack.json folders\n"
				  << "  --out <dir>        Copy generated PDFs and .rig files here too\n"
				  << "  --help\n";
		std::exit(0);
	}
}

void PackTreeApp::setup() {
	m_engine->setClearColor(0.14f, 0.15f, 0.18f, 1.f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	auto projectPack = std::make_shared<rigkit::rigProject>();
	packs->registerPack(projectPack);
	packs->registerPack<rigkit::rigColorspace>();
	packs->registerPack<rigkit::rigGraphLayout>();
	auto pdfPack = std::make_shared<rigkit::rigPdfWrite>();
	packs->registerPack(pdfPack);
	packs->initAll();
	packs->setupAll();

	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}

	const fs::path packsDir = findPacksDir(m_packsDir);
	if (packsDir.empty()) {
		spdlog::error("packTree: could not locate packs/ directory (pass --packs-dir <dir>)");
		if (m_smoke) {
			std::exit(1);
		}
		return;
	}

	const auto packMap = scanPacks(packsDir);
	size_t totalEdges = 0;
	size_t totalOptEdges = 0;
	for (const auto& [name, info] : packMap) {
		totalEdges += info.deps.size();
		totalOptEdges += info.optDeps.size();
	}
	spdlog::info("packTree: scanned {} packs, {} hard + {} optional CMake edges from {}",
				 packMap.size(), totalEdges, totalOptEdges, packsDir.string());

	// Group packs by catalog section.
	std::map<std::string, std::vector<const PackInfo*>> bySection;
	for (const auto& [name, info] : packMap) {
		bySection[info.section].push_back(&info);
	}
	std::vector<std::string> activeSections;
	for (const auto& sec : sectionOrder()) {
		if (auto it = bySection.find(sec); it != bySection.end() && !it->second.empty()) {
			activeSections.push_back(sec);
		}
	}

	// Calculate total pages: 1 cover/backbone + domain pages + alphabetical index pages.
	constexpr int kIndexCols = 3;
	constexpr int kIndexRowsPerCol = 32;
	constexpr int kIndexPerPage = kIndexCols * kIndexRowsPerCol;
	const int indexPages =
		std::max(1, static_cast<int>((packMap.size() + kIndexPerPage - 1) / kIndexPerPage));
	const int totalPages = 1 + static_cast<int>(activeSections.size()) + indexPages;

	// Document envelope POD.
	auto project = ecs->createEntity("project");
	rigkit::ecs::CProject meta;
	meta.title = "RigKit Pack Dependency Tree";
	meta.author = "RigKit";
	meta.defaultUnit = "mm";
	meta.colorSpace = "srgb";
	ecs->addComponent(project, meta);
	rigkit::project::bindDocument(ecs->registry(), project);

	// Shared font asset.
	auto fontEnt = ecs->createEntity("font");
	rigkit::ecs::CAssetRef fontRef;
	fontRef.kind = rigkit::ecs::CAssetRef::Kind::Font;
	fontRef.path = "RobotoFlex.ttf";
	ecs->addComponent(fontEnt, fontRef);

	int pageIdx = 0;

	// --- Page 1: Cover + Ecosystem Backbone DAG (host basics + multi-dependent trunks) ---
	{
		std::vector<GraphNodeMeta> backboneNodes;
		std::unordered_map<std::string, int> indexByName;
		for (const auto& [name, info] : packMap) {
			if (info.isHostBasic || info.dependents.size() >= 2) {
				indexByName[name] = static_cast<int>(backboneNodes.size());
				const std::string subTag =
					std::to_string(info.dependents.size()) + " dependents" +
					(info.deps.empty() ? "" : (" | " + std::to_string(info.deps.size()) + " deps"));
				backboneNodes.push_back({&info, subTag});
			}
		}

		// Directed edges: dependency (trunk) -> dependent (child) so foundations sit on top/left.
		std::vector<std::pair<int, int>> rawBackboneEdges;
		for (const auto& node : backboneNodes) {
			const int childIdx = indexByName[node.info->name];
			for (const auto& dep : node.info->deps) {
				if (const auto it = indexByName.find(dep); it != indexByName.end()) {
					rawBackboneEdges.emplace_back(it->second, childIdx);
				}
			}
		}
		const auto hardBackbone =
			m_allEdges ? rawBackboneEdges
					   : transitiveReduce(static_cast<int>(backboneNodes.size()), rawBackboneEdges);
		const size_t hiddenBackbone = rawBackboneEdges.size() - hardBackbone.size();

		std::vector<GraphEdge> backboneEdges;
		backboneEdges.reserve(hardBackbone.size());
		for (const auto& [u, v] : hardBackbone) {
			backboneEdges.push_back({u, v, false});
		}
		size_t optBackboneCount = 0;
		if (m_showOptional) {
			for (const auto& node : backboneNodes) {
				const int childIdx = indexByName[node.info->name];
				for (const auto& dep : node.info->optDeps) {
					if (const auto it = indexByName.find(dep); it != indexByName.end()) {
						backboneEdges.push_back({it->second, childIdx, true});
						++optBackboneCount;
					}
				}
			}
		}

		std::string sub = std::to_string(packMap.size()) + " packs  |  " +
						  std::to_string(totalEdges) + " hard edges";
		if (m_showOptional && optBackboneCount > 0) {
			sub += " + " + std::to_string(optBackboneCount) + " optional shown";
		}
		sub += "  |  " + std::to_string(activeSections.size()) +
			   " domains  |  Backbone: Host Basics + trunks";
		if (!m_allEdges && hiddenBackbone > 0) {
			sub += "  |  " + std::to_string(hiddenBackbone) + " shortcuts hidden";
		}
		auto cover = createSheet(*ecs, fontEnt, pageIdx, totalPages,
								 "RigKit Pack Architecture & Backbone", sub);
		drawLegendStrip(*ecs, cover, fontEnt, kMarginX, kMarginTop + 14.0f, m_showOptional);

		const float diagTop = kMarginTop + 21.0f;
		const float diagH = kPageH - kMarginBot - kFooterH - diagTop;
		emitDagDiagram(*ecs, cover, fontEnt, pageIdx, backboneNodes, backboneEdges, kMarginX,
					   diagTop, kContentW, diagH);
		++pageIdx;
	}

	// --- Domain DAG pages ---
	for (const auto& sec : activeSections) {
		const auto& list = bySection[sec];
		std::unordered_map<std::string, int> localIdx;
		std::vector<GraphNodeMeta> secNodes;
		secNodes.reserve(list.size());
		for (const PackInfo* info : list) {
			localIdx[info->name] = static_cast<int>(secNodes.size());
			secNodes.push_back({info, {}});
		}

		std::vector<std::pair<int, int>> rawSecEdges;
		size_t crossCount = 0;
		for (auto& node : secNodes) {
			const int childIdx = localIdx[node.info->name];
			std::vector<std::string> extDeps;
			for (const auto& dep : node.info->deps) {
				if (const auto it = localIdx.find(dep); it != localIdx.end()) {
					rawSecEdges.emplace_back(it->second, childIdx);
				} else {
					extDeps.push_back(dep);
					++crossCount;
				}
			}
			if (!extDeps.empty()) {
				node.subtitle = "ext: " + truncateText(joinList(extDeps, ", ", 3), 34);
			}
		}

		const auto hardSec = m_allEdges
								 ? rawSecEdges
								 : transitiveReduce(static_cast<int>(secNodes.size()), rawSecEdges);
		const size_t hiddenSec = rawSecEdges.size() - hardSec.size();

		std::vector<GraphEdge> secEdges;
		secEdges.reserve(hardSec.size());
		for (const auto& [u, v] : hardSec) {
			secEdges.push_back({u, v, false});
		}
		size_t optSecCount = 0;
		if (m_showOptional) {
			for (const auto& node : secNodes) {
				const int childIdx = localIdx[node.info->name];
				for (const auto& dep : node.info->optDeps) {
					if (const auto it = localIdx.find(dep); it != localIdx.end()) {
						secEdges.push_back({it->second, childIdx, true});
						++optSecCount;
					}
				}
			}
		}

		std::string sub = std::to_string(list.size()) + " packs  |  " +
						  std::to_string(hardSec.size()) + " in-domain edges";
		if (m_showOptional && optSecCount > 0) {
			sub += " + " + std::to_string(optSecCount) + " optional";
		}
		if (!m_allEdges && hiddenSec > 0) {
			sub += " (" + std::to_string(hiddenSec) + " shortcuts hidden)";
		}
		sub += "  |  " + std::to_string(crossCount) +
			   " cross-domain refs (listed as ext: inside boxes)";
		auto sheet = createSheet(*ecs, fontEnt, pageIdx, totalPages, sec, sub);
		drawLegendStrip(*ecs, sheet, fontEnt, kMarginX, kMarginTop + 14.0f, m_showOptional);

		const float diagTop = kMarginTop + 21.0f;
		const float diagH = kPageH - kMarginBot - kFooterH - diagTop;
		emitDagDiagram(*ecs, sheet, fontEnt, pageIdx, secNodes, secEdges, kMarginX, diagTop,
					   kContentW, diagH);
		++pageIdx;
	}

	// --- Alphabetical Index pages ---
	std::vector<const PackInfo*> allSorted;
	allSorted.reserve(packMap.size());
	for (const auto& [name, info] : packMap) {
		allSorted.push_back(&info);
	}

	const float colW = (kContentW - 8.f) / static_cast<float>(kIndexCols);
	const float startY = kMarginTop + 18.0f;
	const float rowStep =
		(kPageH - kMarginBot - kFooterH - startY) / static_cast<float>(kIndexRowsPerCol);

	for (int ip = 0; ip < indexPages; ++ip) {
		const size_t begin = static_cast<size_t>(ip * kIndexPerPage);
		const size_t end = std::min(allSorted.size(), begin + static_cast<size_t>(kIndexPerPage));
		const std::string sub = "Alphabetical inventory (" + std::to_string(begin + 1) + "-" +
								std::to_string(end) + " of " + std::to_string(allSorted.size()) +
								")  |  pack name -> direct pack.json dependencies";
		auto sheet = createSheet(*ecs, fontEnt, pageIdx, totalPages, "Pack Index", sub);

		for (size_t i = begin; i < end; ++i) {
			const size_t local = i - begin;
			const int col = static_cast<int>(local / kIndexRowsPerCol);
			const int row = static_cast<int>(local % kIndexRowsPerCol);
			const float x = kMarginX + static_cast<float>(col) * (colW + 4.f);
			const float y = startY + static_cast<float>(row) * rowStep;

			const PackInfo* info = allSorted[i];
			Rgba fill, stroke;
			float sw = 0.25f;
			roleColors(info->role, info->isHostBasic, fill, stroke, sw);

			// Tiny role swatch + name + deps summary on one crisp row.
			addRect(*ecs, sheet, x, y - 2.3f, 2.2f, 2.6f, makeBoxStyle(fill, stroke, sw), 20,
					"idx-sw-" + info->name);

			const std::string depSummary =
				info->deps.empty() ? "(no pack deps)" : ("-> " + joinList(info->deps, ", ", 4));
			const std::string line = truncateText(info->name + "  " + depSummary, 54);
			addText(*ecs, sheet, fontEnt, x + 3.4f, y, 2.15f, line, kInk, 30,
					"idx-ln-" + info->name);
		}
		++pageIdx;
	}

	// --- Write .rig (RigWorks Contract JSON) and emit PDF via rigPdfWrite ---
	const fs::path exportDir = fs::path(AppPaths::getDataDir()) / "export";
	std::error_code ec;
	fs::create_directories(exportDir, ec);

	const fs::path rigOut = exportDir / "packs_tree.rig";
	const fs::path pdfOut = exportDir / "packs_tree.pdf";

	if (!projectPack->serializer().save(*ecs, rigOut.string())) {
		spdlog::error("packTree: failed to write {}", rigOut.string());
		if (m_smoke) {
			std::exit(1);
		}
		return;
	}
	spdlog::info("packTree: wrote {}", rigOut.string());

	rigkit::pdf::PdfExportOptions opts;
	opts.compressStreams = !m_smoke; // keep streams scannable in --smoke-pack-tree
	const auto written = pdfPack->writeFile(pdfOut.string(), opts);
	if (!written.ok) {
		spdlog::error("packTree: PDF emit failed ({} problem(s))", written.problems.size());
		for (const auto& prob : written.problems) {
			spdlog::error("  [{}] {} ({})", prob.code, prob.message, prob.entity);
		}
		if (m_smoke) {
			std::exit(1);
		}
		return;
	}
	spdlog::info("packTree: wrote {} ({} pages)", pdfOut.string(), totalPages);

	// --- Second PDF: single continuous vertical-scrolling tree (all 116 packs on one tall sheet)
	// ---
	const fs::path scrollRigOut = exportDir / "packs_tree_scroll.rig";
	const fs::path scrollPdfOut = exportDir / "packs_tree_scroll.pdf";
	{
		// Keep project envelope and shared font; clear book pages before building scroll tree.
		for (auto e : ecs->getAllEntities()) {
			if (e != project && e != fontEnt) {
				ecs->destroyEntity(e);
			}
		}
		ecs->getComponent<rigkit::ecs::CProject>(project).title =
			"RigKit Full Pack Tree (Vertical Scroll)";

		std::vector<const PackInfo*> connected;
		std::vector<const PackInfo*> standalone;
		for (const auto& [name, info] : packMap) {
			const bool hasHard = !info.deps.empty() || !info.dependents.empty();
			const bool hasOpt =
				m_showOptional && (!info.optDeps.empty() || !info.optDependents.empty());
			if (hasHard || hasOpt) {
				connected.push_back(&info);
			} else {
				standalone.push_back(&info);
			}
		}

		std::unordered_map<std::string, int> idxByName;
		rigkit::graph::GraphLayoutInput scrollIn;
		scrollIn.nodes.reserve(connected.size());
		for (size_t i = 0; i < connected.size(); ++i) {
			idxByName[connected[i]->name] = static_cast<int>(i);
			const float titleChars = static_cast<float>(connected[i]->name.size());
			const float w = std::clamp(titleChars * 2.0f + 6.5f, 26.f, 48.f);
			scrollIn.nodes.push_back({w, 8.6f});
		}

		std::vector<std::pair<int, int>> rawScrollEdges;
		for (const PackInfo* info : connected) {
			const int childIdx = idxByName[info->name];
			for (const auto& dep : info->deps) {
				if (const auto it = idxByName.find(dep); it != idxByName.end()) {
					rawScrollEdges.emplace_back(it->second, childIdx);
				}
			}
		}
		const auto hardScroll =
			m_allEdges ? rawScrollEdges
					   : transitiveReduce(static_cast<int>(connected.size()), rawScrollEdges);
		const size_t hiddenScroll = rawScrollEdges.size() - hardScroll.size();

		std::vector<GraphEdge> scrollEdges;
		scrollEdges.reserve(hardScroll.size());
		for (const auto& [u, v] : hardScroll) {
			scrollEdges.push_back({u, v, false});
		}
		size_t optScrollCount = 0;
		if (m_showOptional) {
			for (const PackInfo* info : connected) {
				const int childIdx = idxByName[info->name];
				for (const auto& dep : info->optDeps) {
					if (const auto it = idxByName.find(dep); it != idxByName.end()) {
						scrollEdges.push_back({it->second, childIdx, true});
						++optScrollCount;
					}
				}
			}
		}

		scrollIn.edges.reserve(scrollEdges.size());
		for (const auto& e : scrollEdges) {
			scrollIn.edges.push_back({e.from, e.to});
		}

		constexpr float kScrollW = 420.f;
		constexpr float kScrollMargin = 14.f;
		constexpr float kScrollContentW = kScrollW - kScrollMargin * 2.f;

		rigkit::graph::LayoutOptions sOpts;
		sOpts.direction = rigkit::graph::Direction::LeftToRight;
		sOpts.nodeSpacing = 3.2f;
		sOpts.rankSpacing = 22.0f;
		sOpts.componentSpacing = 12.0f;
		sOpts.virtualNodeSize = 2.6f;
		sOpts.maxRowWidth = kScrollContentW;

		const auto laid = rigkit::graph::layoutDag(scrollIn, sOpts);
		const float scale = (laid.width > kScrollContentW && laid.width > 0.f)
								? (kScrollContentW / laid.width)
								: 1.f;
		const float treeW = laid.width * scale;
		const float treeH = laid.height * scale;

		// Compute standalone grid height at the bottom of the vertical scroll.
		constexpr int kSoloCols = 7;
		const int soloRows =
			standalone.empty() ? 0
							   : static_cast<int>((standalone.size() + kSoloCols - 1) / kSoloCols);
		const float soloBlockH =
			standalone.empty() ? 0.f : (14.f + static_cast<float>(soloRows) * 10.5f);

		const float headerTop = kScrollMargin;
		const float treeTop = headerTop + 23.0f;
		const float soloTop = treeTop + treeH + (standalone.empty() ? 0.f : 12.0f);
		const float scrollH = std::min(4900.f, soloTop + soloBlockH + 16.0f);

		auto scrollPage = ecs->createEntity("scroll-page");
		rigkit::ecs::CPage sheet;
		sheet.name = "RigKit Full Pack Tree";
		sheet.index = 0;
		sheet.unit = "mm";
		sheet.width = kScrollW;
		sheet.height = scrollH;
		ecs->addComponent(scrollPage, sheet);

		rigkit::ecs::CAnchor anchor;
		anchor.point = rigkit::ecs::CAnchor::kPointTopLeft;
		ecs->addComponent(scrollPage, anchor);

		addRect(*ecs, scrollPage, 0.f, 0.f, kScrollW, scrollH,
				rig::fill(kPaper.r, kPaper.g, kPaper.b), 0, "scroll-paper");

		std::string sSub = std::to_string(packMap.size()) + " packs (" +
						   std::to_string(connected.size()) + " connected, " +
						   std::to_string(standalone.size()) + " standalone)  |  " +
						   std::to_string(hardScroll.size()) + " hard";
		if (m_showOptional && optScrollCount > 0) {
			sSub += " + " + std::to_string(optScrollCount) + " optional dashed";
		}
		if (!m_allEdges && hiddenScroll > 0) {
			sSub += " (" + std::to_string(hiddenScroll) + " shortcuts hidden)";
		}
		sSub += "  |  Left to right = foundation to leaf";

		addText(*ecs, scrollPage, fontEnt, kScrollMargin, headerTop + 5.2f, 5.4f,
				"RigKit Full Pack Tree (Vertical Scroll)", kInk, 40, "scroll-title", 650.f);
		addText(*ecs, scrollPage, fontEnt, kScrollMargin, headerTop + 10.0f, 2.7f, sSub, kMuted, 40,
				"scroll-sub");
		addRect(*ecs, scrollPage, kScrollMargin, headerTop + 12.4f, kScrollContentW, 0.3f,
				rig::fill(kRule.r, kRule.g, kRule.b), 40, "scroll-rule-top");
		drawLegendStrip(*ecs, scrollPage, fontEnt, kScrollMargin, headerTop + 14.5f,
						m_showOptional);

		const float ox = kScrollMargin + std::max(0.f, (kScrollContentW - treeW) * 0.5f);
		const float oy = treeTop;
		const float arrowLen = std::clamp(1.8f * scale, 1.0f, 2.0f);
		const float edgeW = std::clamp(0.28f * scale, 0.18f, 0.32f);

		for (size_t i = 0; i < laid.edges.size(); ++i) {
			const bool isOpt = (i < scrollEdges.size()) && scrollEdges[i].optional;
			std::vector<glm::vec2> pts;
			pts.reserve(laid.edges[i].points.size());
			for (const auto& p : laid.edges[i].points) {
				pts.push_back({ox + p.x * scale, oy + p.y * scale});
			}
			addPolylineArrow(*ecs, scrollPage, pts, isOpt ? kOptEdgeInk : kEdgeInk, edgeW, arrowLen,
							 isOpt ? 9 : 10, "sc-e-" + std::to_string(i), isOpt);
		}

		for (size_t i = 0; i < laid.nodes.size(); ++i) {
			const auto& box = laid.nodes[i];
			const PackInfo* info = connected[i];
			const float bx = ox + box.x * scale;
			const float by = oy + box.y * scale;
			const float bw = box.width * scale;
			const float bh = box.height * scale;

			Rgba fill, stroke;
			float sw = 0.3f;
			roleColors(info->role, info->isHostBasic, fill, stroke, sw);
			addRect(*ecs, scrollPage, bx, by, bw, bh,
					makeBoxStyle(fill, stroke, sw * std::max(scale, 0.7f)), 20,
					"sc-n-" + info->name);

			const float padX = std::max(1.2f, 2.2f * scale);
			const float availW = std::max(2.f, bw - padX * 2.f);
			const float maxTitleByW =
				availW / (std::max<float>(1.f, static_cast<float>(info->name.size())) * 0.56f);
			const float titleSize = std::min({2.65f * scale, maxTitleByW, bh * 0.42f});
			const float titleBaseY = by + bh * 0.45f;
			addText(*ecs, scrollPage, fontEnt, bx + padX, titleBaseY, titleSize, info->name, kInk,
					30, "sc-t-" + info->name, info->isHostBasic ? 650.f : 0.f);

			const std::string tag = truncateText(info->section, 24);
			const float maxSubByW =
				availW / (std::max<float>(1.f, static_cast<float>(tag.size())) * 0.54f);
			const float subSize = std::min({1.55f * scale, maxSubByW, bh * 0.25f});
			addText(*ecs, scrollPage, fontEnt, bx + padX, by + bh * 0.82f, subSize, tag, kMuted, 30,
					"sc-s-" + info->name);
		}

		if (!standalone.empty()) {
			addRect(*ecs, scrollPage, kScrollMargin, soloTop, kScrollContentW, 0.3f,
					rig::fill(kRule.r, kRule.g, kRule.b), 35, "sc-solo-rule");
			addText(*ecs, scrollPage, fontEnt, kScrollMargin, soloTop + 6.0f, 3.4f,
					"Standalone Packs (no pack.json dependencies or dependents)", kInk, 35,
					"sc-solo-title", 600.f);
			const float cellGap = 4.f;
			const float cellW = (kScrollContentW - cellGap * static_cast<float>(kSoloCols - 1)) /
								static_cast<float>(kSoloCols);
			for (size_t i = 0; i < standalone.size(); ++i) {
				const int col = static_cast<int>(i % kSoloCols);
				const int row = static_cast<int>(i / kSoloCols);
				const float bx = kScrollMargin + static_cast<float>(col) * (cellW + cellGap);
				const float by = soloTop + 10.0f + static_cast<float>(row) * 10.5f;
				const PackInfo* info = standalone[i];
				Rgba fill, stroke;
				float sw = 0.3f;
				roleColors(info->role, info->isHostBasic, fill, stroke, sw);
				addRect(*ecs, scrollPage, bx, by, cellW, 7.8f, makeBoxStyle(fill, stroke, sw), 20,
						"sc-solo-n-" + info->name);
				addText(*ecs, scrollPage, fontEnt, bx + 2.2f, by + 5.1f, 2.5f, info->name, kInk, 30,
						"sc-solo-t-" + info->name, info->isHostBasic ? 650.f : 0.f);
			}
		}

		// Footer on scroll page.
		const float footerY = scrollH - 6.0f;
		addRect(*ecs, scrollPage, kScrollMargin, footerY - 4.2f, kScrollContentW, 0.25f,
				rig::fill(kRule.r, kRule.g, kRule.b), 40, "sc-foot-rule");
		addText(*ecs, scrollPage, fontEnt, kScrollMargin, footerY - 0.6f, 2.3f,
				"RigKit Full Pack Tree  |  RigWorks POD (.rig) -> rigGraphLayout -> rigPdfWrite",
				kMuted, 40, "sc-foot-l");
		addText(*ecs, scrollPage, fontEnt, kScrollW - kScrollMargin - 36.f, footerY - 0.6f, 2.3f,
				"Single Vertical Scroll Sheet", kMuted, 40, "sc-foot-r");

		if (!projectPack->serializer().save(*ecs, scrollRigOut.string())) {
			spdlog::error("packTree: failed to write {}", scrollRigOut.string());
			if (m_smoke) {
				std::exit(1);
			}
			return;
		}
		const auto scrollWritten = pdfPack->writeFile(scrollPdfOut.string(), opts);
		if (!scrollWritten.ok) {
			spdlog::error("packTree: scroll PDF emit failed ({} problem(s))",
						  scrollWritten.problems.size());
			if (m_smoke) {
				std::exit(1);
			}
			return;
		}
		spdlog::info("packTree: wrote {} ({:.0f} x {:.0f} mm vertical scroll)",
					 scrollPdfOut.string(), kScrollW, scrollH);
	}

	if (!m_outDir.empty()) {
		const fs::path dstDir(m_outDir);
		fs::create_directories(dstDir, ec);
		fs::copy_file(pdfOut, dstDir / "packs_tree.pdf", fs::copy_options::overwrite_existing, ec);
		fs::copy_file(rigOut, dstDir / "packs_tree.rig", fs::copy_options::overwrite_existing, ec);
		fs::copy_file(scrollPdfOut, dstDir / "packs_tree_scroll.pdf",
					  fs::copy_options::overwrite_existing, ec);
		fs::copy_file(scrollRigOut, dstDir / "packs_tree_scroll.rig",
					  fs::copy_options::overwrite_existing, ec);
		spdlog::info("packTree: copied outputs to {}", dstDir.string());
	}

	if (m_smoke) {
		const auto pdfSize = fs::file_size(pdfOut, ec);
		const auto scrollPdfSize = fs::file_size(scrollPdfOut, ec);
		if (ec || pdfSize < 1024 || scrollPdfSize < 1024) {
			spdlog::error("packTree --smoke-pack-tree: PDF missing or tiny");
			std::exit(1);
		}
		const auto rigSize = fs::file_size(rigOut, ec);
		if (ec || rigSize < 512) {
			spdlog::error("packTree --smoke-pack-tree: .rig missing or tiny");
			std::exit(1);
		}
		std::ifstream in(pdfOut, std::ios::binary);
		const std::string bytes((std::istreambuf_iterator<char>(in)),
								std::istreambuf_iterator<char>());
		if (bytes.find("%PDF") == std::string::npos) {
			spdlog::error("packTree --smoke-pack-tree: missing %PDF header");
			std::exit(1);
		}
		if (bytes.find("/Type /Page") == std::string::npos &&
			bytes.find("/Type/Page") == std::string::npos) {
			spdlog::error("packTree --smoke-pack-tree: missing /Page entries");
			std::exit(1);
		}
		if (bytes.find("RigKit Pack Dependency Tree") == std::string::npos) {
			spdlog::error("packTree --smoke-pack-tree: missing document title metadata");
			std::exit(1);
		}
		spdlog::info("packTree --smoke-pack-tree: ok (book={} bytes/{} pages, scroll={} bytes, "
					 "rig={} bytes)",
					 pdfSize, totalPages, scrollPdfSize, rigSize);
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
	}
}
