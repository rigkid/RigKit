#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

#include "ecs/MEcs.h"
#include "AnimSerializers.h"
#include "CAnimBind.h"
#include "CAnimSkin.h"
#include "CAnimTrack.h"
#include "CAssetRef.h"
#include "CDrawStyle.h"
#include "CMesh.h"
#include "CPage.h"
#include "CProject.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CRigidbody.h"
#include "CSimShape.h"
#include "CSpatialFrame.h"
#include "CSphere.h"
#include "CStagePrefab.h"
#include "CTransform.h"
#include "ComponentSerializers.h"
#include "ContractImport.h"
#include "DocumentEnvelope.h"
#include "ProjectSerializer.h"
#include "SceneSerializers.h"
#include "SpatialFrameConvert.h"
#include "StageScene.h"
#include "SurfaceIbl.h"

#include <cmath>
#include <vector>

TEST_CASE("feature actors, pose guard, and prefab spawn") {
	rigkit::MEcs ecs;
	stage::registerComponents(ecs);
	stage::addFeatureActors(ecs);

	auto ground = stage::find(ecs, "stage-ground");
	REQUIRE(ecs.hasComponent<rigkit::ecs::CRenderMaterial>(ground));
	const auto& groundMat = ecs.getComponent<rigkit::ecs::CRenderMaterial>(ground);
	CHECK(groundMat.roughness == doctest::Approx(0.92f));
	REQUIRE(ecs.hasComponent<rigkit::ecs::CAssetRef>(groundMat.albedoMap));
	CHECK(ecs.getComponent<rigkit::ecs::CAssetRef>(groundMat.albedoMap).path ==
		  "meshes/checker.png");

	auto ball = stage::find(ecs, "ball");
	REQUIRE(ecs.hasComponent<rigkit::ecs::CRenderMaterial>(ball));
	CHECK(ecs.getComponent<rigkit::ecs::CRenderMaterial>(ball).metallic == doctest::Approx(0.85f));
	CHECK(ecs.getComponent<rigkit::ecs::CRenderMaterial>(ball).roughness == doctest::Approx(0.28f));

	auto sky = stage::find(ecs, "stage-sky");
	REQUIRE(ecs.hasComponent<rigkit::ecs::CRenderEnvironment>(sky));
	const auto skyMap = ecs.getComponent<rigkit::ecs::CRenderEnvironment>(sky).hdri;
	REQUIRE(ecs.hasComponent<rigkit::ecs::CAssetRef>(skyMap));
	CHECK(ecs.getComponent<rigkit::ecs::CAssetRef>(skyMap).path == "env/sky.hdr");

	CHECK(stage::find(ecs, "ball") != entt::null);
	CHECK(stage::find(ecs, "drop") != entt::null);
	CHECK(stage::find(ecs, "stage-cloth") != entt::null);
	CHECK(stage::find(ecs, "missing") == entt::null);
	CHECK(stage::rigidbodyCount(ecs) == 1);
	CHECK(stage::simOwnsPose(ecs, stage::find(ecs, "ball")));
	CHECK(stage::simOwnsPose(ecs, stage::find(ecs, "stage-cloth")));
	CHECK_FALSE(stage::simOwnsPose(ecs, stage::find(ecs, "stage-camera")));
	CHECK_FALSE(stage::simOwnsPose(ecs, stage::find(ecs, "drop")));

	auto camera = stage::find(ecs, "stage-camera");
	CHECK(stage::setPosition(ecs, camera, {1.f, 2.f, 3.f}));
	glm::vec3 cam{0.f};
	CHECK(stage::positionOf(ecs, camera, cam));
	CHECK(cam.x == doctest::Approx(1.f));
	CHECK(cam.z == doctest::Approx(3.f));

	glm::vec3 before{0.f};
	CHECK(stage::positionOf(ecs, ball, before));
	CHECK_FALSE(stage::setPosition(ecs, ball, {9.f, 9.f, 9.f}));
	glm::vec3 after{0.f};
	CHECK(stage::positionOf(ecs, ball, after));
	CHECK(after.y == doctest::Approx(before.y));

	glm::vec3 launch{0.f};
	CHECK(stage::velocityOf(ecs, ball, launch));
	CHECK(launch.x == doctest::Approx(0.4f));
	CHECK_FALSE(stage::velocityOf(ecs, camera, launch));

	const auto beforeCount = ecs.getEntityCount();
	auto spawned = stage::spawn(ecs, "drop", {2.f, 5.f, 3.f}, {1.f, 0.f, 0.f});
	CHECK(spawned != entt::null);
	CHECK(ecs.getEntityCount() == beforeCount + 1);
	CHECK(stage::rigidbodyCount(ecs) == 2);
	CHECK(stage::simOwnsPose(ecs, spawned));
	CHECK_FALSE(stage::setPosition(ecs, spawned, {0.f, 0.f, 0.f}));

	glm::vec3 at{0.f};
	CHECK(stage::positionOf(ecs, spawned, at));
	CHECK(at.x == doctest::Approx(2.f));
	CHECK(at.y == doctest::Approx(5.f));
	CHECK(at.z == doctest::Approx(3.f));
	CHECK(ecs.getComponent<rigkit::ecs::CSphere>(spawned).radius == doctest::Approx(0.28f));
	CHECK(ecs.getComponent<rigkit::ecs::CSimShape>(spawned).radius == doctest::Approx(0.28f));
	CHECK(ecs.getComponent<rigkit::ecs::CRigidbody>(spawned).mass == doctest::Approx(0.8f));
	glm::vec3 vel{0.f};
	CHECK(stage::velocityOf(ecs, spawned, vel));
	CHECK(vel.x == doctest::Approx(1.f));
	CHECK(ecs.getComponent<rigkit::ecs::CDrawStyle>(spawned).fillR == doctest::Approx(0.25f));
	CHECK(ecs.getComponent<rigkit::ecs::CDrawStyle>(spawned).fillG == doctest::Approx(0.55f));
	CHECK(ecs.getComponent<rigkit::ecs::CDrawStyle>(spawned).fillB == doctest::Approx(0.95f));
	REQUIRE(ecs.hasComponent<rigkit::ecs::CRenderMaterial>(spawned));
	CHECK(ecs.getComponent<rigkit::ecs::CRenderMaterial>(spawned).albedoB ==
		  doctest::Approx(0.95f));
	CHECK(ecs.getComponent<rigkit::ecs::CRenderMaterial>(spawned).roughness ==
		  doctest::Approx(0.4f));
	CHECK(stage::find(ecs, "drop-1") == spawned);
	CHECK(ecs.getComponent<stage::CStagePrefab>(stage::find(ecs, "drop")).name == "drop");
	CHECK(stage::spawn(ecs, "nope", {}, {}) == entt::null);

	auto marker = stage::create(ecs, "marker");
	CHECK(stage::setPosition(ecs, marker, {0.4f, 1.2f, -2.f}));
	glm::vec3 markerAt{0.f};
	CHECK(stage::positionOf(ecs, marker, markerAt));
	CHECK(markerAt.x == doctest::Approx(0.4f));
	stage::destroy(ecs, marker);
	CHECK(stage::find(ecs, "marker") == entt::null);
	stage::destroy(ecs, entt::null);
}

