# RigKit docs

Index for browsing this folder on GitHub. Start with [authoring](authoring.md) if you write apps; [contract/](contract/README.md) if you need the rules; [packs_catalog.md](packs_catalog.md) if you need a pack.

Root overview: [../README.md](../README.md). Agent playbook: [../AGENTS.md](../AGENTS.md).

## Start here

| Doc | Purpose |
|-----|---------|
| [authoring.md](authoring.md) | How artists code RigKit - `setup` / `update` / `draw`, creators, POD |
| [build_instructions.md](build_instructions.md) | CMake, examples, ANGLE, Pi notes |
| [mobile-vr-sdks.md](mobile-vr-sdks.md) | Download / install Vulkan, OpenXR, ARCore, ARKit, SDL3, NDK, Brush splat trainer |
| [nodes.md](nodes.md) | Node graphs - editor + catalog (artist guide) |
| [style.md](style.md) | Formatting, clang-format, hooks, and code style (host + packs) |
| [contributing.md](contributing.md) | Workflow, API changes, smoke, PRs, how to contribute |
| [gate-driven-development.md](gate-driven-development.md) | Gate-Driven Development field guide (fun read + code) |
| [notes.md](notes.md) | Running list of deferred issues and out-of-vision code |

## Contract + Host

Portable Rig rules (with RigKit notes). Full intro: [contract/README.md](contract/README.md).

| Doc | Purpose |
|-----|---------|
| [contract/commandments.md](contract/commandments.md) | Ten Commandments - constitution |
| [contract/sude-loop.md](contract/sude-loop.md) | Setup / Update / Draw / Exit |
| [contract/rigkit.md](contract/rigkit.md) | ECS conventions + ESP32 subset |
| [contract/ui.md](contract/ui.md) | UI companion + `IMui` |
| [contract/distribution.md](contract/distribution.md) | Default ship set; Rig + UI on author path |
| [contract/port-map.md](contract/port-map.md) | Rig schema / RigKit pack map |
| [contract/pi-host.md](contract/pi-host.md) | Raspberry Pi as minimum full host |

## Packs

| Doc | Purpose |
|-----|---------|
| [packs_catalog.md](packs_catalog.md) | Known and planned packs |
| [packs.md](packs.md) | What a pack is; layout and naming |
| [packs_using.md](packs_using.md) | Using ECS packs from apps and other packs |
| [../packs/README.md](../packs/README.md) | pinning, examples, CI, scaffold |
| [TODO.md](TODO.md) | Working list: plan index + non-plan backlog |

## Plans

Long-form living checklists. Progress summary: [TODO.md](TODO.md).

| Doc | Purpose |
|-----|---------|
| [plan_pack_public.md](plan_pack_public.md) | Pack public graduation waves |
| [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md) | `rigRendering` / `rigGL` seam, `RasterIO` to `rigImage`, `rigBlend2D` present, and `rigAudioBus` reorg |
| [plan_shaders.md](plan_shaders.md) | Separate `.glsl` pack shaders, `ShaderLibrary` hot reload, Pi GLES2 ISF/LEDshows, and multi-folder libraries |
| [plan_pbr_ibl.md](plan_pbr_ibl.md) | PBR + Split-Sum IBL, HDR post-processing, 3D `rigRendering`/`rigGL` extensions, and glTF/Blender material fidelity |
| [plan_god_files.md](plan_god_files.md) | Full-workspace God-file audit, `*Ui` boundary fixes, and phased TU splits |

Boundary policy: [packs_using.md](packs_using.md). Near-term tasks:
[TODO.md](TODO.md). Observations: [notes.md](notes.md).

## Apps and examples

| Doc | Purpose |
|-----|---------|
| [apps.md](apps.md) | Examples directory |
| [apps_creating.md](apps_creating.md) | Creating an example or app |
| [../examples/](../examples/) | In-tree sample apps |
| [../templates/app/](../templates/app/) | App template for product hosts |

## Host internals

| Doc | Purpose |
|-----|---------|
| [managers.md](managers.md) | Core managers (`MEcs`, Canvas, ...) |
| [settings.md](settings.md) | Settings and preferences |
| [includes.md](includes.md) | Includes and umbrella headers |
| [namespaces.md](namespaces.md) | Namespaces |
| [api/mainpage.md](api/mainpage.md) | Doxygen main page source - build with `cmake --build build --target docs` |
| [../site/](../site/) | GitHub Pages landing ([rigkid.github.io/rigkit](https://rigkid.github.io/rigkit/); API under `/api/`) |

## Elsewhere

| Path | Purpose |
|------|---------|
| [../AGENTS.md](../AGENTS.md) | Agent / contributor playbook |
| [../CONTRIBUTORS.md](../CONTRIBUTORS.md) | People this host stands on |
| [../skills/](../skills/) | Task skills (data, build, contract, ...) |
| [../packs/](../packs/) | In-org pack checkouts |
| [RigWorks](https://github.com/rigkid/RigWorks) | Portable framework (SUDE + ECS + schemas) |
