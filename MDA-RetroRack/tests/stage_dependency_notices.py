"""Stage exact known dependency notices from the authorized pinned checkout.
Not a license-entitlement or release authorization check.
"""
from pathlib import Path
import hashlib
import json
import subprocess
import sys

def same_text_bytes(raw, canonical):
    # Git clean filters may normalize even a tracked CRLF blob to LF.
    # Only CRLF/LF equivalence is accepted, never arbitrary content changes.
    return raw == canonical or raw.replace(b"\r\n", b"\n") == canonical.replace(b"\r\n", b"\n")

if sys.argv[1:] == ["--self-test"]:
    import tempfile
    for fixture in (b"A\r\nB\r\n", b"A\r\nB\nC\r\n"):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "README"
            def fixture_git(*args):
                return subprocess.check_output(["git", "-C", directory, *args]).strip()
            fixture_git("init", "-q")
            fixture_git("config", "user.email", "fixture@example.invalid")
            fixture_git("config", "user.name", "fixture")
            fixture_git("config", "core.autocrlf", "false")
            path.write_bytes(fixture)
            fixture_git("add", "README")
            fixture_git("commit", "-qm", "notice fixture")
            fixture_git("config", "core.autocrlf", "true")
            blob = fixture_git("rev-parse", "HEAD:README")
            if fixture_git("status", "--porcelain") or fixture_git("hash-object", "--path=README", "README") == blob:
                raise SystemExit("Expected clean checkout with filtered-hash mismatch")
            data = subprocess.check_output(["git", "-C", directory, "cat-file", "blob", blob.decode("ascii")])
            if data != fixture or not same_text_bytes(path.read_bytes(), data) or not same_text_bytes(data.replace(b"\r\n", b"\n"), data):
                raise SystemExit("Clean CRLF notice rejected")
            for bad in (data + b"X", data[:-2], data.replace(b"A", b"X"), data.replace(b"\r\n", b"\r")):
                if same_text_bytes(bad, data):
                    raise SystemExit("Changed notice accepted")
    print("NOTICE_SELFTEST: 2 clean Git fixtures, 4 positive and 8 negative byte comparisons PASS")
    raise SystemExit(0)

if len(sys.argv) != 3:
    raise SystemExit("usage: stage_dependency_notices.py JUCE NEW_NOTICE_DIRECTORY")
juce, dest = map(lambda value: Path(value).resolve(), sys.argv[1:])
pin = "dabd5ad13cd869cba41046947fffc8e5ce5cd662"
def git(*args):
    return subprocess.check_output(["git", "-C", str(juce), *args], text=True).strip()
if git("rev-parse", "HEAD") != pin or git("status", "--porcelain", "--untracked-files=normal", "--ignore-submodules=none"):
    raise SystemExit("Expected unchanged pinned JUCE checkout")
# Exact Git blob IDs independently resolved from the complete pinned JUCE tree.
expected = {
    "LICENSE.md": "c8a384e8c70dd5dbef64f5b476f64a9896a04871",
    "modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt": "6598b81c885ef3638ef607b526098b0ab92b0e9a",
    "modules/juce_audio_processors_headless/format_types/VST3_SDK/base/LICENSE.txt": "6598b81c885ef3638ef607b526098b0ab92b0e9a",
    "modules/juce_audio_processors_headless/format_types/VST3_SDK/pluginterfaces/LICENSE.txt": "6598b81c885ef3638ef607b526098b0ab92b0e9a",
    "modules/juce_audio_processors_headless/format_types/VST3_SDK/public.sdk/LICENSE.txt": "6598b81c885ef3638ef607b526098b0ab92b0e9a",
    "modules/juce_core/zip/zlib/LICENSE": "3a09a35d890271eb2d230ea73bb5ce20aab98d57",
    "modules/juce_core/zip/zlib/README": "758cc50020dfefc53d518fd56072849cd5cbc9c7",
    "modules/juce_graphics/fonts/harfbuzz/COPYING": "1dd917e9f2e72167de69e3b5dadbc4e7db417da1",
    "modules/juce_graphics/image_formats/jpglib/README": "4ef5b73c56e4b3bab88243ab778a7fe94fc4c58d",
    "modules/juce_graphics/image_formats/jpglib/changes to libjpeg for JUCE.txt": "e7550e6582b4fdb2250bcb5ec4ad2a0851680550",
    "modules/juce_graphics/image_formats/pnglib/LICENSE": "e0c5b531cf548d608e911c43c577cd4ba9a1526e",
    "modules/juce_graphics/unicode/sheenbidi/LICENSE": "d645695673349e3947e8e5ae42332d0ac3164cd7"
}
# Preflight every required file against its actual pinned Git blob.
manifest = {}
contents = {}
for path, expected_blob in expected.items():
    src = juce / path
    if not src.is_file() or src.stat().st_size == 0:
        raise SystemExit("Required notice missing: " + path)
    blob = git("rev-parse", pin + ":" + path)
    if blob != expected_blob:
        raise SystemExit("Pinned notice blob mismatch: " + path)
    # Write canonical repository bytes, independent of Windows CRLF checkout.
    data = subprocess.check_output(["git", "-C", str(juce), "cat-file", "blob", blob])
    if not data or hashlib.sha1(("blob " + str(len(data)) + "\0").encode("ascii") + data).hexdigest() != blob:
        raise SystemExit("Canonical notice blob mismatch: " + path)
    if not same_text_bytes(src.read_bytes(), data):
        raise SystemExit("Working-tree notice content mismatch: " + path)
    contents[path] = data
    manifest[path] = {"git_blob": blob, "sha256": hashlib.sha256(data).hexdigest()}
dest.mkdir(parents=True, exist_ok=False)
for path, data in contents.items():
    target = dest / path
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(data)
    if hashlib.sha256(target.read_bytes()).hexdigest() != manifest[path]["sha256"]:
        raise SystemExit("Staged notice differs: " + path)
(dest / "NOTICE-MANIFEST.json").write_text(json.dumps({"juce_commit": pin, "files": manifest,
    "entitlement_verified": False, "complete_attribution_verified": False, "release_approved": False},
    indent=2) + "\n", encoding="utf-8")
print("Staged", len(expected), "known pinned notices; entitlement and full attribution review still required")
