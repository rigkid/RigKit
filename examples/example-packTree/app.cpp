#include "app.h"

#include "GraphLayout.h"
#include "rigGraphLayout.h"
#include "rigPdfWrite.h"

#include "core/json.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "packs/rigColorspace/src/rigColorspace.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigImGui/src/Canvas2D.h"
#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/SelectableText.h"
#include "packs/rigImGui/src/rigImGui.h"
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
#include "CSpatialFrame.h"
#include "CText.h"
#include "CTransform.h"
#include "DocumentEnvelope.h"
#include "rig/create.h"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_internal.h>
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
		{"rigOnnx", "Nodes, Scripting, AI & CAD"},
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
		{"rigConvolution", "GPU, Raster, Fonts & Assets"},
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

entt::entity initDocumentEnvelope(MEcs& ecs, const std::string& title, entt::entity& fontEnt) {
	ecs.clear();

	auto project = ecs.createEntity("project");
	rigkit::ecs::CProject meta;
	meta.title = title;
	meta.author = "RigKit";
	meta.defaultUnit = "mm";
	meta.colorSpace = "srgb";
	ecs.addComponent(project, meta);
	rigkit::project::bindDocument(ecs.registry(), project);

	fontEnt = ecs.createEntity("font");
	rigkit::ecs::CAssetRef fontRef;
	fontRef.kind = rigkit::ecs::CAssetRef::Kind::Font;
	fontRef.path = "RobotoFlex.ttf";
	ecs.addComponent(fontEnt, fontRef);
	return project;
}

