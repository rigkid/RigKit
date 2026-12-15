# AI setup, preferences, and tokens

How to configure models, **File > Preferences > AI**, and API tokens across RigKit's AI packs.
For the architecture and pack boundaries, see [docs/contract/ai-lanes.md](contract/ai-lanes.md).

## Shared model store

Every AI pack reads weights from one per-user root folder so apps on the same machine do not
duplicate multi-gigabyte downloads:

| Platform | Default root |
|----------|--------------|
| Windows | `%LOCALAPPDATA%/RigKit/models` |
| macOS | `~/Library/Application Support/RigKit/models` |
| Linux / Raspberry Pi | `$XDG_DATA_HOME/RigKit/models` (fallback `~/.local/share/RigKit/models`) |

Set `RIGKIT_MODELS_DIR` in your environment to override the root for all apps (relative paths
resolve next to the executable).

Subfolders by lane:

| Lane folder | Pack | Expected files |
|-------------|------|----------------|
| `<root>/llm/` | **rigLlama** | `.gguf` chat models |
| `<root>/diffusion/` | **rigStableDiffusion** | `.gguf`, `.safetensors`, `.ckpt` (plus optional `vae/` / `clip/`) |
| `<root>/vision/` | **rigHailo**, **rigOnnx** | `.hef` (Hailo) and `.onnx` (ONNX Runtime) compiled models |

**rigColibri** downloads its own model folders into `%LOCALAPPDATA%/RigKit/colibri/models` by
default (configurable under **File > Preferences > AI > rigColibri > Models Dir**, or
`RIGCOLIBRI_MODELS_DIR`).

## Preferences (`File > Preferences > AI`)

All loaded AI packs register their preferences under the **AI** sidebar group in
**File > Preferences**. Values persist to `<exeDir>/data/user/rigkit_settings.json` (plain JSON).

| Pack section | Key fields | When edits apply |
|--------------|------------|------------------|
| **rigGenImage** | `Backend` (empty = automatic: local first, then cloud), `Text Model`, `Edit Model`, `Fill Model`, `Width`, `Height`, `Steps`, `Strength` | Next job |
| **rigStableDiffusion** | `Executable`, `Models Folder`, `Model`, `Diffusion Model`, `VAE`, `CLIP-L`, `CLIP-G`, `T5-XXL`, `LLM Encoder`, `Device`, `Sampler`, `CFG Scale`, `Threads`, `Offload To CPU` | Refreshes live on edit (`onChanged` rescans devices and models) |
| **rigLlm** | `Backend` (empty = automatic), `Model`, `Temperature`, `Top P`, `Max Tokens` | Next chat turn (`onChanged` updates live sampling) |
| **rigLlama** | `Executable`, `Models Folder`, `Model`, `Device`, `Port`, `Context Tokens`, `GPU Layers`, `Threads` | Rescans live on edit; `Port` / `Context Tokens` / `GPU Layers` / `Device` apply on next model start |
| **rigColibri** | `Workspace`, `Models Dir`, `Fixed Port`, `Max Tokens`, `Context Tokens`, `GPU Devices`, `Backend` | Applied live to the panel; engine settings (`Context Tokens`, `GPU Devices`, `Backend`) apply on next model start |
| **rigHailo** | `Models folder`, `Default pose HEF`, `Default detect HEF`, `Publish to rigNode PoseBus`, `Pose velocity smoothing` | Re-probes device on edit (`onChanged`); smoothing / PoseBus apply live |
| **rigOnnx** | `Models folder`, `Intra-op threads`, `Inter-op threads` | Re-scans `.onnx` store on edit; thread counts apply on next session load |

## Hugging Face token (`HF_TOKEN`)

**Why `HF_TOKEN` is not in `File > Preferences`:**

`MSettings` writes every registered preference section to `rigkit_settings.json` in plaintext
under the app's `build/bin/data/user/` directory. Storing an API key there would leave secrets
in build trees and project folders. RigKit never writes API keys to `rigkit_settings.json`,
`.rig` documents, or logs.

Two supported ways to provide `HF_TOKEN` for **rigGenImage**'s cloud backend (`hf`):

1. **Environment variable (persists across runs):**
   - PowerShell (current terminal): `$env:HF_TOKEN = "hf_..."`
   - Windows (user account): `setx HF_TOKEN "hf_..."` (then open a new terminal / relaunch the app)
   - Linux / macOS: `export HF_TOKEN="hf_..."`
2. **In-memory session token (GUI only, never saved to disk):**
   - `HfImageBackend::setSessionToken(token)` stores a token in RAM for the current process only
     (exposed via a masked password field in `packs/rigGenImage/examples/example-gui` and in
     `rigPixelUi`'s Generate panel / `examples/example-pixelEditor`).
   - Clearing it falls back to `HF_TOKEN` from the environment.

Create a token with **Inference Providers** permission at
[huggingface.co/settings/tokens](https://huggingface.co/settings/tokens).

## Examples

| Example | Purpose | Command |
|---------|---------|---------|
| `packs/rigGenImage/examples/genimage` | Headless CLI / smoke for `rigGenImage` | `--smoke`, `--prompt`, `--out` |
| `packs/rigGenImage/examples/example-gui` | Windowed GUI for `rigGenImage` (stays open without `HF_TOKEN`, supports session token) | `--smoke` or launch directly |
| `packs/rigStableDiffusion/examples/example-stableDiffusion` | Local Stable Diffusion preview + CLI | `--smoke`, `--prompt`, `--model`, `--out` |
| `packs/rigLlm/examples/example-llm` | Headless self-test of `rigLlm` against a fake loopback server | run directly |
| `packs/rigLlama/examples/example-llama` | Local `llama-server` smoke / CLI + `.rig` JSON schema test | `--smoke`, `--prompt`, `--rig-schema` |
| `packs/rigSplatTrain/examples/example-splatTrain` | Local Brush `brush_app` splat train (runtime under `data/splat/runtime`, not the models store) | `--smoke`, `--train`, `--out` |
| `packs/rigColibri/examples/example-colibri` | Colibri chat dock + workspace file tools | launch directly |
| `packs/rigColibri/examples/example-rigworks` | Colibri grounded in RigWorks with live entity-creation tools and `.rig` export | `--smoke` or launch directly |
| `examples/example-pixelEditor` | Full host wiring `rigGenImage`, `rigStableDiffusion`, `rigLlm`, `rigLlama`, `rigLlmUi`, `rigColibri` | `--smoke` or launch directly |
| `packs/rigHailo/examples/hailo` | Hailo NPU vision smoke + live camera pose / detect | `--smoke-hailo`, `--camera 0 --task pose --hef <file.hef>` |
| `packs/rigOnnx/examples/onnx` | ONNX Runtime vision smoke + `rig.vision.*` `.rig` round-trip | `--smoke-onnx`, `--model <file.onnx>` |

## Troubleshooting

- **Colibri engine exits during start:** check `<exeDir>/data/colibri/home/logs/serve.log`. A
  missing tensor error (for example `missing model.embed_tokens.weight`) usually means an
  incomplete download or an incompatible checkpoint for that engine version; redownload or pick
  another installed model.
- **Colibri replies get cut short on tool-heavy scenes:** check `serve.log` for
  `max_tokens ... clamped to ... (context 4096 - prompt ...)`. Raise
  **File > Preferences > AI > rigColibri > Context Tokens** (for example `8192`) and restart the
  model.
- **Copy any error or path from AI panels:** status lines, model folders, and chat transcript
  lines use `rigImGui`'s `selectableText` / `selectableTextWrapped` (drag-select, `Ctrl+C`, or
  right-click > **Copy**).

