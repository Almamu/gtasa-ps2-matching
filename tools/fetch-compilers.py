#!/usr/bin/env python3
"""Downloads PS2 compilers from decomp.me's public compiler archives into tools/compilers/<name>/.

Metrowerks builds (mwcps2-*, the game's code; docs/compiler.md) released before the game was linked
(2004-10-06), and every EE gcc build (ee-gcc*, candidates for RenderWare and Sony's libraries).

    python tools/fetch-compilers.py                 # every candidate
    python tools/fetch-compilers.py mwcps2-3.0b52-030722
"""
import hashlib
import io
import os
import re
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

# decomp.me's build recipe for each compiler: where its archive is, and which folder of it to keep
DOCKERFILE = "https://raw.githubusercontent.com/decompme/compilers/main/platforms/ps2/{}/Dockerfile"
DEST = Path(__file__).resolve().parent / "compilers"
PINNED_ARCHIVES = {
    "ee-gcc2.9-991111": (
        "https://github.com/decompme/compilers/releases/download/compilers/ee-gcc2.9-991111.tar.xz",
        "99cb5db603cd985b50fc6851157020ad69489f2227309ccf825bd43ac7bc19dd",
    ),
}
METROWERKS = [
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
EE_GCC = [
    "ee-gcc2.9-990721",
    "ee-gcc2.9-991111",
    "ee-gcc2.9-991111-01",
    "ee-gcc2.9-991111-01-dtls13010",
    "ee-gcc2.9-991111a",
    "ee-gcc2.95.2-273a",
    "ee-gcc2.95.2-274",
    "ee-gcc2.95.3-107",
    "ee-gcc2.95.3-114",
    "ee-gcc2.95.3-136",
    "ee-gcc2.96",
    "ee-gcc3.2-030210-beta2",
    "ee-gcc3.2-030926",
    "ee-gcc3.2-040921",
]


def fetch(name: str, out: Path) -> None:
    pinned = PINNED_ARCHIVES.get(name)
    if pinned:
        url, digest = pinned
        sub = None
    else:
        recipe = urllib.request.urlopen(DOCKERFILE.format(name)).read().decode()
        url = re.search(r'wget -O \S+ "([^"]+)"', recipe).group(1)
        # Bundles keep one folder of the archive.
        sub = re.search(r"cp -r (\S+)/\* /compilers/", recipe)
    data = urllib.request.urlopen(url).read()
    if pinned and hashlib.sha256(data).hexdigest() != digest:
        raise SystemExit(f"{name}: compiler archive does not match the pinned SHA-256")
    out.mkdir(parents=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        if sub is None:
            tar.extractall(out, filter="data")
            return
        prefix = sub.group(1) + "/"
        for m in tar.getmembers():
            if m.name.startswith(prefix) and m.isfile():
                m.name = m.name[len(prefix):]
                tar.extract(m, out, filter="data")


def patch_native(out: Path) -> None:
    """The native Linux builds are 32-bit and look for /lib/ld-linux.so.2, which NixOS doesn't have: point
    their executables at the 32-bit glibc the devenv provides ($EE_GCC_GLIBC)."""
    glibc = os.environ.get("EE_GCC_GLIBC")
    for f in out.rglob("*"):
        if not f.is_file() or f.is_symlink():
            continue
        head = f.read_bytes()[:20]
        # ELF, 32-bit, executable
        if head[:5] != b"\x7fELF\x01" or int.from_bytes(head[16:18], "little") != 2:
            continue
        if glibc is None:
            raise SystemExit("EE_GCC_GLIBC isn't set: run this from the devenv shell")
        subprocess.run(["patchelf", "--set-interpreter", f"{glibc}/ld-linux.so.2", "--set-rpath", glibc, str(f)],
                       check=True)


for name in sys.argv[1:] or METROWERKS + EE_GCC:
    out = DEST / name
    if not out.exists():
        print(f"{name}...", flush=True)
        fetch(name, out)
    if name.startswith("ee-gcc"):
        patch_native(out)