int buildBookScene(MEcs& ecs, const std::map<std::string, PackInfo>& packMap, size_t totalEdges,
				   bool allEdges, bool showOptional) {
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

	constexpr int kIndexCols = 3;
	constexpr int kIndexRowsPerCol = 32;
	constexpr int kIndexPerPage = kIndexCols * kIndexRowsPerCol;
	const int indexPages =
		std::max(1, static_cast<int>((packMap.size() + kIndexPerPage - 1) / kIndexPerPage));
	const int totalPages = 1 + static_cast<int>(activeSections.size()) + indexPages;

	entt::entity fontEnt = entt::null;
	initDocumentEnvelope(ecs, "RigKit Pack Dependency Tree", fontEnt);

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
			allEdges ? rawBackboneEdges
					 : transitiveReduce(static_cast<int>(backboneNodes.size()), rawBackboneEdges);
		const size_t hiddenBackbone = rawBackboneEdges.size() - hardBackbone.size();

		std::vector<GraphEdge> backboneEdges;
		backboneEdges.reserve(hardBackbone.size());
		for (const auto& [u, v] : hardBackbone) {
			backboneEdges.push_back({u, v, false});
		}
		size_t optBackboneCount = 0;
		if (showOptional) {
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
		if (showOptional && optBackboneCount > 0) {
			sub += " + " + std::to_string(optBackboneCount) + " optional shown";
		}
		sub += "  |  " + std::to_string(activeSections.size()) +
			   " domains  |  Backbone: Host Basics + trunks";
		if (!allEdges && hiddenBackbone > 0) {
			sub += "  |  " + std::to_string(hiddenBackbone) + " shortcuts hidden";
		}
		auto cover = createSheet(ecs, fontEnt, pageIdx, totalPages,
								 "RigKit Pack Architecture & Backbone", sub);
		drawLegendStrip(ecs, cover, fontEnt, kMarginX, kMarginTop + 14.0f, showOptional);

		const float diagTop = kMarginTop + 21.0f;
		const float diagH = kPageH - kMarginBot - kFooterH - diagTop;
		emitDagDiagram(ecs, cover, fontEnt, pageIdx, backboneNodes, backboneEdges, kMarginX,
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

		const auto hardSec = allEdges
								 ? rawSecEdges
								 : transitiveReduce(static_cast<int>(secNodes.size()), rawSecEdges);
		const size_t hiddenSec = rawSecEdges.size() - hardSec.size();

		std::vector<GraphEdge> secEdges;
		secEdges.reserve(hardSec.size());
		for (const auto& [u, v] : hardSec) {
			secEdges.push_back({u, v, false});
		}
		size_t optSecCount = 0;
		if (showOptional) {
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
		if (showOptional && optSecCount > 0) {
			sub += " + " + std::to_string(optSecCount) + " optional";
		}
		if (!allEdges && hiddenSec > 0) {
			sub += " (" + std::to_string(hiddenSec) + " shortcuts hidden)";
		}
		sub += "  |  " + std::to_string(crossCount) +
			   " cross-domain refs (listed as ext: inside boxes)";
		auto sheet = createSheet(ecs, fontEnt, pageIdx, totalPages, sec, sub);
		drawLegendStrip(ecs, sheet, fontEnt, kMarginX, kMarginTop + 14.0f, showOptional);

		const float diagTop = kMarginTop + 21.0f;
		const float diagH = kPageH - kMarginBot - kFooterH - diagTop;
		emitDagDiagram(ecs, sheet, fontEnt, pageIdx, secNodes, secEdges, kMarginX, diagTop,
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
		auto sheet = createSheet(ecs, fontEnt, pageIdx, totalPages, "Pack Index", sub);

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

			addRect(ecs, sheet, x, y - 2.3f, 2.2f, 2.6f, makeBoxStyle(fill, stroke, sw), 20,
					"idx-sw-" + info->name);

			const std::string depSummary =
				info->deps.empty() ? "(no pack deps)" : ("-> " + joinList(info->deps, ", ", 4));
			const std::string line = truncateText(info->name + "  " + depSummary, 54);
			addText(ecs, sheet, fontEnt, x + 3.4f, y, 2.15f, line, kInk, 30,
					"idx-ln-" + info->name);
		}
		++pageIdx;
	}

	return totalPages;
}

float buildScrollScene(MEcs& ecs, const std::map<std::string, PackInfo>& packMap, bool allEdges,
					   bool showOptional) {
	entt::entity fontEnt = entt::null;
	initDocumentEnvelope(ecs, "RigKit Full Pack Tree (Vertical Scroll)", fontEnt);

	std::vector<const PackInfo*> connected;
	std::vector<const PackInfo*> standalone;
	for (const auto& [name, info] : packMap) {
		const bool hasHard = !info.deps.empty() || !info.dependents.empty();
		const bool hasOpt =
			showOptional && (!info.optDeps.empty() || !info.optDependents.empty());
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
		allEdges ? rawScrollEdges
				 : transitiveReduce(static_cast<int>(connected.size()), rawScrollEdges);
	const size_t hiddenScroll = rawScrollEdges.size() - hardScroll.size();

	std::vector<GraphEdge> scrollEdges;
	scrollEdges.reserve(hardScroll.size());
	for (const auto& [u, v] : hardScroll) {
		scrollEdges.push_back({u, v, false});
	}
	size_t optScrollCount = 0;
	if (showOptional) {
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

	constexpr int kSoloCols = 7;
	const int soloRows =
		standalone.empty() ? 0 : static_cast<int>((standalone.size() + kSoloCols - 1) / kSoloCols);
	const float soloBlockH =
		standalone.empty() ? 0.f : (14.f + static_cast<float>(soloRows) * 10.5f);

	const float headerTop = kScrollMargin;
	const float treeTop = headerTop + 23.0f;
	const float soloTop = treeTop + treeH + (standalone.empty() ? 0.f : 12.0f);
	const float scrollH = std::min(4900.f, soloTop + soloBlockH + 16.f);

	auto scrollPage = ecs.createEntity("scroll-page");
	rigkit::ecs::CPage sheet;
	sheet.name = "RigKit Full Pack Tree";
	sheet.index = 0;
	sheet.unit = "mm";
	sheet.width = kScrollW;
	sheet.height = scrollH;
	ecs.addComponent(scrollPage, sheet);

	rigkit::ecs::CAnchor anchor;
	anchor.point = rigkit::ecs::CAnchor::kPointTopLeft;
	ecs.addComponent(scrollPage, anchor);

	addRect(ecs, scrollPage, 0.f, 0.f, kScrollW, scrollH, rig::fill(kPaper.r, kPaper.g, kPaper.b),
			0, "scroll-paper");

	std::string sSub = std::to_string(packMap.size()) + " packs (" +
					   std::to_string(connected.size()) + " connected, " +
					   std::to_string(standalone.size()) + " standalone)  |  " +
					   std::to_string(hardScroll.size()) + " hard";
	if (showOptional && optScrollCount > 0) {
		sSub += " + " + std::to_string(optScrollCount) + " optional dashed";
	}
	if (!allEdges && hiddenScroll > 0) {
		sSub += " (" + std::to_string(hiddenScroll) + " shortcuts hidden)";
	}
	sSub += "  |  Left to right = foundation to leaf";

	addText(ecs, scrollPage, fontEnt, kScrollMargin, headerTop + 5.2f, 5.4f,
			"RigKit Full Pack Tree (Vertical Scroll)", kInk, 40, "scroll-title", 650.f);
	addText(ecs, scrollPage, fontEnt, kScrollMargin, headerTop + 10.0f, 2.7f, sSub, kMuted, 40,
			"scroll-sub");
	addRect(ecs, scrollPage, kScrollMargin, headerTop + 12.4f, kScrollContentW, 0.3f,
			rig::fill(kRule.r, kRule.g, kRule.b), 40, "scroll-rule-top");
	drawLegendStrip(ecs, scrollPage, fontEnt, kScrollMargin, headerTop + 14.5f, showOptional);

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
		addPolylineArrow(ecs, scrollPage, pts, isOpt ? kOptEdgeInk : kEdgeInk, edgeW, arrowLen,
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
		addRect(ecs, scrollPage, bx, by, bw, bh,
				makeBoxStyle(fill, stroke, sw * std::max(scale, 0.7f)), 20, "sc-n-" + info->name);

		const float padX = std::max(1.2f, 2.2f * scale);
		const float availW = std::max(2.f, bw - padX * 2.f);
		const float maxTitleByW =
			availW / (std::max<float>(1.f, static_cast<float>(info->name.size())) * 0.56f);
		const float titleSize = std::min({2.65f * scale, maxTitleByW, bh * 0.42f});
		const float titleBaseY = by + bh * 0.45f;
		addText(ecs, scrollPage, fontEnt, bx + padX, titleBaseY, titleSize, info->name, kInk, 30,
				"sc-t-" + info->name, info->isHostBasic ? 650.f : 0.f);

		const std::string tag = truncateText(info->section, 24);
		const float maxSubByW =
			availW / (std::max<float>(1.f, static_cast<float>(tag.size())) * 0.54f);
		const float subSize = std::min({1.55f * scale, maxSubByW, bh * 0.25f});
		addText(ecs, scrollPage, fontEnt, bx + padX, by + bh * 0.82f, subSize, tag, kMuted, 30,
				"sc-s-" + info->name);
	}

	if (!standalone.empty()) {
		addRect(ecs, scrollPage, kScrollMargin, soloTop, kScrollContentW, 0.3f,
				rig::fill(kRule.r, kRule.g, kRule.b), 35, "sc-solo-rule");
		addText(ecs, scrollPage, fontEnt, kScrollMargin, soloTop + 6.0f, 3.4f,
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
			addRect(ecs, scrollPage, bx, by, cellW, 7.8f, makeBoxStyle(fill, stroke, sw), 20,
					"sc-solo-n-" + info->name);
			addText(ecs, scrollPage, fontEnt, bx + 2.2f, by + 5.1f, 2.5f, info->name, kInk, 30,
					"sc-solo-t-" + info->name, info->isHostBasic ? 650.f : 0.f);
		}
	}

	const float footerY = scrollH - 6.0f;
	addRect(ecs, scrollPage, kScrollMargin, footerY - 4.2f, kScrollContentW, 0.25f,
			rig::fill(kRule.r, kRule.g, kRule.b), 40, "sc-foot-rule");
	addText(ecs, scrollPage, fontEnt, kScrollMargin, footerY - 0.6f, 2.3f,
			"RigKit Full Pack Tree  |  RigWorks POD (.rig) -> rigGraphLayout -> rigPdfWrite",
			kMuted, 40, "sc-foot-l");
	addText(ecs, scrollPage, fontEnt, kScrollW - kScrollMargin - 36.f, footerY - 0.6f, 2.3f,
			"Single Vertical Scroll Sheet", kMuted, 40, "sc-foot-r");
	return scrollH;
}

// --- Page viewer renderer over ECS POD entities (CPage / CRectangle / CPath / CText) ---

ImU32 toImCol(float r, float g, float b, float a) {
	auto c = [](float v) { return static_cast<int>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
	return IM_COL32(c(r), c(g), c(b), c(a));
}

rigkit::ecs::CSpatialFrame pageSpatialFrame() {
	rigkit::ecs::CSpatialFrame f;
	f.space = rigkit::ecs::CSpatialFrame::kSpace2D;
	f.unit = "mm";
	f.right = rigkit::ecs::CSpatialFrame::kAxisPosX;
	f.up = rigkit::ecs::CSpatialFrame::kAxisNegY;
	return f;
}

void drawDashedPolyline(ImDrawList* dl, const rigkit::CanvasMap2D& map,
						const std::vector<glm::vec2>& pts, ImU32 col, float thicknessPx,
						const std::vector<float>& patternMm) {
	if (pts.size() < 2) {
		return;
	}
	if (patternMm.empty()) {
		std::vector<ImVec2> screen;
		screen.reserve(pts.size());
		for (const auto& p : pts) {
			screen.push_back(map.toScreen(p));
		}
		dl->AddPolyline(screen.data(), static_cast<int>(screen.size()), col, ImDrawFlags_None,
						thicknessPx);
		return;
	}

	size_t patIdx = 0;
	bool drawOn = true;
	float rem = std::max(0.05f, patternMm[0]);

	for (size_t i = 1; i < pts.size(); ++i) {
		glm::vec2 a = pts[i - 1];
		const glm::vec2 b = pts[i];
		const glm::vec2 d = b - a;
		float segLen = std::hypot(d.x, d.y);
		if (segLen < 1e-5f) {
			continue;
		}
		const glm::vec2 dir = d / segLen;
		while (segLen > 1e-5f) {
			const float step = std::min(segLen, rem);
			const glm::vec2 next = a + dir * step;
			if (drawOn) {
				dl->AddLine(map.toScreen(a), map.toScreen(next), col, thicknessPx);
			}
			a = next;
			segLen -= step;
			rem -= step;
			if (rem <= 1e-5f) {
				patIdx = (patIdx + 1) % patternMm.size();
				drawOn = !drawOn;
				rem = std::max(0.05f, patternMm[patIdx]);
			}
		}
	}
}

void drawPageEntities(ImDrawList* dl, MEcs& ecs, entt::entity page,
					  const rigkit::CanvasMap2D& map) {
	auto& reg = ecs.registry();
	if (page == entt::null || !reg.valid(page)) {
		return;
	}

	struct DrawItem {
		entt::entity e = entt::null;
		int order = 0;
	};
	std::vector<DrawItem> items;
	for (auto e : ecs.view<rigkit::ecs::CRelationship>()) {
		if (ecs.getComponent<rigkit::ecs::CRelationship>(e).parent != page) {
			continue;
		}
		int order = 0;
		if (reg.all_of<rigkit::ecs::CLayer>(e)) {
			const auto& layer = reg.get<rigkit::ecs::CLayer>(e);
			if (!layer.visible) {
				continue;
			}
			order = layer.order;
		}
		items.push_back({e, order});
	}
	std::stable_sort(items.begin(), items.end(),
					 [](const DrawItem& a, const DrawItem& b) { return a.order < b.order; });

	ImFont* font = ImGui::GetFont();

	for (const auto& item : items) {
		const entt::entity e = item.e;

		if (reg.all_of<rigkit::ecs::CRectangle, rigkit::ecs::CTransform, CDrawStyle>(e)) {
			const auto& r = reg.get<rigkit::ecs::CRectangle>(e);
			const auto& xf = reg.get<rigkit::ecs::CTransform>(e);
			const auto& st = reg.get<CDrawStyle>(e);
			const ImVec2 p0 = map.toScreen({xf.position.x, xf.position.y});
			const ImVec2 p1 = map.toScreen({xf.position.x + r.width, xf.position.y + r.height});
			if (st.hasFill && st.fillA > 0.f) {
				dl->AddRectFilled(p0, p1, toImCol(st.fillR, st.fillG, st.fillB, st.fillA));
			}
			if (st.hasStroke && st.strokeA > 0.f && st.strokeWidth > 0.f) {
				const float swPx = std::max(1.f, st.strokeWidth * map.scale);
				dl->AddRect(p0, p1, toImCol(st.strokeR, st.strokeG, st.strokeB, st.strokeA), 0.f, 0,
							swPx);
			}
		}

		if (reg.all_of<rigkit::ecs::CPath, CDrawStyle>(e)) {
			const auto& path = reg.get<rigkit::ecs::CPath>(e);
			const auto& st = reg.get<CDrawStyle>(e);
			if (st.hasStroke && st.strokeA > 0.f && st.strokeWidth > 0.f) {
				const ImU32 col = toImCol(st.strokeR, st.strokeG, st.strokeB, st.strokeA);
				const float swPx = std::max(1.f, st.strokeWidth * map.scale);
				std::vector<glm::vec2> sub;
				for (const auto& cmd : path.commands) {
					if (cmd.type == rigkit::ecs::CPath::Cmd::MoveTo) {
						if (sub.size() >= 2) {
							drawDashedPolyline(dl, map, sub, col, swPx, st.dashPattern);
						}
						sub.clear();
						sub.push_back(cmd.p);
					} else if (cmd.type == rigkit::ecs::CPath::Cmd::LineTo) {
						sub.push_back(cmd.p);
					} else if (cmd.type == rigkit::ecs::CPath::Cmd::Close) {
						if (sub.size() >= 2) {
							sub.push_back(sub.front());
							drawDashedPolyline(dl, map, sub, col, swPx, st.dashPattern);
						}
						sub.clear();
					}
				}
				if (sub.size() >= 2) {
					drawDashedPolyline(dl, map, sub, col, swPx, st.dashPattern);
				}
			}
		}

		if (font && reg.all_of<rigkit::ecs::CText, rigkit::ecs::CTransform>(e)) {
			const auto& run = reg.get<rigkit::ecs::CText>(e);
			if (run.text.empty()) {
				continue;
			}
			const float px = run.fontSize * map.scale;
			if (px < 1.5f) {
				continue;
			}
			const auto& xf = reg.get<rigkit::ecs::CTransform>(e);
			ImFontBaked* baked = font->GetFontBaked(px);
			const float ascent = baked ? baked->Ascent : (px * 0.8f);
			const ImVec2 base = map.toScreen({xf.position.x, xf.position.y});
			const ImU32 col = toImCol(run.rgba.r, run.rgba.g, run.rgba.b, run.rgba.a);
			const ImVec2 pos(base.x, base.y - ascent);
			dl->AddText(font, px, pos, col, run.text.c_str());

			bool bold = false;
			for (const auto& ax : run.axes) {
				if (ax.tag == 0x77676874 && ax.value >= 600.f) {
					bold = true;
					break;
				}
			}
			if (bold && px >= 7.f) {
				dl->AddText(font, px, ImVec2(pos.x + 0.55f, pos.y), col, run.text.c_str());
			}
		}
	}
}

class PagesPanel : public rigkit::ImGuiPanel {
  public:
	explicit PagesPanel(PackTreeApp& app) : ImGuiPanel("Pages"), m_app(app) {}

  protected:
	void renderContents() override {
		auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
		if (!ecs) {
			return;
		}

		ImGui::TextUnformatted("Layout Mode");
		const bool isBook = m_app.viewMode() == PackTreeApp::ViewMode::Book;
		if (ImGui::RadioButton("Book (A4 Pages)", isBook)) {
			m_app.setViewMode(PackTreeApp::ViewMode::Book);
		}
		ImGui::SameLine();
		if (ImGui::RadioButton("Scroll Sheet", !isBook)) {
			m_app.setViewMode(PackTreeApp::ViewMode::Scroll);
		}

		ImGui::Separator();
		bool opt = m_app.showOptional();
		if (ImGui::Checkbox("Show optional CMake edges", &opt)) {
			m_app.setShowOptional(opt);
		}
		bool all = m_app.allEdges();
		if (ImGui::Checkbox("Keep transitive shortcuts", &all)) {
			m_app.setAllEdges(all);
		}

		if (ImGui::Button("Export PDF + .rig", ImVec2(-1.f, 0.f))) {
			const bool ok = m_app.exportAll();
			if (auto* ui = m_engine->getUiManager()) {
				if (auto* mui = dynamic_cast<rigkit::Mui*>(ui)) {
					mui->showNotification(ok ? m_app.lastExportNote()
											 : "Export failed - check log");
				}
			}
		}

		ImGui::Separator();
		const auto pages = m_app.sortedPages();
		const int n = static_cast<int>(pages.size());
		const int cur = m_app.pageIndex();

		ImGui::BeginDisabled(cur <= 0);
		if (ImGui::Button("< Prev")) {
			m_app.showPage(cur - 1);
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::Text("Page %d / %d", n > 0 ? cur + 1 : 0, n);
		ImGui::SameLine();
		ImGui::BeginDisabled(cur + 1 >= n);
		if (ImGui::Button("Next >")) {
			m_app.showPage(cur + 1);
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Fit")) {
			m_app.requestFit();
		}

		ImGui::Spacing();
		const float footerH = ImGui::GetFrameHeightWithSpacing() * 3.8f;
		if (ImGui::BeginChild("##page_list", ImVec2(0.f, -footerH), ImGuiChildFlags_Borders)) {
			for (int i = 0; i < n; ++i) {
				const auto& p = ecs->getComponent<rigkit::ecs::CPage>(pages[i]);
				const std::string label = std::to_string(i + 1) + ". " + p.name + "  (" +
										  std::to_string(static_cast<int>(p.width)) + "x" +
										  std::to_string(static_cast<int>(p.height)) + " " +
										  p.unit + ")###pg_" + std::to_string(i);
				if (ImGui::Selectable(label.c_str(), i == cur)) {
					m_app.showPage(i);
				}
			}
		}
		ImGui::EndChild();

		ImGui::Separator();
		ImGui::TextDisabled("%zu packs | %zu hard + %zu optional edges", m_app.packCount(),
							m_app.hardEdgeCount(), m_app.optEdgeCount());
		if (!m_app.exportDir().empty()) {
			rigkit::selectableTextWrapped("##export_dir", m_app.exportDir(), true);
		}
	}

  private:
	PackTreeApp& m_app;
};

class PageCanvasPanel : public rigkit::ImGuiPanel {
  public:
	explicit PageCanvasPanel(PackTreeApp& app)
		: ImGuiPanel("Pack Tree",
					 ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse),
		  m_app(app) {}

  protected:
	void renderContents() override {
		auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
		if (!ecs) {
			return;
		}

		if (!ImGui::GetIO().WantTextInput && !ImGui::GetIO().WantCaptureKeyboard) {
			if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ||
				ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) {
				m_app.showPage(m_app.pageIndex() - 1);
			}
			if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) ||
				ImGui::IsKeyPressed(ImGuiKey_RightBracket)) {
				m_app.showPage(m_app.pageIndex() + 1);
			}
			if (ImGui::IsKeyPressed(ImGuiKey_Home)) {
				m_app.showPage(0);
			}
			if (ImGui::IsKeyPressed(ImGuiKey_End)) {
				m_app.showPage(m_app.pageCount() - 1);
			}
			if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_0)) {
				m_app.requestFit();
			}
		}

		const entt::entity page = m_app.activePage();
		if (page == entt::null || !ecs->hasComponent<rigkit::ecs::CPage>(page)) {
			ImGui::TextDisabled("No pages loaded.");
			return;
		}

		const auto& sheet = ecs->getComponent<rigkit::ecs::CPage>(page);
		const ImVec2 avail = ImGui::GetContentRegionAvail();
		if (avail.x < 32.f || avail.y < 32.f) {
			return;
		}

		const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("##pack_tree_canvas", avail,
							   ImGuiButtonFlags_MouseButtonLeft |
								   ImGuiButtonFlags_MouseButtonMiddle);
		const bool hovered = ImGui::IsItemHovered();
		const bool active = ImGui::IsItemActive();

		const auto frame = pageSpatialFrame();
		const rigkit::CanvasRect2D pageRect{0.f, 0.f, std::max(1.f, sheet.width),
											std::max(1.f, sheet.height)};

		rigkit::CanvasNavConfig navCfg;
		navCfg.minScale = 0.25f;
		navCfg.maxScale = 40.f;
		navCfg.allowUnmodifiedLeftPan = true;

		if (m_app.fitRequested() || !m_view.fitted) {
			if (m_app.viewMode() == PackTreeApp::ViewMode::Scroll &&
				sheet.height > sheet.width * 1.4f) {
				const float pad = 28.f;
				const float s = std::clamp((avail.x - pad * 2.f) / pageRect.width(),
										   navCfg.minScale, navCfg.maxScale);
				m_view.scale = s;
				m_view.originPx = {(avail.x - pageRect.width() * s) * 0.5f, pad};
				m_view.fitted = true;
			} else {
				rigkit::canvasFit(m_view, frame, avail, pageRect, 24.f, navCfg);
			}
			m_app.clearFitRequest();
		}

		const auto nav = rigkit::canvasHandleNavigation(m_view, frame, canvasPos, hovered, active,
														true, hovered || active, navCfg);
		if (nav.panning) {
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
		}
		m_app.setLastZoomScale(m_view.scale);

		const auto map = rigkit::CanvasMap2D::fromView(canvasPos, avail, m_view, frame);
		ImDrawList* dl = ImGui::GetWindowDrawList();
		dl->PushClipRect(canvasPos, ImVec2(canvasPos.x + avail.x, canvasPos.y + avail.y), true);

		dl->AddRectFilled(canvasPos, ImVec2(canvasPos.x + avail.x, canvasPos.y + avail.y),
						  IM_COL32(34, 37, 43, 255));
		const ImVec2 p0 = map.toScreen({0.f, 0.f});
		const ImVec2 p1 = map.toScreen({pageRect.maxX, pageRect.maxY});
		dl->AddRectFilled(ImVec2(p0.x + 5.f, p0.y + 6.f), ImVec2(p1.x + 5.f, p1.y + 6.f),
						  IM_COL32(0, 0, 0, 80));

		rigkit::drawCanvasSheet(dl, map, pageRect, IM_COL32(250, 249, 246, 255),
								IM_COL32(40, 44, 52, 200), 1.5f);
		drawPageEntities(dl, *ecs, page, map);

		const char* hint = "Drag pan  |  Wheel zoom  |  Left/Right or [ ] page  |  Ctrl+0 fit";
		const ImVec2 hs = ImGui::CalcTextSize(hint);
		dl->AddRectFilled(ImVec2(canvasPos.x + avail.x - hs.x - 18.f, canvasPos.y + avail.y - 26.f),
						  ImVec2(canvasPos.x + avail.x - 6.f, canvasPos.y + avail.y - 6.f),
						  IM_COL32(22, 24, 28, 190), 4.f);
		dl->AddText(ImVec2(canvasPos.x + avail.x - hs.x - 12.f, canvasPos.y + avail.y - 22.f),
					IM_COL32(210, 214, 222, 255), hint);

		dl->PopClipRect();
	}

  private:
	PackTreeApp& m_app;
	rigkit::CanvasView2D m_view;
};

} // namespace

