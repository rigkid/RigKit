#include <doctest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>

#include "ecs/AddSerializer.h"
#include "CAnchor.h"
#include "CAnimBind.h"
#include "CAnimClip.h"
#include "CAnimSkeleton.h"
#include "CAnimSkin.h"
#include "CAnimTrack.h"
#include "CAssetRef.h"
#include "CCamera.h"
#include "CCode.h"
#include "CCurve.h"
#include "CDrawStyle.h"
#include "CInstance.h"
#include "CLayer.h"
#include "CLight.h"
#include "CMesh.h"
#include "CModBinding.h"
#include "CModLfo.h"
#include "CPage.h"
#include "CPath.h"
#include "CProject.h"
#include "CRectangle.h"
#include "CRelationship.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CSelection.h"
#include "CText.h"
#include "CTransform.h"
#include "CTween.h"
#include "CUiPanel.h"
#include "ContractImport.h"
#include "DocumentEnvelope.h"
#include "ProjectSerializer.h"
#include "fixture.h"
#include "rig/create.h"

using namespace rigkit;
using namespace rigkit::smoke;

namespace {

template <typename T>
void checkPropertiesPointIntoMember(MEcs& ecs, const ComponentTypeInfo& info) {
	auto entity = ecs.createEntity();
	auto& comp = ecs.addComponent<T>(entity);
	auto props = ecs.registeredProperties(info, entity);
	REQUIRE_FALSE(props.empty());
	for (const auto& p : props) {
		CHECK_FALSE(p.name.empty());
		CHECK(propPointsIntoComponent(p, &comp, sizeof(T)));
	}
}

std::filesystem::path tempRigPath(const char* name) {
	return std::filesystem::temp_directory_path() / name;
}

std::string readFileText(const std::string& path) {
	std::ifstream in(path, std::ios::binary);
	std::ostringstream text;
	text << in.rdbuf();
	return text.str();
}

void buildRoundTripScene(MEcs& ecs, const std::string& docPath) {
	auto docEntity = ecs.createEntity("show-doc");
	ecs::CProject doc;
	doc.title = "Install Cue";
	doc.path = docPath;
	doc.activePageIndex = 1;
	doc.defaultUnit = "px";
	doc.author = "contract_smoke";
	doc.dirty = true;
	ecs.addComponent<ecs::CProject>(docEntity, doc);
	project::bindDocument(ecs.registry(), docEntity);

	ecs::CPage pageA;
	pageA.name = "Open";
	pageA.index = 0;
	pageA.width = 1920.f;
	pageA.height = 1080.f;
	ecs.addComponent<ecs::CPage>(ecs.createEntity("page-Open"), pageA);

	ecs::CPage pageB;
	pageB.name = "Look";
	pageB.index = 1;
	pageB.width = 1280.f;
	pageB.height = 720.f;
	auto look = ecs.createEntity("page-Look");
	ecs.addComponent<ecs::CPage>(look, pageB);
	ecs::CAnchor lookAnchor;
	lookAnchor.point = ecs::CAnchor::kPointCenter;
	ecs.addComponent<ecs::CAnchor>(look, lookAnchor);

	auto parent =
		rig::makeRect(ecs, 100.f, 200.f, 220.f, 280.f, rig::fill(0.30f, 0.55f, 0.90f), "card-Open");
	auto child =
		rig::makeRect(ecs, 40.f, 30.f, 70.f, 50.f, rig::fill(0.95f, 0.55f, 0.25f), "card-child");
	ecs::CRelationship rel;
	rel.parent = parent;
	ecs.addComponent<ecs::CRelationship>(child, rel);

	// Session-only - must not survive the round-trip.
	ecs::CSelection sel;
	sel.isSelected = true;
	ecs.addComponent<ecs::CSelection>(parent, sel);
}

void expectRoundTripScene(MEcs& ecs, const std::string& docPath) {
	const auto* doc = project::documentProject(ecs.registry());
	REQUIRE(doc != nullptr);
	CHECK(doc->title == "Install Cue");
	CHECK(doc->activePageIndex == 1);
	CHECK(doc->defaultUnit == "px");
	CHECK(doc->author == "contract_smoke");
	CHECK(doc->path == docPath);
	CHECK_FALSE(doc->dirty);

	auto openPage = ecs.findEntity("page-Open");
	auto lookPage = ecs.findEntity("page-Look");
	REQUIRE(openPage != entt::null);
	REQUIRE(lookPage != entt::null);
	REQUIRE(ecs.hasComponent<ecs::CPage>(openPage));
	REQUIRE(ecs.hasComponent<ecs::CPage>(lookPage));
	CHECK(ecs.entityName(openPage) == "page-Open");
	CHECK(ecs.getComponent<ecs::CPage>(lookPage).width == doctest::Approx(1280.f));
	REQUIRE(ecs.hasComponent<ecs::CAnchor>(lookPage));
	CHECK(ecs.getComponent<ecs::CAnchor>(lookPage).point == ecs::CAnchor::kPointCenter);

	auto parent = ecs.findEntity("card-Open");
	auto child = ecs.findEntity("card-child");
	REQUIRE(parent != entt::null);
	REQUIRE(child != entt::null);
	REQUIRE(ecs.hasComponent<ecs::CTransform>(parent));
	REQUIRE(ecs.hasComponent<ecs::CRectangle>(parent));
	CHECK(ecs.getComponent<ecs::CTransform>(parent).position.x == doctest::Approx(100.f));
	CHECK(ecs.getComponent<ecs::CRectangle>(parent).width == doctest::Approx(220.f));

	REQUIRE(ecs.hasComponent<ecs::CRelationship>(child));
	CHECK(ecs.getComponent<ecs::CRelationship>(child).parent == parent);

	// Selection is session state and must not be serialized.
	CHECK_FALSE(ecs.hasComponent<ecs::CSelection>(parent));
}

project::ContractImportResult importWithPackCodecs(SpineFixture& f, const char* jsonText,
												   const char* label) {
	auto* packs = f.engine->getPackManager();
	REQUIRE(packs != nullptr);
	auto docPack = packs->getPack<rigProject>();
	REQUIRE(docPack != nullptr);
	(void)docPack;
	return project::importContractJson(f.ecs(), jsonText, label);
}

} // namespace

