from pathlib import Path
import re
import subprocess

product = Path("/workspace/retro-mda-audit/MDA-RetroRack")
original = Path("/workspace/scratch/mda-deps/mda-vst2")
revision = "66d0536c142af567bb2fe4f547aa61379faaca00"
def git(*args):
    return subprocess.check_output(["git", "-C", str(original), *args], text=True)
manifest = dict(
    tuple(reversed(line.split())) for line in
    (product / "docs/ORIGINAL-FX-BLOB-MANIFEST.txt").read_text().splitlines() if not line.startswith("#")
)
catalog = re.findall(r'\{Fx::(\w+),"([^"]+)",\{([^}]*)\}\}', (product/"src/Catalog.hpp").read_text())
differing = []
count = 0
for key, _, content in catalog:
    path = f'mda-vst/src/mda{key}{"!" if key=="RePsycho" else ""}.cpp'
    assert git("rev-parse", f"{revision}:{path}").strip() == manifest[path]
    src = git("show", f"{revision}:{path}")
    match = re.search(r'::getParameterName\([^)]*\)\s*\{(.*?)\n\}', src, re.DOTALL)
    assert match, key
    body = match.group(1)
    names = re.findall(r'\bcase\s+(?:_PARAM)?(\d+)\s*:\s*strcpy\s*\(\w+\s*,\s*"([^"]*)"\s*\)', body)
    default = re.search(r'\bdefault\s*:\s*strcpy\s*\(\w+\s*,\s*"([^"]*)"\s*\)', body)
    lookup = {int(k):v.strip().rstrip(":") for k,v in names}
    visible = re.findall(r'"([^"]+)"', content)
    if not visible:
        assert key == "SpecMeter" and all(not v for v in lookup.values())
        continue
    for lane, label in enumerate(visible):
        baseline = lookup.get(lane, default.group(1).strip().rstrip(":") if default else None)
        assert baseline is not None, (key, lane, body)
        if baseline != label:
            differing.append((key,lane,baseline,label))
        count += 1

assert len(catalog)==35 and count==211
assert all(x not in differing for x in [("Delay",4,"FX Mix","Fb Mix"),("ThruZero",3,"Feedback","DepthMod"),("ThruZero",4,"DepthMod","Feedback"),("MultiBand",12,"Process","Stereo")])
print(f"ORIGINAL_LABELS compared={count} matched={count-len(differing)} differing={len(differing)} pinned_processor_blobs={len(catalog)}")
for row in differing:
    print(*row, sep=" | ")