struct PackTreeApp::ScanData {
	std::map<std::string, PackInfo> packs;
};

PackTreeApp::PackTreeApp() {
	settings().appName = "example-packTree";
}

PackTreeApp::~PackTreeApp() = default;

void PackTreeApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	rigkit::IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke-pack-tree")) {
		m_smoke = true;
	}
	if (args.hasFlag("smoke-ui")) {
		m_smokeUi = true;
	}
	if (args.hasFlag("cli") || args.hasFlag("export-only")) {
		m_cli = true;
	}
	if (args.hasFlag("scroll")) {
		m_viewMode = ViewMode::Scroll;
	}
	if (args.hasFlag("book")) {
		m_viewMode = ViewMode::Book;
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
		std::cout << "example-packTree - RigKit pack map viewer & .rig + PDF generator\n\n"
				  << "Default mode opens the multi-page rigImGui viewer (Book pages + Scroll sheet).\n\n"
				  << "  --cli / --export-only  Generate PDFs + .rig files without UI and exit\n"
				  << "  --smoke-pack-tree      Generate files, validate output, and exit\n"
				  << "  --smoke-ui             Render pages in rigImGui for 3 frames and exit\n"
				  << "  --book                 Start viewer on A4 book pages (default)\n"
				  << "  --scroll               Start viewer on the single vertical scroll sheet\n"
				  << "  --all-edges            Keep transitively redundant pack.json shortcut edges\n"
				  << "  --no-optional          Hide dashed optional CMake (if(TARGET ...)) edges\n"
				  << "  --optional             Show dashed optional CMake edges (default)\n"
				  << "  --packs-dir <dir>      Directory containing <pack>/pack.json folders\n"
				  << "  --out <dir>            Copy generated PDFs and .rig files here too\n"
				  << "  --help\n";
		std::exit(0);
	}
}

