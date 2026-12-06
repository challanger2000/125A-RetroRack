import csv
from pathlib import Path
import subprocess

project = Path("/workspace/retro-mda-audit/MDA-RetroRack")
deps = Path("/workspace/scratch/mda-deps")
vst2, vst3 = deps / "mda-vst2", deps / "vst3sdk/public.sdk"

def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args], text=True).strip()

def tree(repo, revision, path):
    return {entry.split("\t", 1)[1]:entry.split()[2]
            for entry in git(repo, "ls-tree", "-r", revision, path).splitlines()}

assert git(vst2,"rev-parse","FETCH_HEAD") == "66d0536c142af567bb2fe4f547aa61379faaca00"
original = tree(vst2,"FETCH_HEAD","mda-vst/src")
rows = [line.strip().split(maxsplit=1) for line in
        (project / "docs/ORIGINAL-FX-BLOB-MANIFEST.txt").read_text().splitlines()
        if line and not line.startswith("#")]
assert len(rows) == len({path for _,path in rows}) == 70
for blob, path in rows:
    assert original[path] == blob, path
print("VST2 70/70 Manifest-Blobs, 35 Effekte")

assert git(vst3,"rev-parse","HEAD") == "586dc5e6c8012c3e4b01c79389375cbe96bdb1da"
original = tree(vst3,"HEAD","samples/vst/mda-vst3/source")
assert original["samples/vst/mda-vst3/source/mdafactory.cpp"] == "828121188409588f4472fa698fd391ef667c9e51"
mapped = {blob:path for path,blob in original.items()}
with (project / "docs/FX-INVENTORY.csv").open() as fp:
    rows = list(csv.DictReader(fp))
assert len(rows) == len({row["key"] for row in rows}) == 30
for row in rows:
    for kind in ("processor","controller"):
        path = mapped[row[kind+"_cpp_blob"]]
        assert path.endswith(kind.title()+".cpp"), (row["key"],kind,path)
print("Steinberg SDK 60/60 Manifest-Blobs, 30 Effektpaare, 1/1 mda-Factory")
