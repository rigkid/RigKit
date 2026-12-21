# example-joints

Open a Rig document that has `rig.sim.joint` entities and drag its axes in realtime. Joints are plain data (`CSimJoint`), so the axis is just a `Position` float in the Properties panel.

```bash
cmake -S examples/example-joints -B examples/example-joints/build
cmake --build examples/example-joints/build --target example-joints
examples/example-joints/build/bin/example-joints --rig=path/to/machine.rig
```

With no `--rig`, it opens `data/gantry.rig`: a base, a gantry (`y_axis`), a carriage (`x_axis`), a spindle (`z_axis`), and a hinged lid (`lid_hinge`). Select a joint in the hierarchy and drag `Position`. Limits clamp it. Mouse: drag orbits, Shift or middle drag pans, wheel dollies.

## What it wires

| Need | Owner |
|------|--------|
| Open `.rig` / `.rigz`, resolve `asset_ref` paths | **rigProject** |
| `rig.sim.joint` codec, `SJointKinematics` | **rigPhysics** |
| `CSimJoint`, `CRigidbody` | **rigSimComponent** |
| Rigid-to-rigid joints (Slider / Hinge) | **rigJolt** |
| `CAssetRef` model files to child meshes | **rigAssimp** `resolveModelRefs` |
| Draw, Properties, hierarchy | **rigRender3D**, **rigImGui** |

A joint is solved by Jolt only when both bodies carry `rig.sim.rigidbody` and `rig.sim.collider` and one is `dynamic`. Otherwise it is kinematic: `position` moves body `a`'s local `CTransform`. So a document of `static` / `kinematic` bodies (`data/gantry.rig`, and the OXMAN CNC from `tools/sw-mates-to-rig`) is a drag-the-axis machine, and `data/pendulum.rig` (a `dynamic` bar and block) is simulated.

## Smoke

`example-joints --smoke` opens `data/gantry.rig` headless and checks that each body got meshes, a slider and a hinge land where `position` says, limits clamp, and the kinematic bodies stay put while Jolt steps. It then opens `data/pendulum.rig`, steps 3 seconds, and checks the dynamic bar swings down to its hinge limit and the block stops at its slider travel end.

## Limits

No distance, spring, or ball joints. No picking a mesh to drag it, no drag chains. Only `sphere` and `box` colliders. Opening a second document replaces the first.

## Pi and rebuild

Pi risk: low for the kinematic path, moderate for Jolt constraints. First configure compiles Jolt (Assimp comes from the system when present).