TEST_CASE("rigProject registers Project/Page and ProjectLoadSave system") {
	SpineFixture f;
	auto& ecs = f.ecs();

	const auto* doc = f.findType("Project");
	const auto* page = f.findType("Page");
	REQUIRE(doc != nullptr);
	REQUIRE(page != nullptr);
	CHECK(doc->portable);
	CHECK(page->portable);

	REQUIRE(ecs.hasSystem("ProjectLoadSave"));
	REQUIRE(f.findType("Transform") != nullptr);

	checkPropertiesPointIntoMember<ecs::CProject>(ecs, *doc);
	checkPropertiesPointIntoMember<ecs::CPage>(ecs, *page);
}

TEST_CASE("rigProject .rig serializer round-trips core components") {
	SpineFixture f;
	auto& ecs = f.ecs();
	auto* packs = f.engine->getPackManager();
	REQUIRE(packs != nullptr);
	auto docPack = packs->getPack<rigProject>();
	REQUIRE(docPack != nullptr);

	const auto path = tempRigPath("rigkit_contract_smoke_roundtrip.rig").string();
	std::filesystem::remove(path);

	buildRoundTripScene(ecs, path);

	REQUIRE(docPack->serializer().save(ecs, path));
	REQUIRE(std::filesystem::exists(path));

	REQUIRE(docPack->serializer().load(ecs, path));
	expectRoundTripScene(ecs, path);

	std::filesystem::remove(path);
}

TEST_CASE("rigProject pack requestSave/requestLoad round-trips via Update") {
	SpineFixture f;
	auto& ecs = f.ecs();
	auto* packs = f.engine->getPackManager();
	REQUIRE(packs != nullptr);
	auto docPack = packs->getPack<rigProject>();
	REQUIRE(docPack != nullptr);

	const auto path = tempRigPath("rigkit_contract_smoke_pack_roundtrip.rig").string();
	std::filesystem::remove(path);

	buildRoundTripScene(ecs, path);
	docPack->requestSave(path);
	ecs.updateSystems(0.f);
	REQUIRE(std::filesystem::exists(path));

	docPack->requestLoad(path);
	ecs.updateSystems(0.f);
	expectRoundTripScene(ecs, path);

	std::filesystem::remove(path);
}

TEST_CASE("rigProject Contract import maps rig.spatial.anchor onto the page") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "0.13.0",
		"document": { "title": "anchor-smoke" },
		"entities": [
			{
				"id": "sheet",
				"components": {
					"rig.layout.page": { "width": 210, "height": 297 },
					"rig.spatial.anchor": { "point": "bottom-left" }
				}
			}
		]
	})";
	auto result = importWithPackCodecs(f, jsonText, "smoke");
	REQUIRE(result.ok);
	CHECK(result.skipped.empty());
	auto view = ecs.view<ecs::CPage>();
	REQUIRE(view.begin() != view.end());
	REQUIRE(ecs.hasComponent<ecs::CAnchor>(*view.begin()));
	CHECK(ecs.getComponent<ecs::CAnchor>(*view.begin()).point == ecs::CAnchor::kPointBottomLeft);
}

TEST_CASE("rigProject Contract import maps rig.media.code to CCode") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "0.9.0",
		"document": { "title": "code-smoke" },
		"entities": [
			{
				"id": "gradient",
				"components": {
					"rig.meta.named": { "name": "gradient" },
					"rig.media.code": {
						"language": "glsl",
						"text": "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0); }"
					}
				}
			}
		]
	})";
	auto result = importWithPackCodecs(f, jsonText, "smoke");
	REQUIRE(result.ok);
	CHECK(result.skipped.empty());
	auto view = ecs.view<ecs::CCode>();
	REQUIRE(view.begin() != view.end());
	const auto& code = view.get<ecs::CCode>(*view.begin());
	CHECK(code.language == "glsl");
	CHECK(code.name == "gradient");
	CHECK(code.text.find("mainImage") != std::string::npos);
}