TEST_CASE("lat-long irradiance") {
	constexpr int kW = 64;
	constexpr int kH = 32;
	std::vector<float> white(static_cast<size_t>(kW * kH * 4), 1.f);
	const auto sh = rigkit::ecs::shFromLatlong(white.data(), kW, kH);
	const glm::vec3 up = rigkit::ecs::shEval(sh, {0.f, 1.f, 0.f});
	const glm::vec3 down = rigkit::ecs::shEval(sh, {0.f, -1.f, 0.f});
	CHECK(up.x == doctest::Approx(3.1416f).epsilon(0.05));
	CHECK(down.y == doctest::Approx(up.y).epsilon(0.05));

	std::vector<float> sky(static_cast<size_t>(kW * kH * 4), 0.f);
	for (int y = 0; y < kH / 2; ++y) {
		for (int x = 0; x < kW; ++x) {
			float* p = sky.data() + (static_cast<size_t>(y * kW + x) * 4);
			p[0] = 1.f;
			p[1] = 1.f;
			p[2] = 1.f;
			p[3] = 1.f;
		}
	}
	const auto skySh = rigkit::ecs::shFromLatlong(sky.data(), kW, kH);
	const float above = rigkit::ecs::shEval(skySh, {0.f, 1.f, 0.f}).x;
	const float below = rigkit::ecs::shEval(skySh, {0.f, -1.f, 0.f}).x;
	CHECK(above > below * 2.f);
}