void PackTreeApp::setViewMode(ViewMode mode) {
	if (m_viewMode == mode) {
		return;
	}
	m_viewMode = mode;
	m_pageIndex = 0;
	m_fitRequested = true;
	rebuildActiveView();
}

void PackTreeApp::setShowOptional(bool show) {
	if (m_showOptional == show) {
		return;
	}
	m_showOptional = show;
	rebuildActiveView();
}

void PackTreeApp::setAllEdges(bool all) {
	if (m_allEdges == all) {
		return;
	}
	m_allEdges = all;
	rebuildActiveView();
}

std::vector<entt::entity> PackTreeApp::sortedPages() const {
	std::vector<entt::entity> out;
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs) {
		return out;
	}
	auto view = ecs->registry().view<rigkit::ecs::CPage>();
	for (auto e : view) {
		out.push_back(e);
	}
	std::sort(out.begin(), out.end(), [&](entt::entity a, entt::entity b) {
		const auto& pa = ecs->getComponent<rigkit::ecs::CPage>(a);
		const auto& pb = ecs->getComponent<rigkit::ecs::CPage>(b);
		if (pa.index != pb.index) {
			return pa.index < pb.index;
		}
		return static_cast<uint32_t>(a) < static_cast<uint32_t>(b);
	});
	return out;
}

