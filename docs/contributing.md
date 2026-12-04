# Contributing

## Automatic formatting

Full formatting, `clang-format` install, editor setup, and hook instructions live in [style.md](style.md).

```bash
# Format everything first-party (on Windows, run from Git Bash)
./tools/format.sh

# Install pre-commit (once per clone - host + every packs/<name> git checkout)
./tools/install-hooks.sh
```

Do **not** run the host formatter on `third_party/` or `packs/`. Each pack formats its own first-party sources (`packs/<name>/tools/format.sh`, or the pack pre-commit hook). Never format pack `third_party/`.

## Style rules

See [style.md](style.md) for the full code and documentation style guide (shared by the host and all packs). Key host invariants:

- **Headers:** `#pragma once` only; tabs width 4; one trailing newline at EOF; C++20; `SortIncludes` ([includes.md](includes.md)).
- **Naming:** host interfaces `I*` live in RigKit `src/` (`IApp`, `IMui`); managers `M*` (`MEcs`, `MWindow`); pack panel bases are plain types (`ImGuiPanel`), not fake host `I*`. Files match type names.
- **DRY:** one function owns one behavior; do not copy-paste drawers or spawn paths between files.
- **Instanced:** scene / document / graph / selection state lives on ECS entities and components — no process-wide static for live scene data. Host user prefs may sit on `MSettings` (session chrome).
- **ECS:** core components live in `src/ecs/components/`; packs may define their own.
- **Data over hardcoding:** prefer config / properties where it keeps Canvas flexible.
- **UI:** no Dear ImGui includes in `src/` - see [contract/ui.md](contract/ui.md). Complete Contract = SUDE-ECS-UI.
- **UI text:** no emoji in UI or comments; rigImGui may use IconFont icons.
- **Author number fields:** use `rigkit::DragFloatExpr` / `DragIntExpr` / `DragDoubleExpr` / `DragFloatNExpr` from **rigImGui** (`ImGuiExpr.h`), not raw `ImGui::DragFloat` / `InputFloat`. Click-to-type runs expressions (`297*2`, `*2`, `x+10`). Do not hook Dear ImGui and do not add a separate expression pack. Chrome / preview sliders may keep stock ImGui widgets.

## API changes

Public first-party APIs (`src/` headers, pack entry headers, `IApp` / `IMui` / `IPack`) have **one current name**. When a name or signature moves, switch callers in the same change. Product apps update with the host — same deal as Dear ImGui: keep your copy current; do not keep a second forever path so old call sites compile.

