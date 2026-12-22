# AI lanes - vision, local LLM, image generation

Three separate seams for AI work. Do not unify them behind one host `I*` or one pack. Do not reuse [`rig.ai.*`](RigWorks/schemas/ai/behavior.md) (behavior tree / policy - robot grammar). Portable fields live on `rig.vision.*` and `rig.llm.*` in [RigWorks](https://github.com/rigkid/RigWorks). Image generation requests are plain structs on the **rigGenImage** trunk until a portable schema exists. Fulfillment lives in RigKit packs.

| Lane | Data | Trunk (headless CODE) | Leaves | Chrome |
|------|------|-----------------------|--------|--------|
| A Vision | **rigVisionComponent** | none yet | **rigHailo** (Pi hardware verify pending), **rigOnnx** (CPU ONNX Runtime leaf) | none |
| B Local LLM | **rigLlmComponent** | **rigLlm** (`ILlmBackend`) | **rigLlama**, **rigColibri**, **rigHailoGenAI** (planned) | **rigLlmUi** |
| C Image generation | plain `GenImageRequest` | **rigGenImage** (`IGenImageBackend`) | built-in Hugging Face backend, **rigStableDiffusion** | **rigPixelUi** Generate panel |

What every lane shares (platform rules, below): a per-user [model store](#shared-model-store), pinned prebuilt runtimes run out of process, and the actual-backend status contract. Nothing in `src/` knows about AI. For practical configuration, **File > Preferences > AI**, and `HF_TOKEN` setup, see [docs/ai-setup.md](../ai-setup.md).

GPU is a **backend axis inside each lane**, never a third lane and never a host seam. Present (GLES2 on Pi, OpenGL on desktop) stays separate from compute: no GLES-to-Hailo or GLES-to-Vulkan zero-copy is promised. Frames move CPU-side until a leaf proves otherwise.

```mermaid
flowchart TB
  subgraph data [POD data]
    VisionPOD["rigVisionComponent\nrig.vision.* authored request + .rig codecs"]
    ShowPOD["rigShowComponent\nCPictureAnalysis color/temp"]
    LlmPrefs["rigLlmComponent\nrig.llm.model / session"]
  end
  subgraph visionBackends [Vision backends]
    Hailo["rigHailo leaf\nHEF on AI HAT+ / HAT+ 2"]
    Onnx["rigOnnx leaf\n.onnx via ONNX Runtime\ndesktop CPU/GPU + Pi CPU"]
  end
  subgraph llmBackends [LLM backends]
    Colibri["rigColibri leaf\nGGUF OpenAI HTTP, desktop"]
    HailoGenAi["rigHailoGenAI leaf later\nhailo-ollama REST on Pi 10H"]
    FutureLlm["third LLM engine\nthen optional ILlmBackend on pack"]
  end
  VisionPOD --> Hailo
  VisionPOD --> Onnx
  ShowPOD -.->|"not NPU"| VisionPOD
  LlmPrefs --> Colibri
  LlmPrefs --> HailoGenAi
  Colibri -.-> FutureLlm
  HailoGenAi -.-> FutureLlm
  Host["RigKit src/ I*"] -.->|"no AI seam"| VisionPOD
```

## Floor board

**Primary:** Raspberry Pi **5** + **AI HAT+ 2** (Hailo-10H, 40 TOPS INT4, 8 GB on-board RAM). Package `hailo-h10-all`, HailoRT 5.x, DFC v5. One 10H device can serve both lanes (vision comparable to the 26-TOPS HAT+, plus LLMs/VLMs from on-board RAM), but the lanes stay separate: different model artifacts, POD, runtimes, and failure states. Shared device means shared budget - vision and LLM contexts contend for the same NPU cores and 8 GB; no concurrent-use guarantee.

**Legacy vision-only:** original **AI HAT+** (Hailo-8L 13 TOPS or Hailo-8 26 TOPS), package `hailo-all`. Never runs the LLM lane. The two OS package sets cannot coexist on one image. Verify rows name which HAT they ran on - never just "AI HAT".

See [pi-host.md](pi-host.md).

## Hard rules

- **No AI `I*` in `src/`.** [seams.md](seams.md): host interfaces only when a second fulfillment is real. AI stays packs.
- **No fake stubs.** Docs + reserved POD are fine. UI and fulfillments expose only what runs ([commandments.md](commandments.md) 10).
- **Schema ids:** `rig.vision.*` and `rig.llm.*` only. Never reuse `rig.ai.*`.
- **Actual backend is reported, never assumed.** Every CODE leaf surfaces requested vs actual backend + device name/arch (pack cache / status text). A Vulkan or Hailo request that falls back to CPU shows CPU.
- **Authored vs live split** (same pattern as `CAudioAnalysis` / `CPictureAnalysis`): POD holds the authored request; live device status, frame pixels, point clouds, and segmentation masks stay in the CODE pack cache. Capped result lists a leaf writes back (boxes / keypoints) carry a frame id; masks and frame pixels never enter POD or `.rig`.
- **When a pack trunk `I*` is allowed:** only after a second real fulfillment of that lane exists (same rule as `ISynth` on **rigAudio**). The interface lives on a trunk pack, never in `src/`. Met today for local LLM (`ILlmBackend` on **rigLlm**: **rigLlama** + **rigColibri**) and image generation (`IGenImageBackend` on **rigGenImage**: Hugging Face + **rigStableDiffusion**). Vision has two peer leaves (**rigHailo**, **rigOnnx**) and no trunk `I*` yet - shared `.rig` codecs live on **rigVisionComponent**, not a `rigVision` trunk.

## Lane A - Vision

**Data now:** [rigVisionComponent](../../packs/rigVisionComponent/) - `CVisionDevice`, `CVisionModel` (`detect` / `segment` / `pose` / `depth`), `CVisionDetect`, `CVisionSegment`, `CVisionPose` (`target` `body` / `face` / `hand`), `CVisionDepth` (`scale` `relative` / `metric`; distinct from hardware `rig.sensor.depth`), with optional `roi` (static `rig.geometry.rectangle` or upstream `detect`/`pose` cascade) + `roiMargin` on requests. Speaks `rig.vision.*`. Owns the `rig.vision.*` `.rig` codecs so either peer leaf can round-trip documents without depending on the other. No systems, no ImGui, no Hailo/ONNX/Vulkan/CUDA link.

**Not this lane:** [`CPictureAnalysis`](../../packs/rigShowComponent/src/CPictureAnalysis.h) / `rig.picture.analysis` stays show color/temperature request. It is not NPU detect.

**CODE leaves (peers):**

- [rigHailo](../../packs/rigHailo/) - discovers `.hef` binaries from `rigkit::appPaths::getSharedModelsDir("vision")`, probes PCIe Hailo devices, enforces HEF arch compatibility, runs async `InferModel` inference on HailoRT when installed on Linux/Pi (reporting honest unavailable status when absent), decodes Hailo-NMS detect and YOLOv8-pose outputs, and optionally publishes smoothed skeleton tracks to **rigNodeBus** (`vision.pose`). On-board Pi 5 + AI HAT+ 2 / AI HAT+ verification is pending hardware.
- [rigOnnx](../../packs/rigOnnx/) - pinned prebuilt MIT ONNX Runtime (Windows / Linux x64+arm64 / macOS arm64) over `rigkit::pixel::Raster`. Runs `.onnx` models from the same shared `vision/` store (`Session`, `rasterToNchwRgb`, `FaceMeshRunner`). Zero OpenCV / ImGui. Session thread counts stay in pack prefs; live tensors and landmarks stay in pack cache. No `rig.onnx.*` schema - authored requests stay on `rig.vision.*` + `rig.media.asset_ref`.

### Hailo compatibility

- HEF is arch- and generation-bound. `hailo10h` HEFs (DFC v5; `hailo15h` HEFs also run on 10H - same NN core) do not run on 8/8L. `hailo8` / `hailo8l` HEFs (DFC v3) do not run on 10H. Within Gen 1, a `hailo8` HEF fails on an 8L device; a `hailo8l` HEF runs on both (slower on 8). Primary compile target is `hailo10h`; Gen 1 vision models ship `hailo8l` by default. HailoRT, driver, and firmware versions must match - mismatch reports unavailable with the actual versions.
- Hailo runs compiled, quantized, fixed-shape models only. Custom models compile with the Dataflow Compiler on an x86_64 workstation - never on the Pi and never inside a RigKit build. Pre/post-processing stays CPU in the leaf.
- Neither generation runs desktop GGUF files directly. GenAI models come from the Hailo Gen-AI Model Zoo as compiled packages.
- With no HAT fitted, vision and Pi-LLM leaves report unavailable. The app still runs its Pi GLES show/author floor. AI leaves are opt-in weight, never a floor dependency.

### GPU compatibility - vision

| Host | Backend | Status |
|------|---------|--------|
| Pi 5 + AI HAT+ 2 (10H) | Hailo HEF via **rigHailo** | **Scaffolded - Pi verify pending** |
| Pi 5 + AI HAT+ (8/8L) | Hailo HEF via **rigHailo** | **Scaffolded - Pi verify pending** |
| Desktop / Pi CPU | ONNX Runtime via **rigOnnx** (`.onnx` from the shared `vision/` store) | **Current** |
| Desktop discrete GPU | **rigOnnx** when an ORT GPU build is supplied via `RIGONNX_ORT_ROOT`; otherwise CPU | **Partial** |
| Pi 5 VideoCore VII (V3DV) | Present GPU only (RigKit draws GLES2). Not a vision accelerator here | **Out** until proven within V3DV limits (256 max compute workgroup invocations, 16 KB shared memory, subgroup size 16 - query, never hardcode) |

## Lane B - Local LLM

**Trunk:** **rigLlm** owns the loopback OpenAI client (`LlmHttp`), the chat + tool loop (`LlmChat`), the built-in ECS tools (`LlmEcsTools`), and the `ILlmBackend` registry. It has no Dear ImGui and links no engine. Each leaf registers its backend in `setup()`; the dock is **rigLlmUi**.

**Current desktop leaves:**

- **rigLlama** - the pinned prebuilt `llama-server` from [ggml-org/llama.cpp](https://github.com/ggml-org/llama.cpp), GGUF files from the shared model store, GPU layers and device in prefs. Supports JSON-schema constrained output (`LlmRequest::jsonSchema`). **Pi risk** on CPU (1B-3B Q4 GGUF only).
- **rigColibri** - child `coli`, its own downloaded model folders (`<shared root>/colibri/models`, not the GGUF store), OpenAI tool loop + **rigAcp** `CodeBridge`. **Pi risk** on CPU. Hailo-8/8L does not accelerate Colibri's GGUF engine. On any HAT, Colibri stays its own runtime - it does not become the Hailo GenAI path.

**Planned Pi LLM leaf (not scaffolded):** **rigHailoGenAI** talks to the system `hailo-ollama` server (Hailo Gen-AI Model Zoo, Ollama-compatible REST on loopback) the same way rigColibri talks to `coli serve` - no HailoRT link in RigKit code. Tokenizer, transformer decoder, sampling, and KV cache stay inside Hailo's runtime. Documented limits of that REST API: one simultaneous connection, LLM only (no VLM, no LoRA, no image generation). A direct HailoRT GenAI C++ leaf is the later option if VLM/LoRA/context control is actually needed.

**Recommended small models on Pi 5 + AI HAT+ 2 (8 GB on-module RAM):** pull via `hailo-ollama` (not Colibri). Prefer the 1B / 1.5B zoo entries first; larger packages need headroom when vision also runs on the same 10H.

| Pull id (hailo-ollama) | Params | Notes |
|------------------------|--------|-------|
| `llama3.2:1b` | 1B | Smallest practical; fits 2 GB module with memory optimization |
| `qwen2:1.5b` | 1.5B | General instruct |
| `qwen2.5-instruct:1.5b` | 1.5B | Default chat pick |
| `qwen2.5-coder:1.5b` | 1.5B | Coding |
| `deepseek_r1_distill_qwen:1.5b` | 1.5B | Reasoning distill |
| `qwen3:1.7b` | 1.7B | Newer instruct (zoo version dependent) |

Expect roughly 7-8 tok/s at 1.5B Q4 on the 10H; slower at 3B+. Original AI HAT+ (8/8L) cannot run these. Colibri catalog "small" MoE (`inkling2-mini-iq2`, ~4 GB RAM min) is a desktop/CPU fallback only - not the HAT path.

**Session POD:** **rigLlmComponent** holds `CLlmModel` (`rig.llm.model`) and `CLlmSession` (`rig.llm.session`) - authored model choice and sampling. The second real engine (**rigLlama** next to **rigColibri**) is what promoted them and the `ILlmBackend` trunk seam (on **rigLlm**, not in `src/`). Live process state, ports, transcripts, and the backend actually loaded stay in the CODE packs, never in POD or `.rig`.

**Not this lane:** **rigAgentty** / ACP is agent-protocol UI, not the local GGUF or Hailo GenAI runtime.

### Actual-backend reporting

- **rigColibri:** panel/status must show the backend the engine actually got (Vulkan device name / CUDA / CPU) from `coli status` setup.backend (and gpu name when present), not only the requested pref. Prefs **GPU Devices** / **Backend** are patched into `setup.json` before `coli start` (start has no `--gpu` flag). Colibri degrades GPU to CPU on any failure; the UI must say CPU when that happens.
- **rigHailoGenAI:** report the Hailo device and model the server actually loaded.

### GPU / NPU compatibility - LLM

| Host | LLM backend | Status |
|------|-------------|--------|
| Desktop NVIDIA / AMD / Intel (Vulkan 1.2+ driver) | Colibri Vulkan (release archive is Vulkan-built; `coli setup` enables GPU when found) or CUDA where the toolkit builds for the card | **Current.** Verify actual device in-panel; MoE streaming/RAM/disk cap tok/s well below raw GPU speed |
| Desktop, no usable GPU | Colibri CPU | **Current.** Shown as CPU, never as GPU |
| Pi 5 CPU (aarch64 archive) | Colibri CPU, small catalog fits, low ctx/max_tokens | **Current, Pi risk.** Off lean show installs |
| Pi 5 VideoCore VII via Vulkan | Would need a source `VK=1` Colibri build and V3DV exposing `GL_KHR_shader_subgroup_arithmetic`; prebuilt aarch64 archive is CPU-only; ggml-class shaders commonly exceed V3DV's 256-invocation workgroup cap | **Unverified - out** until a build runs a model on device and tok/s is logged in [pi-host.md](pi-host.md) |
| Pi 5 + AI HAT+ (Hailo-8/8L) | None - Gen 1 Hailo does not run LLM decode | **Never** |
| Pi 5 + AI HAT+ 2 (Hailo-10H) | Hailo Gen-AI Model Zoo via `hailo-ollama` (planned **rigHailoGenAI**); models up to ~6B in the 8 GB on-board RAM; expect roughly 7-8 tok/s at 1.5B Q4, slower at 3B | **Planned primary Pi LLM path** |

CUDA is a Colibri engine choice on desktop NVIDIA only. It never enters RigKit core, the data pack, or Pi builds. Vulkan/CUDA/Hailo SDK links live only inside CODE leaves.

## Lane C - Image generation

**Trunk:** **rigGenImage** owns `GenImageService` (one job at a time, worker thread, cancel, PNG + JSON sidecar) and the `IGenImageBackend` registry. The Hugging Face cloud client is the built-in backend (libcurl is optional: a local-only app builds without it and the backend reports unavailable). No Dear ImGui.

**Leaf:** **rigStableDiffusion** - the pinned prebuilt `sd-cli` from [leejet/stable-diffusion.cpp](https://github.com/leejet/stable-diffusion.cpp) run out of process; weights from `<models root>/diffusion`. Registers its backend on `rigGenImage` in `setup()`. **Pi risk:** CPU diffusion on a Pi is minutes per image and V3DV hits the same compute limits as the LLM Vulkan row; keep it off lean show installs.

**Request:** `GenImageRequest` stays a plain struct (not ECS): prompt, size, steps, `cfgScale`, seed, mode, strength, source / mask PNG, optional `backendId`. Engine-only knobs (VAE, text encoders, sampler, threads, CPU offload) live in that leaf's prefs, not in the request. Promote to a `rig.*` schema only when a document needs to store a request.

**Status:** every backend answers `GenImageBackendStatus` (available, requested vs `actualBackend`, `actualDevice`, `unavailableReason`). The sidecar JSON records the backend that actually ran and the resolved seed.

## Shared model store

One per-user root, not per app: `rigkit::appPaths::getSharedModelsDir(lane)`.

| Lane folder | Contents | Used by |
|-------------|----------|---------|
| `llm/` | `.gguf` | **rigLlama** |
| `diffusion/` | `.gguf`, `.safetensors`, `.ckpt` (+ `vae/`, `clip/` if the model needs them) | **rigStableDiffusion** |
| `vision/` | `.hef`, `.onnx` | **rigHailo** (`.hef`), **rigOnnx** (`.onnx`) |

Root: `RIGKIT_MODELS_DIR` when set (relative resolves against the exe dir), else `%LOCALAPPDATA%/RigKit/models`, `~/Library/Application Support/RigKit/models`, or `$XDG_DATA_HOME|~/.local/share/RigKit/models`. Each leaf lets prefs override its lane folder. **rigColibri** keeps its own `colibri/models` tree because `coli setup` owns that layout. Files stay on disk; **rigAssetLib** may index a lane (ULID, tags, favorites, relink) but is never required to run a model.

## Platform rules (all lanes)

- **Pinned prebuilt runtimes, out of process.** `llama.cpp` and `stable-diffusion.cpp` are never compiled in a RigKit build. The pack's `Fetch*.cmake` downloads one SHA256-verified release archive and the app deploys it to `<exeDir>/data/<pack>/runtime` (same shape as `rigcolibri_deploy`). A runtime crash or VRAM exhaustion fails the job; it cannot take down the Draw loop.
- **Backends are fulfillment, not host seams.** `ILlmBackend` and `IGenImageBackend` live on their trunk packs. A backend with nothing behind it (no runtime, no model) reports unavailable with a reason - it is not a no-op button.
- **ECS tools are small and confirmed.** **rigLlm** ships read-only tools (list entities, inspect an entity) and one write tool (`ecs_set_property`) that always waits for Allow. They go through `PropertyReflection`; nothing reaches around `MEcs`. App-specific tools (for example `generate_image`) are registered by the app.
- **Local first, cloud optional.** Cloud backends (Hugging Face) need an env token and say so; they never become the default because a token exists.

## Tokenizers, transformers, and the surrounding stack

Not new packs. Tokenization and the transformer are **model + runtime internals**. Every runtime we would use already owns them.

| Piece | Owner | RigKit pack? |
|-------|-------|--------------|
| Tokenizer (BPE / SentencePiece, `tokenizer.json`, vocab, merges) | Model artifact + runtime (Hailo GenAI packages; HailoRT GenAI HF `tokenizers`; GGUF vocab for Colibri) | **No.** A `rigTokenizer` would duplicate both and need a Rust/cargo build |
| Chat template / special tokens | Model artifact, applied by the runtime/server | No |
| Transformer decoder, attention, KV cache, sampling | Runtime leaf internal | **No.** Sampling knobs artists set are plain fields on `rig.llm.session`; the math stays in the engine |
| Embeddings table | Inside the compiled model package | No |
| Text embeddings as a task | Future leaf when an app needs it | Not yet |
| Vision pre-processing | CODE leaf internal; may reuse **rigOpenCV** / **rigImage** | No new pack |
| Post-processing (NMS, keypoint decode) | CODE leaf internal | No |
| Frame source | **rigVideo**, **rigImage**; Pi camera stack feeds the leaf | Already have it |
| Model files / catalog | [Shared model store](#shared-model-store) paths from `rigkit::appPaths`; **rigAssetLib** may index them | Already have it |
| Custom model compilation (ONNX to HEF, LoRA) | Hailo Dataflow Compiler on x86_64 | **Never a pack** |
| Speech (Whisper-class) | Future leaf on **rigAudio** when an app needs it | Not yet |

Rule for extracting anything above into a shared pack: a **second** leaf needs the same code ([seams.md](seams.md)). Until then it lives in the one leaf that uses it. Heavy runtimes (ONNX Runtime, HailoRT, a Rust tokenizer build) may only appear inside an opt-in CODE leaf - never in **rigVisionComponent**, **rigComponent**, or `src/`.

## Gates for later CODE leaves

| Gate | Pass condition |
|------|----------------|
| Pi 5 + AI HAT+ 2 (10H, primary) | `hailo-h10-all` installed; `hailortcli fw-control identify` reports HAILO10H; a `hailo10h` vision HEF parses and runs; `hailo-ollama` lists and chats a 1.5B model with tok/s logged in [pi-host.md](pi-host.md); GLES `--show`/`--author` stays smooth with the HAT fitted |
| Pi 5 + AI HAT+ (8L, legacy vision) | Identify reports HAILO8L; a `hailo8l` HEF runs; a `hailo8` HEF is rejected with an explicit unavailable state; LLM leaves report unavailable on this HAT |
| Pi 5 + AI HAT+ (8, legacy vision) | The `hailo8l` HEF runs (perf warning acceptable); a `hailo8` HEF runs |
| Pi 5, no HAT | **rigHailo** and Pi-LLM leaves report unavailable; **rigOnnx** CPU + floor show/author + Colibri CPU unaffected |
| Desktop GPU LLM | Panel reports actual Vulkan/CUDA device name; tok/s logged. Forced-failure run reports CPU |
| Desktop image generation | `example-stableDiffusion` reports actual backend/device; a missing model or runtime reports unavailable with a reason; `--smoke` exits 0 with no model present |
| Pi 5 Vulkan LLM | Stays out until a `VK=1` source build runs a model on V3DV and tok/s + limits are logged in [pi-host.md](pi-host.md) |
| Soak | 30 min vision + GLES on Pi 5 with active cooling; no thermal cliff in the verify log |

## Explicit non-goals

- No Hailo SDK or HEF links in `src/` or **rigVisionComponent** (HailoRT stays isolated inside the opt-in **rigHailo** leaf).
- No host `IInference` / `IVision` / `ILlm` / `IGenImage` in `src/`.
- No merging vision, LLM, and image generation into one pack or one vtable.
- No in-tree compile of `llama.cpp` or `stable-diffusion.cpp`; no in-process engine link in the first leaves.
- No Colibri rewrite onto ECS session POD.
- No `rig.onnx.*` schema and no generic tensor-IR / `rigTokenizer` / `rigTransformer` / `rigEmbeddings` pack. **rigOnnx** is an opt-in CODE/IO leaf over `rigkit::pixel::Raster` and `rigVisionComponent` - not a portable graph grammar.
- No frame pixels, masks, or unbounded result vectors in POD or `.rig` documents.
- **rigMcp** is not an AI lane. It lets an outside agent (Cursor, Claude) call tools in the running app, so the app is the MCP server, the reverse of **rigAcp** (app as client). It carries no model and no inference. It shares the generic ECS tool bodies with **rigLlm** through core `ecs/EcsToolOps`; both packs keep their own tool wire formats.