int PackTreeApp::pageCount() const {
	return static_cast<int>(sortedPages().size());
}

entt::entity PackTreeApp::activePage() const {
	const auto pages = sortedPages();
	if (pages.empty()) {
		return entt::null;
	}
	const int idx = std::clamp(m_pageIndex, 0, static_cast<int>(pages.size()) - 1);
	return pages[static_cast<size_t>(idx)];
}

void PackTreeApp::showPage(int index) {
	const int n = pageCount();
	if (n <= 0) {
		m_pageIndex = 0;
		return;
	}
	const int clamped = std::clamp(index, 0, n - 1);
	if (clamped != m_pageIndex) {
		m_pageIndex = clamped;
		m_fitRequested = true;
	}
}

void PackTreeApp::rebuildActiveView() {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs || !m_scan) {
		return;
	}
	ecs->clear();
	if (m_viewMode == ViewMode::Book) {
		buildBookScene(*ecs, m_scan->packs, m_hardEdgeCount, m_allEdges, m_showOptional);
	} else {
		buildScrollScene(*ecs, m_scan->packs, m_allEdges, m_showOptional);
	}
	const int n = pageCount();
	m_pageIndex = n > 0 ? std::clamp(m_pageIndex, 0, n - 1) : 0;
}

bool PackTreeApp::exportAll() {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs || !m_scan || !m_projectPack || !m_pdfPack) {
		return false;
	}

	const fs::path exportDir = fs::path(AppPaths::getDataDir()) / "export";
	std::error_code ec;
	fs::create_directories(exportDir, ec);
	m_exportDir = exportDir.string();

	const fs::path rigOut = exportDir / "packs_tree.rig";
	const fs::path pdfOut = exportDir / "packs_tree.pdf";
	const fs::path scrollRigOut = exportDir / "packs_tree_scroll.rig";
	const fs::path scrollPdfOut = exportDir / "packs_tree_scroll.pdf";

	auto notifyError = [&](const std::string& msg) {
		spdlog::error("packTree: {}", msg);
		m_lastExportNote = msg;
		if (auto* mui = rigkit::rigImGui::mui(m_engine)) {
			mui->showNotification(msg, rigkit::NotificationType::Error);
		}
	};

	rigkit::pdf::PdfExportOptions opts;
	opts.compressStreams = !m_smoke; // keep streams scannable in --smoke-pack-tree

	// 1. Multi-page A4 book (.rig + .pdf)
	ecs->clear();
	const int totalPages =
		buildBookScene(*ecs, m_scan->packs, m_hardEdgeCount, m_allEdges, m_showOptional);
	if (!m_projectPack->serializer().save(*ecs, rigOut.string())) {
		notifyError("Failed to write " + rigOut.string());
		rebuildActiveView();
		return false;
	}
	spdlog::info("packTree: wrote {}", rigOut.string());

	const auto bookWritten = m_pdfPack->writeFile(pdfOut.string(), opts);
	if (!bookWritten.ok) {
		for (const auto& prob : bookWritten.problems) {
			spdlog::error("  [{}] {} ({})", prob.code, prob.message, prob.entity);
		}
		notifyError("Book PDF emit failed (" + std::to_string(bookWritten.problems.size()) +
					" problem(s))");
		rebuildActiveView();
		return false;
	}
	spdlog::info("packTree: wrote {} ({} pages, {} bytes)", pdfOut.string(), totalPages,
				 fs::file_size(pdfOut, ec));

	// 2. Single vertical scroll sheet (.rig + .pdf)
	ecs->clear();
	const float scrollH = buildScrollScene(*ecs, m_scan->packs, m_allEdges, m_showOptional);
	if (!m_projectPack->serializer().save(*ecs, scrollRigOut.string())) {
		notifyError("Failed to write " + scrollRigOut.string());
		rebuildActiveView();
		return false;
	}
	spdlog::info("packTree: wrote {}", scrollRigOut.string());

	const auto scrollWritten = m_pdfPack->writeFile(scrollPdfOut.string(), opts);
	if (!scrollWritten.ok) {
		for (const auto& prob : scrollWritten.problems) {
			spdlog::error("  [{}] {} ({})", prob.code, prob.message, prob.entity);
		}
		notifyError("Scroll PDF emit failed (" + std::to_string(scrollWritten.problems.size()) +
					" problem(s))");
		rebuildActiveView();
		return false;
	}
	spdlog::info("packTree: wrote {} (420 x {:.0f} mm, {} bytes)", scrollPdfOut.string(), scrollH,
				 fs::file_size(scrollPdfOut, ec));

	// Optional copy into --out <dir>
	if (!m_outDir.empty()) {
		const fs::path dst(m_outDir);
		fs::create_directories(dst, ec);
		for (const fs::path& src : {rigOut, pdfOut, scrollRigOut, scrollPdfOut}) {
			fs::copy_file(src, dst / src.filename(), fs::copy_options::overwrite_existing, ec);
			if (ec) {
				spdlog::warn("packTree: copy {} to {} failed: {}", src.string(), dst.string(),
							 ec.message());
			}
		}
		spdlog::info("packTree: copied outputs to {}", dst.string());
	}

	// Restore the interactive ECS view so the live UI stays on the user's mode & page.
	rebuildActiveView();

	m_lastExportNote = "Exported " + std::to_string(totalPages) + " book pages + scroll sheet";
	if (auto* mui = rigkit::rigImGui::mui(m_engine)) {
		mui->showNotification(m_lastExportNote + " to " + exportDir.string(),
							  rigkit::NotificationType::Success);
	}
	return true;
}