TEST_CASE("rigProject Contract import maps rig.* geometry light material") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "0.9.0",
		"document": { "title": "smoke-contract" },
		"entities": [
			{
				"id": "cam",
				"components": {
					"rig.spatial.transform": { "position": [0, 0, 5] },
					"rig.spatial.camera": { "active": true, "projection": "perspective" }
				}
			},
			{
				"id": "sun",
				"components": {
					"rig.spatial.transform": { "position": [2, 4, 1] },
					"rig.render.light": {
						"enabled": true,
						"type": "directional",
						"rgb": [1, 1, 1],
						"intensity": 1,
						"ambient": 0.3
					}
				}
			},
			{
				"id": "box",
				"components": {
					"rig.spatial.transform": { "position": [0, 0, 0] },
					"rig.geometry.mesh": {
						"mode": "triangles",
						"positions": [0,0,0, 1,0,0, 0,1,0],
						"indices": [0, 1, 2]
					},
					"rig.render.material": { "albedoRgb": [0.2, 0.4, 0.8] }
				}
			}
		]
	})";

	auto result = importWithPackCodecs(f, jsonText, "smoke");
	REQUIRE(result.ok);
	CHECK(result.title == "smoke-contract");
	CHECK(result.skipped.empty());
	CHECK(result.geometryCount == 1);
	CHECK(result.entityCount == 3);

	auto lightView = ecs.view<ecs::CLight>();
	REQUIRE(lightView.begin() != lightView.end());

	auto meshView = ecs.view<ecs::CMesh, ecs::CDrawStyle>();
	REQUIRE(meshView.begin() != meshView.end());
	const auto meshEntity = *meshView.begin();
	const auto& style = meshView.get<ecs::CDrawStyle>(meshEntity);
	CHECK(style.hasFill);
	CHECK(style.fillR == doctest::Approx(0.2f));
	CHECK(style.fillB == doctest::Approx(0.8f));
	REQUIRE(ecs.hasComponent<ecs::CRenderMaterial>(meshEntity));
	const auto& material = ecs.getComponent<ecs::CRenderMaterial>(meshEntity);
	CHECK(material.albedoR == doctest::Approx(0.2f));
	CHECK(material.albedoB == doctest::Approx(0.8f));
	CHECK(material.metallic == doctest::Approx(0.f));
	CHECK(material.roughness == doctest::Approx(1.f));

	auto camView = ecs.view<ecs::CCamera>();
	REQUIRE(camView.begin() != camView.end());
}

TEST_CASE("Contract import keeps authored directional rotation and flat mesh positions") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "1.4.0",
		"document": { "title": "blender-like" },
		"entities": [
			{
				"id": "sun",
				"components": {
					"rig.spatial.transform": { "rotation": [-0.4226, 0, 0, 0.9063] },
					"rig.render.light": { "type": "directional", "intensity": 3 }
				}
			},
			{
				"id": "cube",
				"components": {
					"rig.spatial.transform": { "position": [0, 1, 0] },
					"rig.geometry.mesh": {
						"mode": "triangles",
						"positions": [
							-1, -1, -1, 1, -1, -1, 1, 1, -1, -1, 1, -1,
							-1, -1, 1, 1, -1, 1, 1, 1, 1, -1, 1, 1
						],
						"indices": [0, 1, 2, 0, 2, 3],
						"loops": [0, 1, 2, 3],
						"loopSizes": [4]
					},
					"rig.render.material": { "albedoRgb": [0.8, 0.2, 0.1], "roughness": 0.45 }
				}
			}
		]
	})";
	auto result = importWithPackCodecs(f, jsonText, "blender-like");
	REQUIRE(result.ok);

	auto lightView = ecs.view<ecs::CLight, ecs::CTransform>();
	REQUIRE(lightView.begin() != lightView.end());
	const auto sun = *lightView.begin();
	const auto& xf = lightView.get<ecs::CTransform>(sun);
	CHECK(xf.rotation.x == doctest::Approx(-0.4226f).epsilon(0.01));
	CHECK(xf.rotation.w == doctest::Approx(0.9063f).epsilon(0.01));

	auto meshView = ecs.view<ecs::CMesh>();
	REQUIRE(meshView.begin() != meshView.end());
	const auto& mesh = meshView.get<ecs::CMesh>(*meshView.begin());
	CHECK(mesh.positions.size() == 8);
	CHECK(mesh.positions[0].x == doctest::Approx(-1.f));
	REQUIRE(ecs.hasComponent<ecs::CRenderMaterial>(*meshView.begin()));
}

TEST_CASE("rigProject writes and reloads rig.render.material") {
	SpineFixture f;
	auto& ecs = f.ecs();
	auto* packs = f.engine->getPackManager();
	REQUIRE(packs != nullptr);
	auto docPack = packs->getPack<rigProject>();
	REQUIRE(docPack != nullptr);

	const auto path = tempRigPath("rigkit_contract_smoke_material.rig").string();
	std::filesystem::remove(path);

	auto tex = ecs.createEntity("albedo");
	ecs::CAssetRef ref;
	ref.kind = ecs::CAssetRef::Kind::Image;
	ref.path = "checker.png";
	ecs.addComponent(tex, ref);

	auto mesh = ecs.createEntity("cube");
	ecs.addComponent(mesh, ecs::CTransform{});
	ecs::CMesh m;
	m.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
	m.indices = {0, 1, 2};
	ecs.addComponent(mesh, m);
	ecs::CRenderMaterial mat;
	mat.albedoR = 0.8f;
	mat.albedoG = 0.2f;
	mat.albedoB = 0.1f;
	mat.roughness = 0.45f;
	mat.metallic = 0.1f;
	mat.emissiveR = 0.05f;
	mat.albedoMap = tex;
	ecs.addComponent(mesh, mat);
	ecs::CProject doc;
	doc.path = path;
	auto docEntity = ecs.createEntity("project");
	ecs.addComponent(docEntity, doc);
	project::bindDocument(ecs.registry(), docEntity);

	REQUIRE(docPack->serializer().save(ecs, path));
	REQUIRE(docPack->serializer().load(ecs, path));

	auto view = ecs.view<ecs::CRenderMaterial>();
	REQUIRE(view.begin() != view.end());
	const auto& loaded = view.get<ecs::CRenderMaterial>(*view.begin());
	CHECK(loaded.albedoR == doctest::Approx(0.8f));
	CHECK(loaded.roughness == doctest::Approx(0.45f));
	CHECK(loaded.metallic == doctest::Approx(0.1f));
	CHECK(loaded.emissiveR == doctest::Approx(0.05f));
	REQUIRE(ecs.registry().valid(loaded.albedoMap));
	CHECK(ecs.hasComponent<ecs::CAssetRef>(loaded.albedoMap));
	std::filesystem::remove(path);
}