TEST_CASE("spatial frame conversion: Blender RH and Unreal LH to RigKit native 3D") {
	using rigkit::ecs::CSpatialFrame;
	const auto native = CSpatialFrame::native3D("m");

	// Blender: RH, +Z up, +Y forward, m, ccw -> RigKit: RH, +Y up, -Z forward, m, ccw.
	const auto blenderConv =
		rigkit::project::makeFrameConversion(CSpatialFrame::blender3D(), native);
	CHECK_FALSE(blenderConv.identity);
	CHECK(blenderConv.det == doctest::Approx(1.f));
	CHECK(blenderConv.scale == doctest::Approx(1.f));
	CHECK_FALSE(blenderConv.flipWinding);

	const glm::vec3 bUp = blenderConv.point({0.f, 0.f, 1.f});
	CHECK(bUp.x == doctest::Approx(0.f));
	CHECK(bUp.y == doctest::Approx(1.f));
	CHECK(bUp.z == doctest::Approx(0.f));

	const glm::vec3 bFwd = blenderConv.point({0.f, 1.f, 0.f});
	CHECK(bFwd.x == doctest::Approx(0.f));
	CHECK(bFwd.y == doctest::Approx(0.f));
	CHECK(bFwd.z == doctest::Approx(-1.f));

	// Unreal: LH, +Z up, +X forward, cm, cw -> RigKit: RH, +Y up, -Z forward, m, ccw.
	const auto ueConv = rigkit::project::makeFrameConversion(CSpatialFrame::unreal3D(), native);
	CHECK_FALSE(ueConv.identity);
	CHECK(ueConv.det == doctest::Approx(-1.f));
	CHECK(ueConv.scale == doctest::Approx(0.01f));
	CHECK(ueConv.flipWinding);

	// 100 cm forward (+X) + 200 cm right (+Y) + 50 cm up (+Z) -> (2 m right, 0.5 m up, -1 m fwd)
	const glm::vec3 uePt = ueConv.point({100.f, 200.f, 50.f});
	CHECK(uePt.x == doctest::Approx(2.f));
	CHECK(uePt.y == doctest::Approx(0.5f));
	CHECK(uePt.z == doctest::Approx(-1.f));

	// Yaw +90 deg around Unreal +Z turns Unreal +X forward onto Unreal +Y right.
	// Converted quaternion must turn RigKit -Z forward onto RigKit +X right.
	const float s = std::sin(3.14159265f * 0.25f);
	const float c = std::cos(3.14159265f * 0.25f);
	const glm::quat ueYaw(c, 0.f, 0.f, s);
	const glm::quat rkYaw = ueConv.rotation(ueYaw);
	const glm::vec3 turned = rkYaw * glm::vec3(0.f, 0.f, -1.f);
	CHECK(turned.x == doctest::Approx(1.f).epsilon(1e-4));
	CHECK(turned.y == doctest::Approx(0.f).epsilon(1e-4));
	CHECK(turned.z == doctest::Approx(0.f).epsilon(1e-4));

	// Scale permutation (X->Z, Y->X, Z->Y) stays positive.
	const glm::vec3 ueScale = ueConv.scaleVec({2.f, 3.f, 4.f});
	CHECK(ueScale.x == doctest::Approx(3.f));
	CHECK(ueScale.y == doctest::Approx(4.f));
	CHECK(ueScale.z == doctest::Approx(2.f));
}

