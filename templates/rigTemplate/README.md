# rigTemplate

Scaffold for a new **RigKit** pack (STATIC library + `pack.json`).

Seed remote: `https://github.com/rigkid/rigTemplate.git`  
Host copy lives at `templates/rigTemplate/` in the RigKit repo (not loaded as an app dependency).

## Create a new pack

**Before you scaffold:** read [packs/README.md](../../packs/README.md) (pack table + Naming). Prefer growing an existing pack over a new remote. Spoken name = folder = `pack.json` `"name"` = `app.json` `"name"` - one camelCase id.

1. Lock that id. Copy this tree to `packs/<id>/` (or clone the `rigTemplate` remote and rename).
2. Rename everywhere to the same id:
   - folder, `pack.json` `name` / `url` / `description` / `dependencies`
   - `src/rigTemplate.*` to `src/<id>.*`
   - `src/U_rigTemplate.h` to `src/U_<id>.h`
   - class `rigTemplate` and `PackRegistry` factory string
   - `CMakeLists.txt` source list
   - README footer `[API/docs](https://rigkid.github.io/<id>/)`
   - Leave the constructor as `IPack("<id>")` only - identity and deps come from `pack.json`
3. Fill `setup()`: **data** to `registerComponent`; **code** to `registerSystem`. Keep portable fields POD (NO CODE JUST DATA). Add every new public header to `src/U_<id>.h`. Apps include that umbrella from `.cpp`; pack sources include the leaf header they use. A leaf umbrella does not include its parent trunk umbrella.
4. Add to your app `app.json`:

```json
{
  "name": "yourId",
  "url": "https://github.com/rigkid/yourId.git",
  "ref": "main"
}
```

5. Runtime order is `pack.json` `dependencies`, sorted by `initAll`. Register every pack the app uses. An empty `dependencies` list adds no edge.

## Style

Follow the [RigKit Style Guide](https://github.com/rigkid/RigKit/blob/main/docs/style.md) (`./tools/format.sh`, `./tools/install-hooks.sh`).

## CI

Code packs keep `examples/demo`. After renaming this scaffold, set `PACK` / `EXAMPLE` in `.github/workflows/ci.yml` and capture `img/preview.png` when the window is the README picture. Data packs (`*Component`) delete `examples/` and compile the static library in that workflow instead. They do not need a demo or a screenshot.

`.github/workflows/docs.yml` publishes pack API docs to `https://rigkid.github.io/<pack>/` (host reusable `pack-docs.yml`). Rename the `pack:` input to your id. Enable Pages (GitHub Actions) once on the pack remote after host `pack-docs.yml` is on `main`.

## Publish

From the RigKit host:

```bash
./tools/publish-template.sh
```

Or treat like any pack remote and push this tree to `rigkid/rigTemplate`.

[API/docs](https://rigkid.github.io/rigTemplate/)