TEST_CASE("Contract import remaps anim skin / clip / track by document id") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "1.4.0",
		"document": { "title": "anim-smoke" },
		"entities": [
			{
				"id": "root",
				"components": {
					"rig.spatial.transform": {},
					"rig.anim.skeleton": { "root": "root", "bones": ["root", "tip"] }
				}
			},
			{
				"id": "tip",
				"components": {
					"rig.spatial.transform": { "position": [0, 1, 0] },
					"rig.anim.bind": { "position": [0, 1, 0] }
				}
			},
			{
				"id": "flag",
				"components": {
					"rig.spatial.transform": {},
					"rig.geometry.mesh": {
						"mode": "triangles",
						"positions": [0,0,0, 1,0,0, 0,1,0],
						"indices": [0, 1, 2]
					},
					"rig.anim.skin": {
						"skeleton": "root",
						"joints": ["root", "tip"],
						"inverseBind": [
							1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
							1,0,0,0, 0,1,0,0, 0,0,1,0, 0,-1,0,1
						],
						"jointIndices": [0,0,0,0, 0,0,0,0, 1,0,0,0],
						"jointWeights": [1,0,0,0, 1,0,0,0, 1,0,0,0]
					}
				}
			},
			{
				"id": "wave",
				"components": {
					"rig.anim.clip": { "duration": 1, "wrap": "loop" }
				}
			},
			{
				"id": "wave-rot",
				"components": {
					"rig.anim.track": {
						"clip": "wave",
						"target": "tip",
						"propertyKey": "rotation",
						"times": [0, 1],
						"values": [0,0,0,1, 0,0,0,1],
						"stride": 4
					}
				}
			}
		]
	})";
	auto result = importWithPackCodecs(f, jsonText, "anim-smoke");
	REQUIRE(result.ok);

	auto skelView = ecs.view<ecs::CAnimSkeleton>();
	REQUIRE(skelView.begin() != skelView.end());
	const auto& skel = skelView.get<ecs::CAnimSkeleton>(*skelView.begin());
	REQUIRE(ecs.registry().valid(skel.root));
	REQUIRE(skel.bones.size() == 2);

	auto skinView = ecs.view<ecs::CAnimSkin>();
	REQUIRE(skinView.begin() != skinView.end());
	const auto& skin = skinView.get<ecs::CAnimSkin>(*skinView.begin());
	REQUIRE(ecs.registry().valid(skin.skeleton));
	REQUIRE(skin.joints.size() == 2);
	CHECK(ecs.hasComponent<ecs::CAnimSkeleton>(skin.skeleton));

	REQUIRE(ecs.view<ecs::CAnimBind>().begin() != ecs.view<ecs::CAnimBind>().end());
	REQUIRE(ecs.view<ecs::CAnimClip>().begin() != ecs.view<ecs::CAnimClip>().end());

	auto trackView = ecs.view<ecs::CAnimTrack>();
	REQUIRE(trackView.begin() != trackView.end());
	const auto& track = trackView.get<ecs::CAnimTrack>(*trackView.begin());
	REQUIRE(ecs.registry().valid(track.clip));
	REQUIRE(ecs.registry().valid(track.target));
	CHECK(ecs.hasComponent<ecs::CAnimClip>(track.clip));
	CHECK(ecs.hasComponent<ecs::CTransform>(track.target));
}

TEST_CASE("Contract import remaps instance source by document id") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "1.4.0",
		"document": { "title": "instance-smoke" },
		"entities": [
			{
				"id": "cube",
				"components": {
					"rig.spatial.transform": {},
					"rig.geometry.mesh": {
						"mode": "triangles",
						"positions": [0,0,0, 1,0,0, 0,1,0],
						"indices": [0, 1, 2]
					},
					"rig.render.material": { "albedoRgb": [1, 0, 0] }
				}
			},
			{
				"id": "copy",
				"components": {
					"rig.spatial.transform": { "position": [2, 0, 0] },
					"rig.spatial.instance": { "source": "cube" }
				}
			}
		]
	})";
	auto result = importWithPackCodecs(f, jsonText, "instance-smoke");
	REQUIRE(result.ok);
	auto instView = ecs.view<ecs::CInstance>();
	REQUIRE(instView.begin() != instView.end());
	const auto source = instView.get<ecs::CInstance>(*instView.begin()).source;
	REQUIRE(ecs.registry().valid(source));
	CHECK(ecs.hasComponent<ecs::CMesh>(source));
}

/**
 * The writer and the Contract reader must agree on one format. Every other test
 * here checks a side against itself - the serializer against its own loader, the
 * importer against a hand-written literal - so both stay green while producing
 * files the other cannot read. This is the only case that joins them.
 */
