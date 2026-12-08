from pathlib import Path
import hashlib
import json
import subprocess
import sys

repo = Path("/workspace/retro-mda-ad2822/MDA-RetroRack")
deps = Path("/workspace/scratch/mda-deps/JUCE")
base = Path(__file__).parent / "notices"
prefix = "modules/juce_graphics/fonts/harfbuzz/"
git = lambda *args: subprocess.check_output(["git", "-C", str(deps), *args])
pin = "dabd5ad13cd869cba41046947fffc8e5ce5cd662"
manifest = json.loads((base / "NOTICE-MANIFEST.json").read_bytes())
harfbuzz = {}
for item in git("ls-tree", "-r", "-z", pin, prefix).split(b"\0"):
    if not item:
        continue
    info, name = item.decode().split("\t", 1)
    mode, kind, object_id = info.split()
    assert mode == "100644" and kind == "blob"
    harfbuzz[name] = object_id
files = manifest["files"]
assert len(files) == 366 == len([p for p in base.rglob("*") if p.is_file()]) - 1
assert set(harfbuzz) == {name for name in files if name.startswith(prefix)} and len(harfbuzz) == 355
for name, record in files.items():
    data = (base / name).read_bytes()
    blob = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
    assert hashlib.sha256(data).hexdigest() == record["sha256"]
    assert git("rev-parse", pin + ":" + name).decode().strip() == blob == record["git_blob"]
assert sum((base / name).stat().st_size for name in harfbuzz) == 4867690
print("NOTICE_INVENTORY paths=366 pinned_blobs=366 harfbuzz_entries=355 harfbuzz_bytes=4867690 all_exact=1")
top_notice = repo / "docs/THIRD-PARTY-NOTICES.md"
import re
links = re.findall(r"\[[^\]]+\]\(([^):]+)\)", top_notice.read_text())
actual_package_names = {"THIRD-PARTY-NOTICES.md", "USER-GUIDE.md", "LICENSE-mda.txt"}
missing = sorted(set(links) - actual_package_names)
assert "../research/portable-pilot/LICENSE-mda.txt" in missing and "UPSTREAM-RESEARCH.md" in missing
print("PACKAGED_NOTICE_RELATIVE_LINKS unresolved=", missing)
