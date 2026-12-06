"""Stage exact known dependency notices from the authorized pinned checkout.
Not a license-entitlement or release authorization check.
"""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import sys

if len(sys.argv) != 3:
    raise SystemExit("usage: stage_dependency_notices.py JUCE NEW_NOTICE_DIRECTORY")
juce, dest = map(lambda value: Path(value).resolve(), sys.argv[1:])
pin = "dabd5ad13cd869cba41046947fffc8e5ce5cd662"
def git(*args):
    return subprocess.check_output(["git", "-C", str(juce), *args], text=True).strip()
if git("rev-parse", "HEAD") != pin or git("status", "--porcelain", "--untracked-files=normal", "--ignore-submodules=none"):
    raise SystemExit("Expected unchanged pinned JUCE checkout")
sdk = "modules/juce_audio_processors_headless/format_types/VST3_SDK/"
paths = [
    "LICENSE.md",
    sdk + "LICENSE.txt",
    sdk + "base/LICENSE.txt",
    sdk + "pluginterfaces/LICENSE.txt",
    sdk + "public.sdk/LICENSE.txt",
    "modules/juce_core/zip/zlib/LICENSE",
    "modules/juce_graphics/fonts/harfbuzz/COPYING",
    "modules/juce_graphics/image_formats/jpglib/README",
    "modules/juce_graphics/image_formats/jpglib/changes to libjpeg for JUCE.txt",
    "modules/juce_graphics/image_formats/pnglib/LICENSE",
    "modules/juce_graphics/unicode/sheenbidi/LICENSE",
]
# Preflight every required file against its actual pinned Git blob.
manifest = {}
for path in paths:
    src = juce / path
    if not src.is_file() or src.stat().st_size == 0:
        raise SystemExit("Required notice missing: " + path)
    blob = git("rev-parse", pin + ":" + path)
    if git("hash-object", "--path=" + path, str(src)) != blob:
        raise SystemExit("Notice content mismatch: " + path)
    manifest[path] = {"git_blob": blob, "sha256": hashlib.sha256(src.read_bytes()).hexdigest()}
dest.mkdir(parents=True, exist_ok=False)
for path in paths:
    target = dest / path
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(juce / path, target)
    if hashlib.sha256(target.read_bytes()).hexdigest() != manifest[path]["sha256"]:
        raise SystemExit("Staged notice differs: " + path)
(dest / "NOTICE-MANIFEST.json").write_text(json.dumps({"juce_commit": pin, "files": manifest,
    "entitlement_verified": False, "complete_attribution_verified": False, "release_approved": False},
    indent=2) + "\n", encoding="utf-8")
print("Staged", len(paths), "known pinned notices; entitlement and full attribution review still required")