TEST_CASE("rigProject .rig save is readable by Contract import") {
	const auto path = tempRigPath("rigkit_contract_smoke_writer_to_reader.rig").string();
	std::filesystem::remove(path);

	{
		SpineFixture writer;
		auto* packs = writer.engine->getPackManager();
		REQUIRE(packs != nullptr);
		auto docPack = packs->getPack<rigProject>();
		REQUIRE(docPack != nullptr);
		buildRoundTripScene(writer.ecs(), path);
		REQUIRE(docPack->serializer().save(writer.ecs(), path));
	}

	const std::string text = readFileText(path);
	REQUIRE_FALSE(text.empty());

	SpineFixture reader;
	auto& ecs = reader.ecs();
	auto result = importWithPackCodecs(reader, text.c_str(), path.c_str());

	// Without this the failure reads as a bare REQUIRE(false) and hides which
	// side broke - a parse error, a missing envelope, or an unreadable key.
	INFO("import error: " << result.error);
	// A fatal assert skips the cleanup below, so the file stays for inspection.
	INFO("written file: " << path);
	REQUIRE(result.ok);
	// Extensions are reported as skipped by design, so only a rig.* id the
	// reader does not know is a fault - that means the writer invented one.
	for (const auto& key : result.skipped) {
		INFO("unknown component key: " << key);
		CHECK(key.rfind("rig.", 0) != 0);
	}
	// Guards against an envelope that parses but carries nothing.
	CHECK(result.geometryCount >= 1);

	// Parenting only rebuilds if entity ids survived as Contract string ids.
	bool reparented = false;
	for (auto e : ecs.view<ecs::CRelationship>()) {
		if (ecs.getComponent<ecs::CRelationship>(e).parent != entt::null) {
			reparented = true;
		}
	}
	CHECK(reparented);

	std::filesystem::remove(path);
}

TEST_CASE("Contract import remaps CText.font after recycled entity versions") {
	const auto path = tempRigPath("rigkit_contract_smoke_font_remap.rig").string();
	std::filesystem::remove(path);

	{
		SpineFixture writer;
		auto& ecs = writer.ecs();
		auto docPack = writer.engine->getPackManager()->getPack<rigProject>();
		REQUIRE(docPack != nullptr);

		// Burn one index so the next entity carries a non-zero version bit.
		// Create and destroy in turn: the free list stays one slot deep, and
		// the following createEntity is the one that inherits that version.
		for (int i = 0; i < 40; ++i) {
			auto burn = ecs.createEntity("burn");
			ecs.destroyEntity(burn);
		}

		auto font = ecs.createEntity("face");
		ecs::CAssetRef asset;
		asset.kind = ecs::CAssetRef::Kind::Font;
		asset.path = "fonts/Body.ttf";
		ecs.addComponent<ecs::CAssetRef>(font, asset);

		auto label = ecs.createEntity("label");
		ecs::CText text;
		text.text = "Hello";
		text.font = font;
		text.fontSize = 12.f;
		ecs.addComponent<ecs::CText>(label, text);

		auto docEntity = ecs.createEntity("project");
		ecs::CProject doc;
		doc.title = "Font Remap";
		doc.path = path;
		ecs.addComponent<ecs::CProject>(docEntity, doc);
		project::bindDocument(ecs.registry(), docEntity);

		REQUIRE(static_cast<std::uint32_t>(font) > 0xFFFFu);
		REQUIRE(docPack->serializer().save(ecs, path));
	}

	SpineFixture reader;
	auto& ecs = reader.ecs();
	auto result = importWithPackCodecs(reader, readFileText(path).c_str(), path.c_str());
	INFO("import error: " << result.error);
	REQUIRE(result.ok);

	auto textE = ecs.findEntity("label");
	REQUIRE(textE != entt::null);
	REQUIRE(ecs.hasComponent<ecs::CText>(textE));
	const auto face = ecs.getComponent<ecs::CText>(textE).font;
	REQUIRE(face != entt::null);
	REQUIRE(ecs.registry().valid(face));
	REQUIRE(ecs.hasComponent<ecs::CAssetRef>(face));
	CHECK(ecs.getComponent<ecs::CAssetRef>(face).kind == ecs::CAssetRef::Kind::Font);
	CHECK(ecs.getComponent<ecs::CAssetRef>(face).path == "fonts/Body.ttf");

	std::filesystem::remove(path);
}

