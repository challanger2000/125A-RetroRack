from copy import deepcopy
import json
from pathlib import Path
import sys

repo = Path("/workspace/retro-mda-ad2822/MDA-RetroRack")
sys.path.insert(0, str(repo / "tests"))
from verify_private_package import parse_moduleinfo

actual = Path("/workspace/scratch/mda-native/MdaRetroRack_artefacts/Release/VST3/125A MDA RetroRack.vst3/Contents/Resources/moduleinfo.json")
metadata = parse_moduleinfo(actual.read_bytes())
assert len(metadata["Classes"]) == 2

def encoded(item):
    return json.dumps(item).encode("utf-8")

def rejected(item):
    try:
        parse_moduleinfo(encoded(item))
    except ValueError:
        return True
    return False

changed_id = deepcopy(metadata)
known_id = changed_id["Classes"][0]["CID"]
changed_id["Classes"][0]["CID"] = ("1" if known_id[0] != "1" else "2") + known_id[1:]
assert not rejected(changed_id)
extra_class = deepcopy(metadata)
extra = deepcopy(metadata["Classes"][0])
extra["Category"] = "Unauthenticated class category"
extra["CID"] = "a" * 32
extra_class["Classes"].append(extra)
assert not rejected(extra_class)

duplicate = deepcopy(metadata)
duplicate["Classes"][0]["CID"] = duplicate["Classes"][1]["CID"]
assert rejected(duplicate)
wrong_version = deepcopy(metadata)
wrong_version["Version"] = "99.0.0"
assert rejected(wrong_version)
print("PACKAGE_MODULEINFO_SCOPE actual_older_fixture=accepted duplicate_CID=reject wrong_version=reject unique_wrong_CID=accepted extra_class=accepted")
