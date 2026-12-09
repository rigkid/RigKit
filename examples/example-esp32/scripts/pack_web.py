# Refresh the firmware copies of the scene and the page.
# device.rig becomes a C string. index.html (with rigWebUi inlined) becomes a gzipped byte array.
# Rewrites a file only when the bytes change, so a rebuild does not touch git.

import gzip
import json
import pathlib
import re

_in_scons = False
if "__file__" in globals():
    root = pathlib.Path(__file__).resolve().parents[3]
else:
    # PlatformIO executes pre-scripts via SCons exec() without __file__.
    Import("env")  # noqa: F821
    _in_scons = True
    root = pathlib.Path(env.subst("$PROJECT_DIR")).resolve().parents[1]  # noqa: F821
scene = root / "examples" / "example-esp32" / "device.rig"
html = root / "examples" / "example-esp32" / "web" / "index.html"
vendor_web = root / "firmware" / "esp" / "web"
sibling_ui = root.parent / "rigWebUi" / "src"
inc = root / "firmware" / "esp" / "src" / "scene_default.inc"
header = root / "firmware" / "esp" / "src" / "web_ui_gz.inc"


def write_if_changed(path: pathlib.Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    existing = path.read_text(encoding="utf-8") if path.exists() else None
    if existing != text:
        path.write_text(text, encoding="utf-8", newline="\n")


def sync_rig_ui() -> tuple[str, str]:
    for name in ("rig-ui.css", "rig-ui.mjs"):
        src = sibling_ui / name
        dst = vendor_web / name
        if src.exists():
            write_if_changed(dst, src.read_text(encoding="utf-8"))
    css = (vendor_web / "rig-ui.css").read_text(encoding="utf-8")
    js = (vendor_web / "rig-ui.mjs").read_text(encoding="utf-8")
    return css, js


def pack_scene() -> None:
    raw = scene.read_text(encoding="utf-8")
    write_if_changed(inc, json.dumps(raw) + "\n")


def pack_html() -> None:
    css, js = sync_rig_ui()
    page = html.read_text(encoding="utf-8")
    # Inline rig-ui.css and rig-ui.mjs into one self-contained HTML file for ESP32 AP serving.
    page = re.sub(
        r"<!-- RIG_UI_CSS -->.*?<!-- /RIG_UI_CSS -->",
        lambda _m: f"<style>\n{css}\n</style>",
        page,
        flags=re.DOTALL,
    )
    inlined_js = re.sub(r"^export\s+", "", js, flags=re.MULTILINE)
    page = re.sub(
        r"/\* RIG_UI_JS \*/.*?/\* /RIG_UI_JS \*/",
        lambda _m: inlined_js,
        page,
        flags=re.DOTALL,
    )
    payload = gzip.compress(page.encode("utf-8"), compresslevel=9, mtime=0)
    lines = [
        "#pragma once",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        "static const uint8_t kWebUiGz[] = {",
    ]
    for i in range(0, len(payload), 16):
        chunk = ", ".join(str(b) for b in payload[i : i + 16])
        lines.append(f"\t{chunk},")
    lines.append("};")
    lines.append("static const size_t kWebUiGzLen = sizeof(kWebUiGz);")
    lines.append("")
    write_if_changed(header, "\n".join(lines))
    print(f"packed web_ui_gz.inc: {len(page)} B raw -> {len(payload)} B gzip")


if __name__ == "__main__" or _in_scons:
    pack_scene()
    pack_html()