TEST_CASE("ContractImport converts Unreal LH scene and reverses CW triangle winding") {
	const char* unrealDoc = R"({
		"rig": "2.0.0",
		"document": { "title": "Unreal probe" },
		"entities": [
			{
				"id": "world",
				"components": {
					"rig.meta.named": { "name": "World" },
					"rig.spatial.vertex": {},
					"rig.spatial.frame": {
						"space": "3d",
						"unit": "cm",
						"handedness": "left",
						"up": "+z",
						"forward": "+x",
						"frontFace": "cw"
					}
				}
			},
			{
				"id": "tri",
				"components": {
					"rig.meta.named": { "name": "Tri" },
					"rig.spatial.relationship": { "parent": "world" },
					"rig.spatial.transform": { "position": [100, 0, 50] },
					"rig.geometry.mesh": {
						"positions": [0, 0, 0, 0, 0, 100, 0, 100, 0],
						"indices": [0, 1, 2],
						"mode": "triangles"
					}
				}
			}
		]
	})";

	rigkit::MEcs ecs;
	rigkit::project::registerComponentSerializers(ecs.serializers());
	rigkit::scene::registerSceneSerializers(ecs.serializers());
	const auto res = rigkit::project::importContractJson(ecs, unrealDoc, "unreal-probe");
	REQUIRE(res.ok);
	CHECK(res.skipped.empty());
	const auto triIt = res.entities.find("tri");
	REQUIRE(triIt != res.entities.end());
	const auto& xf = ecs.getComponent<rigkit::ecs::CTransform>(triIt->second);
	CHECK(xf.position.x == doctest::Approx(0.f));
	CHECK(xf.position.y == doctest::Approx(0.5f));
	CHECK(xf.position.z == doctest::Approx(-1.f));

	const auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(triIt->second);
	REQUIRE(mesh.indices.size() == 3);
	CHECK(mesh.indices[0] == 0);
	CHECK(mesh.indices[1] == 2);
	CHECK(mesh.indices[2] == 1);

	const auto worldIt = res.entities.find("world");
	REQUIRE(worldIt != res.entities.end());
	const auto& frame = ecs.getComponent<rigkit::ecs::CSpatialFrame>(worldIt->second);
	CHECK(frame == rigkit::ecs::CSpatialFrame::native3D("m"));
}

TEST_CASE(
	"ProjectSerializer emits RigWorks 2.0.0 without defaultUnit and with explicit frame/anchor") {
	rigkit::MEcs ecs;
	auto docEntity = ecs.createEntity("project");
	rigkit::ecs::CProject doc;
	doc.title = "Page smoke";
	doc.defaultUnit = "mm";
	ecs.addComponent(docEntity, doc);
	rigkit::project::bindDocument(ecs.registry(), docEntity);

	auto pageEntity = ecs.createEntity("page-1");
	rigkit::ecs::CPage page;
	page.width = 210.f;
	page.height = 297.f;
	ecs.addComponent(pageEntity, page);

	rigkit::project::ProjectSerializer serializer;
	rigkit::project::registerPageSerializers(ecs.serializers());
	std::string out;
	REQUIRE(serializer.saveToString(ecs, out));

	const auto parsed = rigkit::project::ordered_json::parse(out);
	CHECK(parsed["rig"] == "2.0.0");
	CHECK_FALSE(parsed["document"].contains("defaultUnit"));
	CHECK_FALSE(parsed["document"].contains("colorSpace"));
	REQUIRE(parsed["entities"].size() == 1);
	const auto& comps = parsed["entities"][0]["components"];
	CHECK(comps.contains("rig.layout.page"));
	CHECK(comps.contains("rig.spatial.anchor"));
	CHECK(comps["rig.spatial.anchor"]["point"] == "top-left");
	CHECK(comps.contains("rig.spatial.frame"));
	CHECK(comps["rig.spatial.frame"]["space"] == "2d");
	CHECK(comps["rig.spatial.frame"]["unit"] == "mm");
}

