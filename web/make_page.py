#!/usr/bin/env python3
"""web/octo-editor.html: the simulator, the presets, the install, the guide, all in one file.
  python3 web/make_page.py VERSION   (after ./build.sh --release VERSION and web/build_wasm.sh, the screens in docs/shots)"""
import base64, json, re, sys
from pathlib import Path
W = Path(__file__).resolve().parent; R = W.parent
ver = sys.argv[1]
b64 = lambda p: base64.b64encode(Path(p).read_bytes()).decode()
prod = "FM-1_92" + ver.split(".")[1]
assert prod.encode() in (R / "build" / "octo.bin").read_bytes(), "the firmware built has another identity"
ota = (W / "fm1ota.js").read_text().replace("export function", "function").replace("export class", "class")
order = "tune level mod tempo forma incrocio sorgente lfo delay moddelay distorsione mani audio midi usb bluetooth sistema".split()
shots = {n: b64(R / "docs" / "shots" / f"{n}.png") for n in order}
h = (W / "octo.template.html").read_text()
for k, v in {"__OTA_JS__": ota, "__PKG_B64__": b64(R / "build" / f"octo-{ver}.fwsc"), "__PRODUCT__": prod, "__WASM_B64__": b64(W / "octo.wasm"),
             "__VERSION__": ver, "__SHOTS_JSON__": json.dumps(shots)}.items(): h = h.replace(k, v)
assert not re.search("__[A-Z_0-9]+__", h)
(W / "octo-editor.html").write_text(h); print("web/octo-editor.html", len(h), "B")
