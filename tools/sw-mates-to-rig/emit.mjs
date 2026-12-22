#!/usr/bin/env node
/**
 * Emit a RigWorks document from a mates JSON intermediate.
 *
 *   node tools/sw-mates-to-rig/emit.mjs mates.json -o assembly.rig
 *
 * Intermediate: title, unit, up, forward, bodies[], joints[].
 * Bodies -> spatial links (+ optional asset_ref). Joints -> rig.sim.joint.
 * Bodies are kinematic (joints drive them) unless the file sets dynamics: true
 * or a body sets bodyType. The root and fixed bodies are static.
 */
import fs from "node:fs";
import path from "node:path";

const RIG = "2.0.0";
const JOINT_KINDS = new Set(["fixed", "hinge", "distance", "spring", "slider", "ball"]);

function usage() {
	console.error(`Usage:
  node tools/sw-mates-to-rig/emit.mjs <mates.json> [-o <out.rig>]

Writes a rig.document envelope with links + rig.sim.joint entities.`);
	process.exit(1);
}

function die(msg) {
	console.error(`sw-mates-to-rig: ${msg}`);
	process.exit(1);
}

function asVec3(v, label) {
	if (!Array.isArray(v) || v.length !== 3 || v.some((n) => typeof n !== "number")) {
		die(`${label} must be [x, y, z] numbers`);
	}
	return v;
}

function parseArgs(argv) {
	const args = argv.slice(2);
	if (args.length === 0 || args.includes("-h") || args.includes("--help")) usage();
	let input = null;
	let output = null;
	for (let i = 0; i < args.length; i++) {
		if (args[i] === "-o" || args[i] === "--output") {
			output = args[++i];
			continue;
		}
		if (args[i].startsWith("-")) die(`unknown flag ${args[i]}`);
		if (input) die("only one input file");
		input = args[i];
	}
	if (!input) usage();
	return { input, output };
}

function emit(mates) {
	const bodies = mates.bodies;
	const joints = mates.joints ?? [];
	if (!Array.isArray(bodies) || bodies.length === 0) die("bodies[] required");

	const ids = new Set(["world"]);
	for (const b of bodies) {
		if (!b?.id || typeof b.id !== "string") die("each body needs string id");
		if (ids.has(b.id)) die(`duplicate id ${b.id}`);
		ids.add(b.id);
	}

	const bodyIds = new Set(bodies.map((b) => b.id));
	for (const j of joints) {
		if (!j?.id || typeof j.id !== "string") die("each joint needs string id");
		if (ids.has(j.id)) die(`duplicate id ${j.id}`);
		ids.add(j.id);
		if (!JOINT_KINDS.has(j.kind)) {
			die(`joint ${j.id}: kind must be one of ${[...JOINT_KINDS].join(", ")}`);
		}
		if (!bodyIds.has(j.a)) die(`joint ${j.id}: a="${j.a}" is not a body id`);
		if (!bodyIds.has(j.b)) die(`joint ${j.id}: b="${j.b}" is not a body id`);
	}

	const unit = mates.unit ?? "m";
	const up = mates.up ?? "+y";
	const forward = mates.forward ?? "-z";
	const title = mates.title ?? "SolidWorks assembly";
	const rootBody = bodies.find((b) => b.fixed) ?? bodies[0];

	/** @type {object[]} */
	const entities = [
		{
			id: "world",
			components: {
				"rig.meta.named": { name: "World", stableId: "world" },
				"rig.spatial.vertex": {},
				"rig.spatial.frame": {
					space: "3d",
					unit,
					handedness: "right",
					up,
					forward,
					frontFace: "ccw",
				},
			},
		},
	];

	for (const b of bodies) {
		const parent = b.parent ?? (b.id === rootBody.id ? "world" : rootBody.id);
		if (parent !== "world" && !bodyIds.has(parent)) {
			die(`body ${b.id}: parent="${parent}" unknown`);
		}

		const name = b.name ?? b.id;
		const transform = {
			position: asVec3(b.position ?? [0, 0, 0], `body ${b.id} position`),
		};
		if (b.rotation) {
			const r = b.rotation;
			if (!Array.isArray(r) || r.length !== 4 || r.some((n) => typeof n !== "number")) {
				die(`body ${b.id}: rotation must be [x,y,z,w]`);
			}
			transform.rotation = r;
		}

		const components = {
			"rig.meta.named": { name, stableId: b.id },
			"rig.spatial.relationship": { parent },
			"rig.spatial.transform": transform,
		};

		if (b.id === rootBody.id) {
			components["rig.sim.articulation"] = { fixedBase: true };
			components["rig.sim.rigidbody"] = { bodyType: "static" };
		} else if (b.fixed) {
			components["rig.sim.rigidbody"] = { bodyType: "static" };
		} else {
			// A driven machine is kinematic: joints move it. dynamics:true makes it fall and swing.
			const bodyType = b.bodyType ?? (mates.dynamics === true ? "dynamic" : "kinematic");
			const rb = { bodyType };
			if (bodyType === "dynamic" && typeof b.mass === "number") rb.mass = b.mass;
			components["rig.sim.rigidbody"] = rb;
		}

		if (b.mesh) {
			components["rig.media.asset_ref"] = { kind: "model", path: b.mesh };
		}

		entities.push({ id: b.id, components });
	}

	for (const j of joints) {
		const name = j.name ?? j.id;
		const joint = {
			kind: j.kind,
			a: j.a,
			b: j.b,
		};
		if (j.axis) joint.axis = asVec3(j.axis, `joint ${j.id} axis`);
		if (j.anchorA) joint.anchorA = asVec3(j.anchorA, `joint ${j.id} anchorA`);
		if (j.anchorB) joint.anchorB = asVec3(j.anchorB, `joint ${j.id} anchorB`);
		if (typeof j.min === "number") joint.min = j.min;
		if (typeof j.max === "number") joint.max = j.max;
		if (typeof j.position === "number") joint.position = j.position;
		if (typeof j.velocity === "number") joint.velocity = j.velocity;
		if (j.mimic) joint.mimic = j.mimic;
		if (typeof j.mimicMultiplier === "number") joint.mimicMultiplier = j.mimicMultiplier;
		if (typeof j.mimicOffset === "number") joint.mimicOffset = j.mimicOffset;

		entities.push({
			id: j.id,
			components: {
				"rig.meta.named": { name, stableId: j.id },
				"rig.sim.joint": joint,
			},
		});
	}

	return {
		rig: RIG,
		document: { title },
		entities,
	};
}

const { input, output } = parseArgs(process.argv);
const raw = fs.readFileSync(input, "utf8");
let mates;
try {
	mates = JSON.parse(raw);
} catch (e) {
	die(`invalid JSON: ${e.message}`);
}

const doc = emit(mates);
const text = `${JSON.stringify(doc, null, 2)}\n`;
if (output) {
	fs.mkdirSync(path.dirname(path.resolve(output)), { recursive: true });
	fs.writeFileSync(output, text, "utf8");
	console.log(`wrote ${output} (${doc.entities.length} entities)`);
} else {
	process.stdout.write(text);
}