TEST_CASE("ContractImport converts skeletal anim and unparented siblings on foreign 3D frame") {
	// Blender +Z up, +Y forward, right-handed, ccw, metres:
	// (x, y, z)_Blender -> (x, z, -y)_RigKit.
	const char* blenderRig = R"({
		"rig": "2.0.0",
		"document": { "title": "Blender rig probe" },
		"entities": [
			{
				"id": "scene",
				"components": {
					"rig.meta.named": { "name": "Scene" },
					"rig.spatial.vertex": {},
					"rig.spatial.frame": {
						"space": "3d",
						"unit": "m",
						"handedness": "right",
						"up": "+z",
						"forward": "+y",
						"frontFace": "ccw"
					}
				}
			},
			{
				"id": "sibling",
				"components": {
					"rig.meta.named": { "name": "UnparentedSibling" },
					"rig.spatial.transform": { "position": [1, 2, 3] }
				}
			},
			{
				"id": "bone",
				"components": {
					"rig.meta.named": { "name": "Tip" },
					"rig.spatial.relationship": { "parent": "scene" },
					"rig.spatial.transform": { "position": [0, 0, 1] },
					"rig.anim.bind": { "position": [0, 0, 1], "scale": [1, 2, 3] }
				}
			},
			{
				"id": "skinned",
				"components": {
					"rig.meta.named": { "name": "Skinned" },
					"rig.spatial.relationship": { "parent": "scene" },
					"rig.spatial.transform": { "position": [0, 0, 0] },
					"rig.geometry.mesh": {
						"positions": [0, 0, 0, 1, 0, 0, 0, 0, 1],
						"indices": [0, 1, 2],
						"mode": "triangles"
					},
					"rig.anim.skin": {
						"skeleton": "scene",
						"joints": ["bone"],
						"inverseBind": [1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,-1,1],
						"jointIndices": [0,0,0,0, 0,0,0,0, 0,0,0,0],
						"jointWeights": [1,0,0,0, 1,0,0,0, 1,0,0,0]
					}
				}
			},
			{
				"id": "track",
				"components": {
					"rig.meta.named": { "name": "PosTrack" },
					"rig.anim.track": {
						"target": "bone",
						"propertyKey": "position",
						"times": [0, 1],
						"values": [0, 0, 1, 0, 2, 0],
						"stride": 3
					}
				}
			}
		]
	})";

	rigkit::MEcs ecs;
	rigkit::project::registerComponentSerializers(ecs.serializers());
	rigkit::scene::registerSceneSerializers(ecs.serializers());
	rigkit::anim::registerProjectSerializers(ecs.serializers());

	const auto res = rigkit::project::importContractJson(ecs, blenderRig, "blender-rig");
	REQUIRE(res.ok);
	CHECK(res.skipped.empty());

	// Unparented sibling converted under the single frame root: (1, 2, 3) -> (1, 3, -2).
	const auto sibIt = res.entities.find("sibling");
	REQUIRE(sibIt != res.entities.end());
	const auto& sibXf = ecs.getComponent<rigkit::ecs::CTransform>(sibIt->second);
	CHECK(sibXf.position.x == doctest::Approx(1.f));
	CHECK(sibXf.position.y == doctest::Approx(3.f));
	CHECK(sibXf.position.z == doctest::Approx(-2.f));

	// CAnimBind converted: pos (0,0,1) -> (0,1,0), scale (1,2,3) -> (1,3,2).
	const auto boneIt = res.entities.find("bone");
	REQUIRE(boneIt != res.entities.end());
	REQUIRE(ecs.hasComponent<rigkit::ecs::CAnimBind>(boneIt->second));
	const auto& bind = ecs.getComponent<rigkit::ecs::CAnimBind>(boneIt->second);
	CHECK(bind.position.x == doctest::Approx(0.f));
	CHECK(bind.position.y == doctest::Approx(1.f));
	CHECK(bind.position.z == doctest::Approx(0.f));
	CHECK(bind.scale.x == doctest::Approx(1.f));
	CHECK(bind.scale.y == doctest::Approx(3.f));
	CHECK(bind.scale.z == doctest::Approx(2.f));

	// CAnimSkin inverseBind translation (0,0,-1) -> (0,-1,0).
	const auto skinIt = res.entities.find("skinned");
	REQUIRE(skinIt != res.entities.end());
	REQUIRE(ecs.hasComponent<rigkit::ecs::CAnimSkin>(skinIt->second));
	const auto& skin = ecs.getComponent<rigkit::ecs::CAnimSkin>(skinIt->second);
	REQUIRE(skin.inverseBind.size() == 16);
	CHECK(skin.inverseBind[12] == doctest::Approx(0.f));
	CHECK(skin.inverseBind[13] == doctest::Approx(-1.f));
	CHECK(skin.inverseBind[14] == doctest::Approx(0.f));

	// Unparented CAnimTrack targeting bone converted: (0,0,1) -> (0,1,0) and (0,2,0) -> (0,0,-2).
	const auto trackIt = res.entities.find("track");
	REQUIRE(trackIt != res.entities.end());
	REQUIRE(ecs.hasComponent<rigkit::ecs::CAnimTrack>(trackIt->second));
	const auto& track = ecs.getComponent<rigkit::ecs::CAnimTrack>(trackIt->second);
	REQUIRE(track.values.size() == 6);
	CHECK(track.values[0] == doctest::Approx(0.f));
	CHECK(track.values[1] == doctest::Approx(1.f));
	CHECK(track.values[2] == doctest::Approx(0.f));
	CHECK(track.values[3] == doctest::Approx(0.f));
	CHECK(track.values[4] == doctest::Approx(0.f));
	CHECK(track.values[5] == doctest::Approx(-2.f));
}

