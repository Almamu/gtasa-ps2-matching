#!/usr/bin/env python3
"""Downloads Metrowerks PS2 compilers from decomp.me's public compiler archives into tools/mwcc/<name>/.

The game's .comment ("MW MIPS C Compiler (2.4.1.01)") is written by the linker and doesn't identify the compiler
(see docs/compiler.md). These are the builds released before the game was linked (2004-10-06).

    python tools/fetch-compilers.py            # every candidate
    python tools/fetch-compilers.py mwcps2-3.0b52-030722
"""
import io
import sys
import tarfile
import urllib.request
from pathlib import Path

URL = "https://github.com/decompme/compilers/releases/download/compilers/{}"
# shipped inside decomp.me's combined archive instead of one of their own
BUNDLE, IN_BUNDLE = "ps2_compilers.tar.xz", {"mwcps2-3.0b22-020926"}
DEST = Path(__file__).resolve().parent / "mwcc"
CANDIDATES = [
    "mwcps2-3.0-011126",
    "mwcps2-3.0.1-020123",
    "mwcps2-3.0.3-020716",
    "mwcps2-3.0b22-020926",
    "mwcps2-3.0b38-030307",
    "mwcps2-3.0b50-030527",
    "mwcps2-3.0b52-030722",
    "mwcps2-3.0.1b44-030325",
    "mwcps2-3.0.1b51-030512",
    "mwcps2-3.0.1b74-030811",
    "mwcps2-3.0.1b75-030916",
    "mwcps2-3.0.1b87-031208",
    "mwcps2-3.0.1b95-040309",
    "mwcps2-3.0.1b103-040528",
    "mwcps2-3.0.1b119-040914",
]

for name in sys.argv[1:] or CANDIDATES:
    out = DEST / name
    if out.exists():
        continue
    print(f"{name}...", flush=True)
    if name in IN_BUNDLE:
        data = urllib.request.urlopen(URL.format(BUNDLE)).read()
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            members = [m for m in tar.getmembers() if m.name.startswith(name + "/") and m.isfile()]
            out.mkdir(parents=True)
            for m in members:
                m.name = m.name[len(name) + 1:]
                tar.extract(m, out, filter="data")
        continue
    data = urllib.request.urlopen(URL.format(name + ".tar.gz")).read()
    out.mkdir(parents=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        tar.extractall(out, filter="data")
