#!/usr/bin/env python3
"""Checks that the Flatpak manifest builds the same player library as the snap.

The snap and the AppImage run build-libmpv.sh, which reads sources.tsv; the Flatpak manifest
has to list its sources and options itself. This compares them: every module of the
manifest named in sources.tsv has the pinned URL and SHA-256 (or git tag and commit), and the
FFmpeg and mpv modules have exactly the options build-libmpv.sh gives.

    python3 packaging/player/check.py

Needs PyYAML.
"""

import subprocess
import sys
from pathlib import Path

import yaml

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
MANIFEST = ROOT / "packaging/flatpak/com.ktechpit.olivia.yml"


def pins():
    out = {}
    for line in (HERE / "sources.tsv").read_text(encoding="utf-8").splitlines():
        if line and not line.startswith("#"):
            name, version, url, digest = line.split("\t")
            out[name] = (version, url, digest)
    return out


def flags(kind):
    result = subprocess.run([str(HERE / "build-libmpv.sh"), kind], check=True,
                            capture_output=True, text=True)
    return result.stdout.split()


def main():
    errors = []
    pinned = pins()
    modules = {m["name"]: m for m in yaml.safe_load(MANIFEST.read_text(encoding="utf-8"))["modules"]}
    for name, (version, url, digest) in pinned.items():
        module = modules.get(name)
        if module is None:
            continue
        source = module["sources"][0]
        if source.get("type") == "git":
            wanted = {"url": url, "tag": f"v{version}", "commit": digest}
        else:
            wanted = {"url": url, "sha256": digest}
        for key, value in wanted.items():
            if source.get(key) != value:
                errors.append(f"{name}: {key} is {source.get(key)!r}, sources.tsv says {value!r}")
    for name in ("ffmpeg", "mpv"):
        if name not in modules:
            errors.append(f"the manifest has no {name} module")
    for name, kind in (("ffmpeg", "ffmpeg-flags"), ("mpv", "mpv-flags")):
        have = set(modules.get(name, {}).get("config-opts", []))
        want = set(flags(kind))
        for option in sorted(want - have):
            errors.append(f"{name}: the manifest lacks {option}")
        for option in sorted(have - want):
            errors.append(f"{name}: the manifest has {option}, build-libmpv.sh does not")
    for error in errors:
        print(error, file=sys.stderr)
    if not errors:
        print(f"{MANIFEST.relative_to(ROOT)} matches sources.tsv and build-libmpv.sh")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
