#!/usr/bin/env python3
"""Builds the FL DS plugin website (Plugin Maker + Store) into a folder.

  python3 tools/build_site.py site

Copies web/index.html + web/flds-engine.js, every plugins/*.fdp file, a fresh
plugins/index.json (names/authors/engines are read straight from the .fdp
files, so a submitted plugin only needs its .fdp added), and plugins.zip.
"""
import json, os, shutil, sys, zipfile

ENGINES = {1: "Elixir", 2: "Trio", 3: "Ferrum", 4: "Twang", 5: "Thump"}
root = os.path.join(os.path.dirname(__file__), "..")
out = sys.argv[1] if len(sys.argv) > 1 else "site"
src_plugins = os.path.join(root, "plugins")

def cstr(b):
    return b.split(b"\0", 1)[0].decode("latin-1").strip()

def read_fdp(path):
    b = open(path, "rb").read()
    if len(b) < 84 or b[:4] != b"FDPL" or b[4] != 1:
        return None
    p = b[8:]
    eng = p[0]
    if eng not in ENGINES:
        return None
    return {"engine": ENGINES[eng], "name": cstr(p[2:16]) or os.path.basename(path)[:-4], "author": cstr(p[16:32]) or "Anonymous"}

shutil.rmtree(out, ignore_errors=True)
os.makedirs(os.path.join(out, "plugins"))
for f in ("index.html", "flds-engine.js"):
    shutil.copy(os.path.join(root, "web", f), out)
open(os.path.join(out, ".nojekyll"), "w").close()

old = {}
try:
    for it in json.load(open(os.path.join(src_plugins, "index.json"))):
        old[it["file"]] = it
except (OSError, ValueError):
    pass

index, skipped = [], []
for fn in sorted(os.listdir(src_plugins)):
    if not fn.lower().endswith(".fdp"):
        continue
    meta = read_fdp(os.path.join(src_plugins, fn))
    if not meta:
        skipped.append(fn)
        continue
    shutil.copy(os.path.join(src_plugins, fn), os.path.join(out, "plugins", fn))
    prev = old.get(fn, {})
    index.append({"file": fn, **meta,
                  "desc": prev.get("desc", "Community plugin"),
                  "builtin": prev.get("builtin", False)})

# keep the original ordering for known files, new submissions after them
order = {f: i for i, f in enumerate(old)}
index.sort(key=lambda it: (order.get(it["file"], 10**6), it["file"]))
json.dump(index, open(os.path.join(out, "plugins", "index.json"), "w"), indent=1)

with zipfile.ZipFile(os.path.join(out, "plugins.zip"), "w", zipfile.ZIP_DEFLATED) as z:
    for it in index:
        z.write(os.path.join(src_plugins, it["file"]), "flds_plugins/" + it["file"])
    z.writestr("flds_plugins/README.txt",
               "FL DS plugin pack\n\nCopy the .fdp files into /data/flds/plugins/ on your SD card,\n"
               "then in FL DS open the SYNTH tab > My files.\n\nMore: https://github.com/Scouted444/FLDS\n")

print(f"site -> {out}: {len(index)} plugins" + (f", skipped invalid: {skipped}" if skipped else ""))