TEST_CASE("rigProject round-trips path layer asset text curve via pack codecs") {
	SpineFixture f;
	auto& ecs = f.ecs();
	auto* packs = f.engine->getPackManager();
	REQUIRE(packs != nullptr);
	auto docPack = packs->getPack<rigProject>();
	REQUIRE(docPack != nullptr);

	const auto path = tempRigPath("rigkit_contract_smoke_close_codecs.rig").string();
	std::filesystem::remove(path);

	auto docEntity = ecs.createEntity("doc");
	ecs::CProject doc;
	doc.title = "Close Codecs";
	doc.path = path;
	ecs.addComponent<ecs::CProject>(docEntity, doc);
	project::bindDocument(ecs.registry(), docEntity);

	auto font = ecs.createEntity("face");
	ecs::CAssetRef asset;
	asset.kind = ecs::CAssetRef::Kind::Font;
	asset.path = "fonts/Inter.ttf";
	ecs.addComponent<ecs::CAssetRef>(font, asset);

	auto label = ecs.createEntity("label");
	ecs::CText text;
	text.text = "Hello";
	text.font = font;
	text.fontSize = 18.f;
	text.useKerning = false;
	ecs.addComponent<ecs::CText>(label, text);

	auto layer = ecs.createEntity("plate");
	ecs::CLayer lay;
	lay.order = 3;
	lay.locked = true;
	lay.visible = false;
	lay.colorR = 0.2f;
	lay.colorG = 0.4f;
	lay.colorB = 0.6f;
	lay.colorA = 1.f;
	ecs.addComponent<ecs::CLayer>(layer, lay);

	auto stroke = ecs.createEntity("stroke");
	ecs::CPath pathPod;
	ecs::CPath::Command move;
	move.type = ecs::CPath::Cmd::MoveTo;
	move.p = {0.f, 0.f};
	ecs::CPath::Command line;
	line.type = ecs::CPath::Cmd::LineTo;
	line.p = {10.f, 20.f};
	pathPod.commands = {move, line};
	ecs.addComponent<ecs::CPath>(stroke, pathPod);

	ecs::CCurve straight;
	curve::applyPreset(straight, ecs::CCurve::Preset::Linear);
	CHECK(straight.interp == ecs::CCurve::Interp::Linear);
	CHECK(curve::eval(straight, 0.25f) == doctest::Approx(0.25f));

	auto ramp = ecs.createEntity("ramp");
	ecs::CCurve curve;
	curve.preset = ecs::CCurve::Preset::EaseInOut;
	curve::applyPreset(curve, curve.preset);
	CHECK(curve.interp == ecs::CCurve::Interp::Bezier);
	ecs.addComponent<ecs::CCurve>(ramp, curve);

	REQUIRE(docPack->serializer().save(ecs, path));
	REQUIRE(docPack->serializer().load(ecs, path));

	auto face = ecs.findEntity("face");
	auto textE = ecs.findEntity("label");
	auto plate = ecs.findEntity("plate");
	auto strokeE = ecs.findEntity("stroke");
	auto rampE = ecs.findEntity("ramp");
	REQUIRE(face != entt::null);
	REQUIRE(textE != entt::null);
	REQUIRE(plate != entt::null);
	REQUIRE(strokeE != entt::null);
	REQUIRE(rampE != entt::null);

	REQUIRE(ecs.hasComponent<ecs::CAssetRef>(face));
	CHECK(ecs.getComponent<ecs::CAssetRef>(face).kind == ecs::CAssetRef::Kind::Font);
	CHECK(ecs.getComponent<ecs::CAssetRef>(face).path == "fonts/Inter.ttf");

	REQUIRE(ecs.hasComponent<ecs::CText>(textE));
	CHECK(ecs.getComponent<ecs::CText>(textE).text == "Hello");
	CHECK(ecs.getComponent<ecs::CText>(textE).font == face);
	CHECK(ecs.getComponent<ecs::CText>(textE).fontSize == doctest::Approx(18.f));
	CHECK_FALSE(ecs.getComponent<ecs::CText>(textE).useKerning);

	REQUIRE(ecs.hasComponent<ecs::CLayer>(plate));
	CHECK(ecs.getComponent<ecs::CLayer>(plate).order == 3);
	CHECK(ecs.getComponent<ecs::CLayer>(plate).locked);
	CHECK_FALSE(ecs.getComponent<ecs::CLayer>(plate).visible);
	CHECK(ecs.getComponent<ecs::CLayer>(plate).colorG == doctest::Approx(0.4f));

	REQUIRE(ecs.hasComponent<ecs::CPath>(strokeE));
	REQUIRE(ecs.getComponent<ecs::CPath>(strokeE).commands.size() == 2);
	CHECK(ecs.getComponent<ecs::CPath>(strokeE).commands[1].p.y == doctest::Approx(20.f));

	REQUIRE(ecs.hasComponent<ecs::CCurve>(rampE));
	CHECK(ecs.getComponent<ecs::CCurve>(rampE).preset == ecs::CCurve::Preset::EaseInOut);
	CHECK(ecs.getComponent<ecs::CCurve>(rampE).interp == ecs::CCurve::Interp::Bezier);

	std::filesystem::remove(path);
}

TEST_CASE("Contract import writes CUi* with resolved entity refs") {
	SpineFixture f;
	const std::string path =
		std::string(RIGKIT_SOURCE_ROOT) + "/docs/contract/RigWorks/examples/ui-panel.json";
	std::ifstream in(path, std::ios::binary);
	REQUIRE(in);
	std::ostringstream text;
	text << in.rdbuf();
	const auto result = importWithPackCodecs(f, text.str().c_str(), "ui-panel.json");
	REQUIRE(result.ok);
	REQUIRE(result.panels.size() == 1);
	CHECK(result.panels[0].role == "led.install");

	auto& ecs = f.ecs();
	const auto panel = ecs.findEntity("Install");
	const auto colour = ecs.findEntity("Colour");
	const auto rate = ecs.findEntity("Pulse rate");
	const auto reset = ecs.findEntity("Reset phase");
	const auto fill = ecs.findEntity("fill");
	const auto pulse = ecs.findEntity("pulse");
	REQUIRE(panel != entt::null);
	REQUIRE(colour != entt::null);
	REQUIRE(rate != entt::null);
	REQUIRE(reset != entt::null);
	REQUIRE(fill != entt::null);
	REQUIRE(pulse != entt::null);

	REQUIRE(ecs.hasComponent<ecs::CUiPanel>(panel));
	CHECK(ecs.getComponent<ecs::CUiPanel>(panel).role == "led.install");
	CHECK(ecs.getComponent<ecs::CUiPanel>(panel).surface == ecs::CUiPanel::Surface::Tool);

	REQUIRE(ecs.hasComponent<ecs::CUiControl>(colour));
	CHECK(ecs.getComponent<ecs::CUiControl>(colour).panel == entt::to_integral(panel));
	CHECK(ecs.getComponent<ecs::CUiControl>(colour).target == entt::to_integral(fill));
	CHECK(ecs.getComponent<ecs::CUiControl>(colour).widget == ecs::CUiControl::Widget::Color);

	REQUIRE(ecs.hasComponent<ecs::CUiControl>(rate));
	CHECK(ecs.getComponent<ecs::CUiControl>(rate).target == entt::to_integral(pulse));
	CHECK(ecs.getComponent<ecs::CUiControl>(rate).propertyKey == "frequency");
	CHECK(ecs.getComponent<ecs::CUiControl>(rate).widget == ecs::CUiControl::Widget::Slider);

	REQUIRE(ecs.hasComponent<ecs::CUiAction>(reset));
	CHECK(ecs.getComponent<ecs::CUiAction>(reset).panel == entt::to_integral(panel));
	CHECK(ecs.getComponent<ecs::CUiAction>(reset).actionId == "lfo.resetPhase");
}

