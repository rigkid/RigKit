# example-balloonParticles

A grid floor. Hold the left mouse button still to spawn translucent 3D balloons with
hanging ropes at **Spawn Rate** on the world entity. A short click also
spawns one. Each balloon plays a soft pop from `data/audio/balloon.wav`,
pitched a little differently. Release stops spawning. Left-drag orbits.

## What you see

A dark bed and a construction grid. Over the bed the mouse pointer is a yellow
crosshair, centered on the hotspot. Orbit with left-drag, pan with middle-drag
or Shift+left-drag or Ctrl+left-drag, and zoom with the wheel. Hold the left
mouse button still to spawn balloons at the mouse plane; a drag past a few
pixels orbits instead.
The balloon floats; the rope swings with Verlet distance constraints and
bounces off the floor and other balloons.

Host windows stay up (Log, Windows, Properties, Entities, Scene, Layers).
Select `balloon-world` for Spawn Rate, or `balloon-camera` for the orbit.

## Build

```bash
cmake -S examples/example-balloonParticles -B examples/example-balloonParticles/build
cmake --build examples/example-balloonParticles/build --target example-balloonParticles
./examples/example-balloonParticles/build/bin/example-balloonParticles
./examples/example-balloonParticles/build/bin/example-balloonParticles --smoke
```

`--smoke` is headless. It checks the grid, orbit camera, a spawned balloon and
rope, a short float step, and that the wav loads.

## Packs

Host basics plus **rigRender3D**, **rigSimComponent**, and **rigAudio**. Rope
and balloon motion stay in this example (Verlet). Keep this folder on its own
tree; do not fold it into a root mega-build.

Pi floor: GLES present, one grid, and a capped balloon count. No Assimp, Jolt,
or Python.
