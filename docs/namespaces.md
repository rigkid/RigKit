# Namespaces

Two roots. `rig` is the artist surface. `rigkit` is everything else. [Gate K](../tools/check_namespaces.py) in `tools/check-invariants.sh` enforces it for host `src/` and every `packs/*/src/`.

| Root | Holds | Shape |
|------|-------|-------|
| `rig` | Artist helpers that write POD or call an existing present path (`makeRect`, `setFill`, `circle`, `makePage`, `orbitFrame`, ...) | Flat. No sub-namespaces. Short on purpose, safe to `using namespace rig;` |
| `rigkit` | The host and every pack: `IApp`, managers, renderers, `IMui` fulfillments, codecs, systems, IO | One sub-namespace per domain |
| `rigkit::ecs` | POD components and ECS systems (`CTransform`, `CMesh`, `SEvent`, ...) | Host `src/ecs/` and data packs such as **rigComponent**. One namespace for both; the pack boundary is data vs code (`rigComponent` / `rigSystems`), not a second C++ namespace. |

Portable field layouts shared across hosts live in [Rig schemas](https://github.com/rigkid/RigWorks/tree/main/schemas) (zero code), not in a namespace.

## Rules

1. **`rig::` is flat.** New artist helpers go in `rig::` as free functions. Nothing else goes in `rig::`: a pack's types, codecs, and systems are not an artist surface, so `rig::node`, `rig::rendering`, `rig::onnx` do not exist. The one exception is the plain parameter or result struct, enum, or callback alias of a `rig::` helper (`rig::PageLayout`, `rig::PageNavInput`, `rig::OrbitNavState`, `rig::SketchEntityHook`): the helper cannot be called without it. A window, panel, system, or codec class never goes in `rig::`; it is `rigkit::<domain>` (`rigkit::PagesWindow`).
2. **Everything else is `rigkit::<domain>`.** `rigkit::plot`, `rigkit::pixel`, `rigkit::audio`, `rigkit::node`, `rigkit::rendering`. Name the domain, not the pack: `rigkit::obj`, never `rigkit::rigObj`. Several packs of one domain share the domain namespace (`rigPixelComponent`, `rigPixel`, `rigImage` all contribute to `rigkit::pixel`).
3. **One root per name.** A domain name never appears under both `rig` and `rigkit`.
4. **Internals are `detail`.** `rigkit::<domain>::detail` and nothing else (no `*_detail`, no `*Internal`). File-local helpers use an unnamed namespace.
5. **Casing.** lowercase or camelCase (`meshEdit`, `pathEdit`). No PascalCase, no snake_case.
6. **No global namespaces** in host `src/` or pack `src/`. Third-party extension namespaces (`spdlog::sinks`) and vendored code (`rosic`) are the only exceptions.
7. **Pack entry classes are classes, not namespaces.** `rigkit::rigImGui`, `rigkit::rigOsc` are the `IPack` types that apps register. They keep the pack id; the namespace for the same code is the domain.
8. **Spelling.** Declare nested (`namespace rigkit { namespace plot {`). Close with `} // namespace plot`.
9. **Apps and examples** may use one app-local namespace (`stage`, `party`). They never use `rig` or `rigkit` for app code. Forward declarations of host types (`namespace rigkit { class Mui; }`) are fine; the app class itself is global or in the app namespace.

New sub-namespace: pick the domain name, check [packs_catalog.md](packs_catalog.md) for an existing one first, and add it here if it is a new domain.

## Example

```cpp
namespace rigkit {
namespace ecs {
struct CTransform { /* ... */ };
void SShapeRendering(/* ... */);
} // namespace ecs
} // namespace rigkit

namespace rigkit {
namespace rendering {
class ShaderLibrary { /* ... */ };
} // namespace rendering
} // namespace rigkit

namespace rig {
auto makeRect(/* ... */);
} // namespace rig
```

Where a type goes: components and systems in `rigkit::ecs`, everything else in `rigkit::<domain>`, artist helper in `rig`.

## Doxygen

`@ref` to a namespace-scope free function needs the full qualified name, for example `@ref rigkit::plot::climbRoundedPoints` ([rigkit-comments](../skills/rigkit-comments/SKILL.md)).
