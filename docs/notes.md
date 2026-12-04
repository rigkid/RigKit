# Notes

Running list of observations: bad or duplicate code, and code that does not
line up with the vision. This is not a plan and not a task list. Actionable
near-term work lives in [TODO.md](TODO.md) or a `plan_*.md` file.

Add an entry when you find something outside the change you are making. Do not
fix unrelated entries in passing. Remove an entry when it is fixed or promoted
into TODO / a plan.

## Pixel (deferred seams)

Not blocking Pi verify (see TODO). Own changes later:

- `PixelDoc.h` still includes `VideoHub.h` publicly (`rigVideo` stays a core
  link of **rigPixelPlotter**).
- `rigSvg` / `rigVectorEditor` stay core deps of **rigPixelPlotterUi**
  (`RIGKIT_HAS_RIGSVG` / `RIGKIT_HAS_RIGVECTOR` not split out).
- Feeder `fillRegion` / `paintSbr` undo is POD snapshot only (structure, not
  those pixels). Fix in the pack or stop offering undo there.
- Optional: brush / undo perf numbers at 320x240 and 1920x1080 after Pi.

## Standing rules (not tasks)

- New teaching examples belong on **code** packs. Historical UI demos inside
  data packs (`rigComponent`, `rigShowComponent`, …) may stay.
- Host `CEvent` carries a `std::any` payload — known impurity. Do not widen
  it; new components stay plain data.
- `CPathGpuCache` is a dirty / bake-stats flag only (GPU lives in
  `BedPathGpuPresenter`). Rename when next touching that code if the name
  still misleads.
- Layout / story serializers stash pending Contract refs in a process-static
  vector. Fine for one host; instance-owned state belongs on the registry if
  two hosts share a process.
- Pack examples should prefer packs already in the host tree over
  unauthenticated FetchContent of private remotes (e.g. **rigAudio**).
- `RIGKIT_CI_TOKEN`: private pack CI needs a repo secret on GitHub Free (org
  secrets do not reach private repos). Verify when a pack job fails at the
  token gate.
- Nested CPM for **rigProjectComponent** still needs that token when a job
  does not check out the submodule.
- **rigImGui** clang-format CI is a separate mega-pass; do not mix into
  feature work.
- Rebuild `packs/rigManifold/examples/cad` when next shipping CAD and note the
  next real error (Mui drift is already cleared).