void PackTreeApp::wireHostUi() {
	auto* mui = rigkit::rigImGui::mui(m_engine);
	auto* wm = mui ? mui->getWindowManager() : nullptr;
	if (!mui || !wm) {
		return;
	}

	wm->createWindow<PagesPanel>(*this);
	wm->createWindow<PageCanvasPanel>(*this);
	wm->showWindow("Pages");
	wm->showWindow("Pack Tree");

	mui->setDockLayoutBuilder([mui](ImGuiID dockspaceId) {
		ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
		if (!node) {
			return;
		}
		if (node->IsSplitNode()) {
			mui->setDockLayoutBuilder(nullptr);
			return;
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::DockBuilderRemoveNode(dockspaceId);
		ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);
		ImGuiID left = 0;
		ImGuiID center = 0;
		ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.22f, &left, &center);
		ImGui::DockBuilderDockWindow("Pages", left);
		ImGui::DockBuilderDockWindow("Pack Tree", center);
		ImGui::DockBuilderFinish(dockspaceId);
		mui->setDockLayoutBuilder(nullptr);
	});

	mui->statusBar().setLeft(std::to_string(m_packCount) + " packs  |  " +
							 std::to_string(m_hardEdgeCount) + " hard + " +
							 std::to_string(m_optEdgeCount) + " optional edges");

	mui->statusBar().setSlot(rigkit::StatusSlot{
		"packtree.prev",
		[]() { return std::string("<"); },
		0.f,
		nullptr,
		[]() { return std::string("Previous page (Left / [)"); },
		[this]() { showPage(m_pageIndex - 1); },
		[this]() { return m_pageIndex > 0; },
	});
	mui->statusBar().setSlot(rigkit::StatusSlot{
		"packtree.page",
		[this]() {
			const int n = pageCount();
			if (n <= 0) {
				return std::string("No pages");
			}
			const int cur = std::clamp(m_pageIndex, 0, n - 1);
			return "Page " + std::to_string(cur + 1) + " / " + std::to_string(n);
		},
		0.f,
		nullptr,
		[]() { return std::string("Active sheet"); },
		nullptr,
		nullptr,
	});
	mui->statusBar().setSlot(rigkit::StatusSlot{
		"packtree.next",
		[]() { return std::string(">"); },
		0.f,
		nullptr,
		[]() { return std::string("Next page (Right / ])"); },
		[this]() { showPage(m_pageIndex + 1); },
		[this]() { return m_pageIndex + 1 < pageCount(); },
	});
	mui->statusBar().setSlot(rigkit::StatusSlot{
		"packtree.fit",
		[this]() {
			const int pct = static_cast<int>(std::round(m_lastZoomScale * 25.f));
			return "Fit (" + std::to_string(std::max(1, pct)) + "%)";
		},
		0.f,
		nullptr,
		[]() { return std::string("Fit active page in view (Ctrl+0)"); },
		[this]() { requestFit(); },
		nullptr,
	});
}

