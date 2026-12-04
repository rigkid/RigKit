# RigKit Style Guide

One style reference for the RigKit host and every in-org pack. Packs link here instead of repeating these instructions.

## Automatic formatting

| Mechanism | Role |
|-----------|------|
| `.clang-format` | Canonical C++ style (LLVM base, **tabs** width 4, C++20, 100-col, `SortIncludes`) |
| `.editorconfig` | Tabs, UTF-8, LF, trim trailing whitespace, one trailing newline at EOF |
| `./tools/format.sh` | Format first-party C/C++ (never `third_party/` or `build/`) |
| Pre-commit hook | Formats staged C/C++ and ensures trailing newline at EOF |
| CI (`style` job) | `clang-format --dry-run --Werror` on first-party files |

```bash
# Format first-party sources (on Windows, run from Git Bash)
./tools/format.sh

# Install pre-commit hooks (once per clone)
./tools/install-hooks.sh
```

From the RigKit host checkout, `./tools/format.sh` formats `src/`, `examples/`, and `tools/` (never `packs/` or `third_party/`). `./tools/install-hooks.sh` installs the host hook and copies the pack hook into every `packs/<name>` git checkout.

Inside a pack checkout, run `./tools/format.sh` and `./tools/install-hooks.sh` from the pack root. Never format `third_party/`.

## Put `clang-format` on PATH

Pre-commit hooks look for `clang-format` on `PATH` and warn, without formatting, when it is missing. Confirm with `clang-format --version` in the same shell you use for `git commit`.

| OS | Install |
|----|---------|
| **Windows** | Install [LLVM](https://github.com/llvm/llvm-project/releases) and enable **Add LLVM to the system PATH**, or run `winget install LLVM.LLVM`. Visual Studio C++ Clang tools also work (`VC\Tools\Llvm\x64\bin` on PATH). Open a new shell after changing PATH. |
| **macOS** | `brew install clang-format` |
| **Linux** | `sudo apt install clang-format` (or your distro package) |

## Editor setup

Editor folders (`.vscode/`, `.idea/`, ...) are gitignored. `.editorconfig` covers tabs, LF, and trailing newline in most editors; `tools/format.sh` and the pre-commit hook are the enforcement.

VS Code optional `.vscode/settings.json` snippet (with `ms-vscode.cpptools`, `ms-vscode.cmake-tools`, and `EditorConfig.EditorConfig`):

```json
{
  "C_Cpp.formatting": "clangFormat",
  "C_Cpp.clang_format_style": "file",
  "[cpp]": { "editor.defaultFormatter": "ms-vscode.cpptools", "editor.formatOnSave": true },
  "[c]": { "editor.defaultFormatter": "ms-vscode.cpptools", "editor.formatOnSave": true },
  "[h]": { "editor.defaultFormatter": "ms-vscode.cpptools", "editor.formatOnSave": true }
}
```

## Code and docs rules

- **Headers:** `#pragma once` only (no include guards). Keep non-trivial method bodies in `.cpp`, not headers.
- **Indentation:** tabs, width 4 (never spaces for indent).
- **EOF:** one trailing newline at EOF (no stacked empty lines).
- **Language:** C++20; prefer explicit casts for narrowing and enums.
- **Includes:** `clang-format` `SortIncludes` only ([includes.md](includes.md)). Do not auto-strip; headers include what they use.
- **Naming:** host interfaces `I*` live in RigKit `src/`; managers `M*`; files match type names. Capability units are **packs** (one camelCase id: folder = `pack.json` `"name"` = CMake target). New examples use the `example-` prefix.
- **DRY and instanced:** one function owns one behavior. Live scene, document, graph, and selection state belong on ECS entities and components, not process statics.
- **UI boundary:** no Dear ImGui includes or `ImGui::*` in `src/`. Author number fields in `rigImGui` panels use `DragFloatExpr` / `DragIntExpr` / `DragDoubleExpr` / `DragFloatNExpr` (`ImGuiExpr.h`).
- **UI text and Markdown:** no emoji in UI or comments (IconFont icons are fine in `rigImGui`). No unicode arrows in Markdown (write "to", "then", or ">" for menus).
- **Public API docs:** Doxygen tags (`@brief`, `@param`, `@return`, `@details`) on cross-boundary types and functions. Plain English, usage first, clear limits, next-year voice ([rigkit-comments](../skills/rigkit-comments/SKILL.md)).
