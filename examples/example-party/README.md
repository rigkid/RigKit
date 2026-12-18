# example-party

A third-person party floor. The scene is black, the walker is yours, and Windows > Models spawns more pieces onto the 3D cursor.

## What you see

A dark floor, the walker, three wrapped presents, two pull-string poppers, and a yellow 3D cursor. Host windows stay up (Log, Windows, Properties, Entities, Scene, Layers). Pack windows stay up too: Mesh Edit and Texture Paint from **rigMeshEdit**.

Player 1 walks with WASD or the arrow keys. Left Shift sprints. Hold RMB and drag to look. Click the floor or a mesh to place the 3D cursor. Drag a popper body or its hanging wire downward; past the pull threshold the wire snaps, confetti bursts, and `data/audio/popper.wav` plays.

Windows > Models lists the built-in presents, a popper, and Walker. A spawned walker uses IJKL, U and O to turn, and Right Shift to sprint. Load model reads OBJ and the other mesh formats **rigAssimp** can read. Spawned pieces land on the 3D cursor. The follow camera stays on the first walker.

## Build

```bash
cmake -S examples/example-party -B examples/example-party/build
cmake --build examples/example-party/build --target example-party
./examples/example-party/build/bin/example-party
./examples/example-party/build/bin/example-party --smoke
```

`--smoke` is headless. It checks the walker, camera, cursor, presents, poppers, a programmatic pop, a spawn at the cursor, a second walker, and that the wav loads.

## Packs

Host basics plus the 3D, mesh, particle, and audio packs this scene uses. First configure compiles Assimp. Keep this example on its own tree; do not fold it into a root mega-build.

Pi floor: GLES present, a handful of meshes, two small emitters. Assimp is the heavy leaf for extra mesh formats; OBJ still loads through **rigObj** if Assimp cannot read the file.

