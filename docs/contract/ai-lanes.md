# AI lanes - vision and local LLM

Two separate seams for on-device AI. Do not unify them behind one host `I*` or one pack. Do not reuse [`rig.ai.*`](RigWorks/schemas/ai/behavior.md) (behavior tree / policy - robot grammar). Portable fields live on `rig.vision.*` and `rig.llm.*` in [RigWorks](https://github.com/rigkid/RigWorks). Fulfillment lives in RigKit packs.

GPU is a **backend axis inside each lane**, never a third lane and never a host seam. Present (GLES2 on Pi, OpenGL on desktop) stays separate from compute: no GLES-to-Hailo or GLES-to-Vulkan zero-copy is promised. Frames move CPU-side until a leaf proves otherwise.

```mermaid
flowchart TB
  subgraph data [POD data]
    VisionPOD["rigVisionComponent\nrig.vision.* authored request"]
    ShowPOD["rigShowComponent\nCPictureAnalysis color/temp"]
    LlmPrefs["rigColibri prefs\nsession not ECS yet"]
  end
  subgraph visionBackends [Vision backends]
    Hailo["rigHailo leaf later\nHEF on AI HAT+ / HAT+ 2"]
    VisionGpu["future GPU vision leaf"]
    VisionCpu["future CPU vision leaf"]
  end
  subgraph llmBackends [LLM backends]
    Colibri["rigColibri leaf\nGGUF OpenAI HTTP, desktop"]
    HailoGenAi["rigHailoGenAI leaf later\nhailo-ollama REST on Pi 10H"]
    FutureLlm["third LLM engine\nthen optional ILlmBackend on pack"]
  end
  VisionPOD --> Hailo
  VisionPOD --> VisionGpu
  VisionPOD --> VisionCpu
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
- **When a pack trunk `I*` is allowed:** only after a second real fulfillment of that lane exists (same rule as `ISynth` on **rigAudio**). The interface lives on a trunk pack, never in `src/`.

## Lane A - Vision

**Data now:** [rigVisionComponent](../../packs/rigVisionComponent/) - `CVisionDevice`, `CVisionModel`, `CVisionDetect`, `CVisionSegment`, `CVisionPose`. Speaks `rig.vision.*`. No systems, no ImGui, no Hailo/Vulkan/CUDA link.

**Not this lane:** [`CPictureAnalysis`](../../packs/rigShowComponent/src/CPictureAnalysis.h) / `rig.picture.analysis` stays show color/temperature request. It is not NPU detect.

**CODE later (not shipped):** **rigHailo** reads those PODs, probes the device, checks HEF arch, talks HailoRT, writes capped results. Example only when hardware + HEF path runs.

### Hailo compatibility

- HEF is arch- and generation-bound. `hailo10h` HEFs (DFC v5; `hailo15h` HEFs also run on 10H - same NN core) do not run on 8/8L. `hailo8` / `hailo8l` HEFs (DFC v3) do not run on 10H. Within Gen 1, a `hailo8` HEF fails on an 8L device; a `hailo8l` HEF runs on both (slower on 8). Primary compile target is `hailo10h`; Gen 1 vision models ship `hailo8l` by default. HailoRT, driver, and firmware versions must match - mismatch reports unavailable with the actual versions.
- Hailo runs compiled, quantized, fixed-shape models only. Custom models compile with the Dataflow Compiler on an x86_64 workstation - never on the Pi and never inside a RigKit build. Pre/post-processing stays CPU in the leaf.
- Neither generation runs desktop GGUF files directly. GenAI models come from the Hailo Gen-AI Model Zoo as compiled packages.
- With no HAT fitted, vision and Pi-LLM leaves report unavailable. The app still runs its Pi GLES show/author floor. AI leaves are opt-in weight, never a floor dependency.

### GPU compatibility - vision

| Host | Backend | Status |
|------|---------|--------|
| Pi 5 + AI HAT+ 2 (10H) | Hailo HEF via planned **rigHailo** | **Planned primary** |
| Pi 5 + AI HAT+ (8/8L) | Hailo HEF via planned **rigHailo** | **Planned legacy vision** |
| Desktop discrete GPU | Future separate leaf over the same POD | **Out** until a real model path runs |
| Pi 5 VideoCore VII (V3DV) | Present GPU only (RigKit draws GLES2). Not a vision accelerator here | **Out** until proven within V3DV limits (256 max compute workgroup invocations, 16 KB shared memory, subgroup size 16 - query, never hardcode) |

## Lane B - Local LLM

**Current desktop leaf:** **rigColibri** - child `coli`, shared models dir, OpenAI tool loop + **rigAcp** `CodeBridge`. **Pi risk** on CPU. Hailo-8/8L does not accelerate Colibri's GGUF engine. On any HAT, Colibri stays its own runtime - it does not become the Hailo GenAI path.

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

**Session POD:** Colibri session lives in pack prefs today. `rig.llm.session` / `rig.llm.model` are reserved in RigWorks at `draft`. Promote to a **rigLlmComponent** data pack when **rigHailoGenAI** (or another second engine) lands - that is also the trigger for any optional trunk `ILlmBackend` (on a pack, not in `src/`).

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
| Model files / catalog | **rigAssetLib** for app-managed files; each leaf keeps its own store until a second leaf truly shares one | Already have it |
| Custom model compilation (ONNX to HEF, LoRA) | Hailo Dataflow Compiler on x86_64 | **Never a pack** |
| Speech (Whisper-class) | Future leaf on **rigAudio** when an app needs it | Not yet |

Rule for extracting anything above into a shared pack: a **second** leaf needs the same code ([seams.md](seams.md)). Until then it lives in the one leaf that uses it. Heavy runtimes (ONNX Runtime, HailoRT, a Rust tokenizer build) may only appear inside an opt-in CODE leaf - never in **rigVisionComponent**, **rigComponent**, or `src/`.

## Gates for later CODE leaves

| Gate | Pass condition |
|------|----------------|
| Pi 5 + AI HAT+ 2 (10H, primary) | `hailo-h10-all` installed; `hailortcli fw-control identify` reports HAILO10H; a `hailo10h` vision HEF parses and runs; `hailo-ollama` lists and chats a 1.5B model with tok/s logged in [pi-host.md](pi-host.md); GLES `--show`/`--author` stays smooth with the HAT fitted |
| Pi 5 + AI HAT+ (8L, legacy vision) | Identify reports HAILO8L; a `hailo8l` HEF runs; a `hailo8` HEF is rejected with an explicit unavailable state; LLM leaves report unavailable on this HAT |
| Pi 5 + AI HAT+ (8, legacy vision) | The `hailo8l` HEF runs (perf warning acceptable); a `hailo8` HEF runs |
| Pi 5, no HAT | Vision and Pi-LLM leaves report unavailable; floor show/author + Colibri CPU unaffected |
| Desktop GPU LLM | Panel reports actual Vulkan/CUDA device name; tok/s logged. Forced-failure run reports CPU |
| Pi 5 Vulkan LLM | Stays out until a `VK=1` source build runs a model on V3DV and tok/s + limits are logged in [pi-host.md](pi-host.md) |
| Soak | 30 min vision + GLES on Pi 5 with active cooling; no thermal cliff in the verify log |

## Explicit non-goals (this host change)

- No Hailo SDK, HEF loaders, camera demos, or detect UI in this change.
- No host `IInference` / `IVision` / `ILlm`.
- No merging vision + LLM into one pack or one vtable.
- No Colibri rewrite onto ECS session POD in this change.
- No `rigTokenizer`, `rigTransformer`, `rigOnnx`, or `rigEmbeddings` pack.
- No frame pixels, masks, or unbounded result vectors in POD or `.rig` documents.