TEST_CASE(
	"Contract import resolves CUiGroup panel/parent and control/action group refs via rigGui") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "2.0.0",
		"document": { "title": "ui-groups" },
		"entities": [
			{
				"id": "ctrl-1",
				"components": {
					"rig.meta.named": { "name": "Knob" },
					"rig.ui.control": {
						"panel": "p-main",
						"group": "g-sub",
						"target": "t-lfo",
						"propertyKey": "frequency",
						"widget": "knob"
					}
				}
			},
			{
				"id": "act-1",
				"components": {
					"rig.meta.named": { "name": "Go" },
					"rig.ui.action": {
						"panel": "p-main",
						"group": "g-sub",
						"actionId": "transport.play"
					}
				}
			},
			{
				"id": "g-sub",
				"components": {
					"rig.meta.named": { "name": "Sub" },
					"rig.ui.group": {
						"panel": "p-main",
						"parent": "g-root",
						"orientation": "horizontal",
						"collapsed": true
					}
				}
			},
			{
				"id": "g-root",
				"components": {
					"rig.meta.named": { "name": "Root" },
					"rig.ui.group": { "panel": "p-main", "order": 1 }
				}
			},
			{
				"id": "p-main",
				"components": {
					"rig.meta.named": { "name": "Main" },
					"rig.ui.panel": { "role": "test.panel", "surface": "hud" }
				}
			},
			{
				"id": "t-lfo",
				"components": {
					"rig.meta.named": { "name": "Lfo" },
					"rig.mod.lfo": { "waveform": "sine", "frequency": 2.0 }
				}
			}
		]
	})";
	const auto result = importWithPackCodecs(f, jsonText, "ui-groups");
	REQUIRE(result.ok);
	CHECK(result.skipped.empty());

	const auto panel = ecs.findEntity("Main");
	const auto gRoot = ecs.findEntity("Root");
	const auto gSub = ecs.findEntity("Sub");
	const auto ctrl = ecs.findEntity("Knob");
	const auto act = ecs.findEntity("Go");
	const auto lfo = ecs.findEntity("Lfo");
	REQUIRE(panel != entt::null);
	REQUIRE(gRoot != entt::null);
	REQUIRE(gSub != entt::null);
	REQUIRE(ctrl != entt::null);
	REQUIRE(act != entt::null);
	REQUIRE(lfo != entt::null);

	REQUIRE(ecs.hasComponent<ecs::CUiGroup>(gSub));
	CHECK(ecs.getComponent<ecs::CUiGroup>(gSub).panel == entt::to_integral(panel));
	CHECK(ecs.getComponent<ecs::CUiGroup>(gSub).parent == entt::to_integral(gRoot));
	CHECK(ecs.getComponent<ecs::CUiGroup>(gSub).orientation ==
		  ecs::CUiGroup::Orientation::Horizontal);
	CHECK(ecs.getComponent<ecs::CUiGroup>(gSub).collapsed);

	REQUIRE(ecs.hasComponent<ecs::CUiControl>(ctrl));
	CHECK(ecs.getComponent<ecs::CUiControl>(ctrl).panel == entt::to_integral(panel));
	CHECK(ecs.getComponent<ecs::CUiControl>(ctrl).group == entt::to_integral(gSub));
	CHECK(ecs.getComponent<ecs::CUiControl>(ctrl).target == entt::to_integral(lfo));

	REQUIRE(ecs.hasComponent<ecs::CUiAction>(act));
	CHECK(ecs.getComponent<ecs::CUiAction>(act).panel == entt::to_integral(panel));
	CHECK(ecs.getComponent<ecs::CUiAction>(act).group == entt::to_integral(gSub));
}

TEST_CASE("Contract import resolves anim references from document ids to entity names") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "0.9.0",
		"document": { "title": "anim-refs" },
		"entities": [
			{
				"id": "lfo-1",
				"components": {
					"rig.meta.named": { "name": "Pulse" },
					"rig.mod.lfo": { "waveform": "sine", "frequency": 0.5 }
				}
			},
			{
				"id": "fill-1",
				"components": {
					"rig.meta.named": { "name": "Fill" },
					"rig.geometry.rectangle": { "x": 0, "y": 0, "width": 10, "height": 10 }
				}
			},
			{
				"id": "bind-1",
				"components": {
					"rig.meta.named": { "name": "Bind" },
					"rig.mod.binding": { "source": "lfo-1", "target": "fill-1", "propertyKey": "frequency" },
					"rig.anim.tween": { "target": "fill-1", "propertyKey": "opacity" }
				}
			}
		]
	})";
	auto result = importWithPackCodecs(f, jsonText, "anim-refs");
	REQUIRE(result.ok);

	const auto pulse = ecs.findEntity("Pulse");
	REQUIRE(pulse != entt::null);
	REQUIRE(ecs.hasComponent<ecs::CModLfo>(pulse));
	CHECK(ecs.getComponent<ecs::CModLfo>(pulse).waveform == "sine");

	const auto bind = ecs.findEntity("Bind");
	REQUIRE(bind != entt::null);
	REQUIRE(ecs.hasComponent<ecs::CModBinding>(bind));
	const auto& binding = ecs.getComponent<ecs::CModBinding>(bind);
	CHECK(binding.source == "Pulse");
	CHECK(binding.target == "Fill");

	REQUIRE(ecs.hasComponent<ecs::CTween>(bind));
	CHECK(ecs.getComponent<ecs::CTween>(bind).target == "Fill");
}

