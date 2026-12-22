# SolidWorks mates to RigWorks (today)

Emit a valid Rig document (`.rig`) from a small **mates JSON** plus optional mesh sidecars. No SolidWorks importer in RigWorks yet — this is the bridge.

## Today (30 minutes)

1. **Zero pose** the assembly in SolidWorks (every mate at its 0 / rest).
2. **Export meshes** (pick one):
   - Prefer: File > Save As > **GLB** (XR exporter). Keep parts as separate nodes; do not merge.
   - Or: export each moving body as its own `.glb` / `.obj` named like the mate `id`s below.
3. **Write `mates.json`** (copy `example/mates.json`). One row per body, one row per joint.
4. **Emit**:

```bash
node tools/sw-mates-to-rig/emit.mjs path/to/mates.json -o path/to/assembly.rig
```

5. **Package meshes** (optional `.rigz` layout):

```
assembly.rig
data/
  meshes/base.glb
  meshes/arm.glb
```

Each body's `mesh` becomes `rig.media.asset_ref` on that entity. Paths are relative to `data/` (`meshes/arm.glb`).

6. **Validate**:

```bash
cd docs/contract/RigWorks
npm run setup
node tools/rig-validate/cli.js --strict path/to/assembly.rig
```

## Mate map

| SolidWorks | `mates.json` joint `kind` |
|------------|---------------------------|
| Concentric + coincident (1 DOF spin) | `hinge` |
| Distance / slot along an axis | `slider` |
| Fully locked | `fixed` |
| Ball / spherical | `ball` |

`axis` is in the parent body's local space (same bargain as `rig.sim.joint`). Limits are degrees for `hinge`, scene units for `slider`.

## Body types

The root body and any body with `"fixed": true` are written `static`. Every other body is `kinematic`: the joints move it, which is what a machine you drag needs. Set `"dynamics": true` at the top of `mates.json` (or `"bodyType"` on one body) to write `dynamic` instead, so a physics host simulates it (add `mass`, and a `rig.sim.collider` or the body has nothing to collide with).

## RigKit present (meshes only today)

RigKit reads `rig.sim.joint` (`fixed` / `hinge` / `slider`) as `CSimJoint`. Open the document with `example-joints --rig=<file>`, select a joint in the hierarchy, and drag `Position` in Properties. The `.rig` is the portable source of truth.

## Not this tool

- Reading `.sldasm` / the SW COM API (add later).
- Inferring joints from raw coincident/parallel mate soup (hand-collapse to hinge/slider first).
- Baking triangle arrays into the JSON (keep meshes as files).