TEST_CASE("ContractImport loads Blender Principled PBR material maps, alpha, IOR, clearcoat, and "
		  "tangents") {
	const char* blenderPbr = R"({
		"rig": "2.0.0",
		"document": { "title": "Blender PBR" },
		"entities": [
			{
				"id": "scene",
				"components": {
					"rig.meta.named": { "name": "Scene" },
					"rig.spatial.vertex": {},
					"rig.spatial.frame": {
						"space": "3d", "unit": "m",
						"handedness": "right", "up": "+z", "forward": "+y", "frontFace": "ccw"
					}
				}
			},
			{ "id": "a_alb", "components": { "rig.media.asset_ref": { "kind": "image", "path": "paint_albedo.png" } } },
			{ "id": "a_nrm", "components": { "rig.media.asset_ref": { "kind": "image", "path": "paint_normal.png" } } },
			{ "id": "a_mr",  "components": { "rig.media.asset_ref": { "kind": "image", "path": "paint_mr.png" } } },
			{ "id": "a_ao",  "components": { "rig.media.asset_ref": { "kind": "image", "path": "paint_ao.png" } } },
			{ "id": "a_em",  "components": { "rig.media.asset_ref": { "kind": "image", "path": "paint_emissive.png" } } },
			{
				"id": "cube",
				"components": {
					"rig.meta.named": { "name": "Cube" },
					"rig.spatial.relationship": { "parent": "scene" },
					"rig.spatial.transform": { "position": [0, 0, 1] },
					"rig.geometry.mesh": {
						"positions": [0, 0, 0, 1, 0, 0, 0, 1, 0],
						"normals": [0, 0, 1, 0, 0, 1, 0, 0, 1],
						"tangents": [1, 0, 0, 1, 0, 1, 0, -1, 0, 0, 1, 1],
						"texcoords": [0, 0, 1, 0, 0, 1],
						"indices": [0, 1, 2],
						"mode": "triangles"
					},
					"rig.render.material": {
						"albedoRgb": [0.9, 0.85, 0.8],
						"albedoMap": "a_alb",
						"metallic": 0.25,
						"roughness": 0.35,
						"emissive": [1.0, 0.4, 0.1],
						"emissiveStrength": 2.5,
						"emissiveMap": "a_em",
						"normalMap": "a_nrm",
						"normalScale": 0.75,
						"metallicRoughnessMap": "a_mr",
						"occlusionMap": "a_ao",
						"occlusionStrength": 0.8,
						"alpha": 0.9,
						"alphaMode": "mask",
						"alphaCutoff": 0.35,
						"doubleSided": true,
						"ior": 1.65,
						"clearcoat": 0.8,
						"clearcoatRoughness": 0.12
					}
				}
			}
		]
	})";

	rigkit::MEcs ecs;
	rigkit::project::registerComponentSerializers(ecs.serializers());
	rigkit::scene::registerSceneSerializers(ecs.serializers());
	const auto res = rigkit::project::importContractJson(ecs, blenderPbr, "blender-pbr");
	REQUIRE(res.ok);
	CHECK(res.skipped.empty());

	const auto cubeIt = res.entities.find("cube");
	REQUIRE(cubeIt != res.entities.end());
	const auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(cubeIt->second);
	REQUIRE(mesh.tangents.size() == 3);
	// Blender Z-up -> RigKit Y-up: (x, y, z) -> (x, z, -y); RH preserves w.
	CHECK(mesh.tangents[0].x == doctest::Approx(1.f));
	CHECK(mesh.tangents[0].w == doctest::Approx(1.f));
	CHECK(mesh.tangents[1].z == doctest::Approx(-1.f));
	CHECK(mesh.tangents[1].w == doctest::Approx(-1.f));
	CHECK(mesh.tangents[2].y == doctest::Approx(1.f));

	const auto& mat = ecs.getComponent<rigkit::ecs::CRenderMaterial>(cubeIt->second);
	CHECK(mat.albedoR == doctest::Approx(0.9f));
	CHECK(mat.albedoG == doctest::Approx(0.85f));
	CHECK(mat.albedoB == doctest::Approx(0.8f));
	CHECK(mat.metallic == doctest::Approx(0.25f));
	CHECK(mat.roughness == doctest::Approx(0.35f));
	CHECK(mat.emissive().r == doctest::Approx(1.0f));
	CHECK(mat.emissiveStrength == doctest::Approx(2.5f));
	CHECK(mat.normalScale == doctest::Approx(0.75f));
	CHECK(mat.occlusionStrength == doctest::Approx(0.8f));
	CHECK(mat.alpha == doctest::Approx(0.9f));
	CHECK(mat.alphaMode == rigkit::ecs::CRenderMaterial::AlphaMode::Mask);
	CHECK(mat.alphaCutoff == doctest::Approx(0.35f));
	CHECK(mat.doubleSided);
	CHECK(mat.ior == doctest::Approx(1.65f));
	CHECK(mat.clearcoat == doctest::Approx(0.8f));
	CHECK(mat.clearcoatRoughness == doctest::Approx(0.12f));
	CHECK(mat.albedoMap == res.entities.at("a_alb"));
	CHECK(mat.normalMap == res.entities.at("a_nrm"));
	CHECK(mat.metallicRoughnessMap == res.entities.at("a_mr"));
	CHECK(mat.occlusionMap == res.entities.at("a_ao"));
	CHECK(mat.emissiveMap == res.entities.at("a_em"));
}