TEST_CASE("Contract import resolves render material albedoMap and environment hdri via rig3D") {
	SpineFixture f;
	auto& ecs = f.ecs();
	const char* jsonText = R"({
		"rig": "1.4.0",
		"document": { "title": "pbr-refs" },
		"entities": [
			{
				"id": "sky-env",
				"components": {
					"rig.render.environment": { "hdri": "sky-hdr", "intensity": 1.75 }
				}
			},
			{
				"id": "sky-hdr",
				"components": {
					"rig.media.asset_ref": { "kind": "image", "path": "env/sky.hdr" }
				}
			},
			{
				"id": "albedo-tex",
				"components": {
					"rig.media.asset_ref": { "kind": "image", "path": "tex/albedo.png" }
				}
			},
			{
				"id": "hero",
				"components": {
					"rig.spatial.transform": {},
					"rig.geometry.mesh": {
						"mode": "triangles",
						"positions": [0,0,0, 1,0,0, 0,1,0],
						"indices": [0, 1, 2]
					},
					"rig.render.material": {
						"albedoRgb": [0.9, 0.7, 0.5],
						"albedoMap": "albedo-tex",
						"metallic": 0.25,
						"roughness": 0.6
					}
				}
			}
		]
	})";
	const auto result = importWithPackCodecs(f, jsonText, "pbr-refs");
	REQUIRE(result.ok);
	CHECK(result.skipped.empty());

	auto envView = ecs.view<ecs::CRenderEnvironment>();
	REQUIRE(envView.begin() != envView.end());
	const auto& env = envView.get<ecs::CRenderEnvironment>(*envView.begin());
	CHECK(env.intensity == doctest::Approx(1.75f));
	REQUIRE(ecs.registry().valid(env.hdri));
	REQUIRE(ecs.hasComponent<ecs::CAssetRef>(env.hdri));
	CHECK(ecs.getComponent<ecs::CAssetRef>(env.hdri).path == "env/sky.hdr");

	auto matView = ecs.view<ecs::CRenderMaterial>();
	REQUIRE(matView.begin() != matView.end());
	const auto& mat = matView.get<ecs::CRenderMaterial>(*matView.begin());
	CHECK(mat.metallic == doctest::Approx(0.25f));
	CHECK(mat.roughness == doctest::Approx(0.6f));
	REQUIRE(ecs.registry().valid(mat.albedoMap));
	REQUIRE(ecs.hasComponent<ecs::CAssetRef>(mat.albedoMap));
	CHECK(ecs.getComponent<ecs::CAssetRef>(mat.albedoMap).path == "tex/albedo.png");
}

TEST_CASE("custom ecs.serializers codec imports without appearing in skipped") {
	SpineFixture f;
	auto& ecs = f.ecs();

	struct CSmokeMarker {
		float value = 0.f;
	};
	ecs.registerComponent<CSmokeMarker>("SmokeMarker", true);
	project::addSerializer<CSmokeMarker>(
		ecs.serializers(), "SmokeMarker", "x.rigkit.smoke_marker",
		[](entt::registry& reg, entt::entity e, project::ordered_json& j) {
			if (!reg.all_of<CSmokeMarker>(e)) {
				return false;
			}
			j["value"] = reg.get<CSmokeMarker>(e).value;
			return true;
		},
		[](entt::registry& reg, entt::entity e, const project::ordered_json& j) {
			CSmokeMarker m;
			if (j.contains("value") && j["value"].is_number()) {
				m.value = j["value"].get<float>();
			}
			reg.emplace_or_replace<CSmokeMarker>(e, m);
			return true;
		});

	REQUIRE(ecs.serializers().hasSchema("x.rigkit.smoke_marker"));

	const char* jsonText = R"({
		"rig": "1.4.0",
		"document": { "title": "custom-codec" },
		"entities": [
			{
				"id": "marked",
				"components": {
					"rig.spatial.transform": {},
					"x.rigkit.smoke_marker": { "value": 42.5 }
				}
			}
		]
	})";
	const auto result = importWithPackCodecs(f, jsonText, "custom-codec");
	REQUIRE(result.ok);
	for (const auto& skip : result.skipped) {
		CHECK(skip.find("x.rigkit.smoke_marker") == std::string::npos);
	}

	const auto marked = ecs.findEntity("marked");
	REQUIRE(marked != entt::null);
	REQUIRE(ecs.hasComponent<CSmokeMarker>(marked));
	CHECK(ecs.getComponent<CSmokeMarker>(marked).value == doctest::Approx(42.5f));
}

TEST_CASE("ecs.serializers survives clear and exchangeDocument") {
	SpineFixture f;
	auto& ecs = f.ecs();
	REQUIRE(ecs.serializers().hasSchema("rig.spatial.transform"));
	const auto before = ecs.serializers().serializers().size();
	REQUIRE(before > 0);

	ecs.createEntity("temp");
	ecs.clear();
	CHECK(ecs.serializers().serializers().size() == before);
	CHECK(ecs.serializers().hasSchema("rig.spatial.transform"));

	EcsDocument parked;
	ecs.exchangeDocument(parked);
	CHECK(ecs.serializers().serializers().size() == before);
	CHECK(ecs.serializers().hasSchema("rig.spatial.transform"));
}