- Do not leave “prefer X in new code” aliases, behavior forks, or compat shims in the main API.
- A thin obsolete redirect is allowed only until the next host MAJOR, then it is deleted. It does not sit beside the real function as a peer.
- Record the old symbol and the replacement in [versioning.md](versioning.md) History and bump SemVer ([versioning.md](versioning.md) table).
- In-tree sweep: [rigkit-build API change sweep](../skills/rigkit-build/SKILL.md#api-change-sweep). Out-of-tree apps are not gated here — list the call sites you cannot reach.
- `third_party/` and pack-vendored trees are not first-party. Do not modernize them to satisfy this rule.

## Headless contract smoke

CI runs a doctest + CTest lane (`tools/contract_smoke`) that guards core + spine packs (data registration, `GetProperties`, systems boundary, header purity). No window / UI.

```bash
cmake -S . -B build -DRIGKIT_BUILD_CONTRACT_SMOKE=ON
cmake --build build --target contract_smoke
ctest --test-dir build --output-on-failure -R contract_smoke
```

Details: [tools/contract_smoke/README.md](../tools/contract_smoke/README.md).

## Versioning

Host SemVer is [`cmake/VERSION`](../cmake/VERSION). Bump rules and History: [versioning.md](versioning.md). App and pack versions stay in `app.json` / `pack.json`. Product apps that freeze pack `ref`s use [`tools/rigpack.py`](../tools/rigpack.py) `update --pin` then `check --pinned`; examples keep `"ref": "main"` and `update --latest --sync`. Pack bump and tag rules live under [versioning.md](versioning.md#pack-versions). The Contract number is [`contract/RigWorks/VERSION`](contract/RigWorks/VERSION).

## Pull requests

1. Fork / branch, keep changes focused.
2. Format with `tools/format.*` or rely on format-on-save + pre-commit.
3. **Run CI locally before commit / push** - `tools/check-invariants`, style dry-run, `contract_smoke`, and the examples (or pack example) you touched. See [rigkit-build](../skills/rigkit-build/SKILL.md#local-ci-before-commit-required). Do not rely on GitHub CI to catch build breaks.
4. Use the PR template checklist (Ten Commandments + Pi / rebuild-cost callouts).
5. Document public APIs with Doxygen tags (`@brief`, ...) - see [rigkit-comments](../skills/rigkit-comments/SKILL.md). Generate HTML with `cmake --build build --target docs` ([build_instructions.md](build_instructions.md)). Published: [https://rigkid.github.io/rigkit/api/](https://rigkid.github.io/rigkit/api/) (host API), [https://rigkid.github.io/rigkit/](https://rigkid.github.io/rigkit/) (landing), and `https://rigkid.github.io/<pack>/` (each pack). See [packs/README.md](../packs/README.md#api-docs--github-pages).
6. Open a PR against `main` (agents: [`skills/rigkit-build`](../skills/rigkit-build/SKILL.md#pull-requests) - `gh pr create`, fill the PR template, return the URL).

## GitHub Actions (private pack remotes)

The host and the basics (`rigComponent`, `rigSystems`, `rigProject`, `rigImGui`) are public; most optional packs are private. Default `GITHUB_TOKEN` cannot clone a sibling private repo, so any job that pulls one - `examples/oscHost`, `examples/glEditor`, `angle-gles`, pack example CI - needs an Actions secret:

1. Create a fine-grained PAT with **Contents: Read** on `rigkid/RigKit` and the in-org pack remotes (basics + any packs CI builds via CPM).
2. Set `RIGKIT_CI_TOKEN` as an org secret with visibility **All repositories**, or as a per-repo secret.
3. Workflows pass that token to `actions/checkout` for basic submodules, and rewrite `github.com` URLs so CPM can clone optional packs.

Two visibility traps. `gh secret set --org` defaults to *private repositories only*, which skips public repos such as `rigkid/RigKit` - pass `--visibility all`. And on **GitHub Free**, [org secrets are never delivered to private repos](https://docs.github.com/actions/security-guides/using-secrets-in-github-actions); they arrive as an empty string with no warning, so each private pack repo needs its own repo secret until the org is on Team.

Without the secret, workflows warn and continue. Jobs that only touch public remotes still pass; jobs that reach a private pack fail at clone with `Repository not found`.

## AI collaboration

**We invite AI collaboration.** Agents and humans share one playbook - the Ten Commandments, the same gates, no special track.

- **[contract/commandments.md](contract/commandments.md)** - constitution (start here).
- **[AGENTS.md](../AGENTS.md)** - commandments + commentary (**NO CODE JUST DATA**, **Pi floor**, **fast rebuilds**, **author friendliness**).
- **[`tools/check-invariants`](../tools/check-invariants.sh)** - machine gates for ImGui-in-`src/`, data/code pack shape, pack `pack.json` SemVer, banned vocabulary, archaeology phrasing.
- **[`tools/check-docs`](../tools/check-docs.sh)** - empty Doxygen warning log, and every documented namespace-scope function or enum present in the generated XML. Run it after `cmake --build build --target docs`. Pack Pages runs the same check. A warning means text is missing from the HTML. A missing symbol means a documented free function was dropped.
- **`.cursor/rules/rigkit-core.mdc`** - Cursor's always-on hard-invariants reminder. Gitignored (local, not repo content) - see [AGENTS.md#tool-specific-folders-are-local-not-shared](../AGENTS.md#tool-specific-folders-are-local-not-shared).
- **[authoring.md](authoring.md)** - how users should code (helpers / creators, not manager ceremony).
- Iterate with `cmake -S examples/<name> -B examples/<name>/build` - see [build_instructions.md](build_instructions.md).
- **[skills/](../skills/)** - task skills (`rigkit-data`, `rigkit-contract`, `rigkit-build`, `rigkit-minimal`); tool-specific auto-discovery folders (`.cursor/skills/`, `.claude/skills/`) are local pointers, not tracked - see [AGENTS.md#tool-specific-folders-are-local-not-shared](../AGENTS.md#tool-specific-folders-are-local-not-shared).
- Packs: **rigComponent** (data) / **rigSystems** (code) / **rigProject** - see [packs_using.md](packs_using.md).

Contract docs remain the source of truth under [contract/](contract/README.md).

## Credits

People this host stands on: [CONTRIBUTORS.md](../CONTRIBUTORS.md). 
Add the person/peaple there when you vendor or fetch a library into this repo.