void PackTreeApp::setup() {
	m_engine->setClearColor(0.14f, 0.15f, 0.18f, 1.f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	m_projectPack = std::make_shared<rigkit::rigProject>();
	packs->registerPack(m_projectPack);
	packs->registerPack<rigkit::rigColorspace>();
	packs->registerPack<rigkit::rigGraphLayout>();
	m_pdfPack = std::make_shared<rigkit::rigPdfWrite>();
	packs->registerPack(m_pdfPack);

	const bool headless = m_cli || m_smoke;
	if (!headless) {
		packs->registerPack<rigkit::rigImGui>();
	}

	packs->initAll();
	packs->setupAll();

	const fs::path packsDir = findPacksDir(m_packsDir);
	if (packsDir.empty()) {
		spdlog::error("packTree: could not locate packs/ directory (pass --packs-dir <dir>)");
		if (headless) {
			std::exit(1);
		}
		return;
	}

	m_packsDirResolved = packsDir.string();
	m_exportDir = (fs::path(AppPaths::getDataDir()) / "export").string();

	m_scan = std::make_unique<ScanData>();
	m_scan->packs = scanPacks(packsDir);
	m_packCount = m_scan->packs.size();
	m_hardEdgeCount = 0;
	m_optEdgeCount = 0;
	for (const auto& [name, info] : m_scan->packs) {
		m_hardEdgeCount += info.deps.size();
		m_optEdgeCount += info.optDeps.size();
	}
	spdlog::info("packTree: scanned {} packs, {} hard + {} optional CMake edges from {}",
				 m_packCount, m_hardEdgeCount, m_optEdgeCount, m_packsDirResolved);

	if (m_smoke) {
		const bool exported = exportAll();
		if (!exported) {
			std::exit(1);
		}

		const fs::path exportDir(m_exportDir);
		const fs::path pdfOut = exportDir / "packs_tree.pdf";
		const fs::path rigOut = exportDir / "packs_tree.rig";
		const fs::path scrollPdfOut = exportDir / "packs_tree_scroll.pdf";
		const fs::path scrollRigOut = exportDir / "packs_tree_scroll.rig";

		auto readAll = [](const fs::path& p) {
			std::ifstream in(p, std::ios::binary);
			return std::string(std::istreambuf_iterator<char>(in), {});
		};
		const std::string bookPdf = readAll(pdfOut);
		const std::string scrollPdf = readAll(scrollPdfOut);
		const std::string bookRig = readAll(rigOut);
		const std::string scrollRig = readAll(scrollRigOut);

		auto hasPageObj = [](const std::string& pdf) {
			return pdf.find("/Type /Page") != std::string::npos ||
				   pdf.find("/Type/Page") != std::string::npos;
		};
		const bool ok = bookPdf.size() >= 1024 && bookPdf.find("%PDF") != std::string::npos &&
						hasPageObj(bookPdf) &&
						bookPdf.find("RigKit Pack Dependency Tree") != std::string::npos &&
						scrollPdf.size() >= 1024 && scrollPdf.find("%PDF") != std::string::npos &&
						hasPageObj(scrollPdf) && bookRig.size() >= 512 &&
						bookRig.find("rigComponent") != std::string::npos &&
						scrollRig.size() >= 512 &&
						scrollRig.find("rigComponent") != std::string::npos;
		if (!ok) {
			spdlog::error("packTree --smoke-pack-tree FAILED (bookPdf={} scrollPdf={} bookRig={} "
						  "scrollRig={})",
						  bookPdf.size(), scrollPdf.size(), bookRig.size(), scrollRig.size());
			std::exit(1);
		}

		spdlog::info("packTree --smoke-pack-tree: ok ({} packs, book={} bytes, scroll={} bytes, "
					 "rig={} bytes)",
					 m_packCount, bookPdf.size(), scrollPdf.size(), bookRig.size());
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}

	if (m_cli) {
		const bool exported = exportAll();
		if (!exported) {
			std::exit(1);
		}
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}

	rebuildActiveView();
	wireHostUi();
}

void PackTreeApp::update(float) {
	if (!m_smokeUi) {
		return;
	}
	++m_smokeFrames;
	// Cycle through page 0, page 1, and Scroll mode across 3 frames so every UI draw path runs.
	if (m_smokeFrames == 2 && pageCount() > 1) {
		showPage(1);
	} else if (m_smokeFrames == 3) {
		setViewMode(ViewMode::Scroll);
	} else if (m_smokeFrames >= 4) {
		const bool ok = activePage() != entt::null && m_packCount > 0;
		if (!ok) {
			spdlog::error("packTree --smoke-ui FAILED");
			std::exit(1);
		}
		spdlog::info("packTree --smoke-ui: ok ({} packs rendered across book + scroll UI)",
					 m_packCount);
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
	}
}


