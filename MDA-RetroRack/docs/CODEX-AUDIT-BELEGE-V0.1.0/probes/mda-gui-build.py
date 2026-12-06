from pathlib import Path
import shlex
import subprocess
import sys

workspace = Path("/workspace/scratch")
build = workspace / "mda-native"
target = build / "CMakeFiles/mda_gui_audit.dir"
probe = workspace / "mda-gui-independent"
mode = sys.argv[1]
source = probe.with_suffix(".cpp")
if len(sys.argv) > 2 and sys.argv[2] == "stock":
    probe = workspace / "mda-gui-stock"
    source = Path("/workspace/retro-mda-audit/MDA-RetroRack/tests/audit_gui_controls.cpp")
if mode == "compile":
    flags = {}
    for line in (target / "flags.make").read_text().splitlines():
        if line.startswith("CXX_"):
            key, value = line.split(" = ", 1)
            flags[key] = shlex.split(value)
    command = ["/usr/bin/c++"]
    for field in ("CXX_DEFINES", "CXX_INCLUDES", "CXX_FLAGS"):
        command.extend(flags[field])
    command += ["-I/workspace/retro-mda-audit/MDA-RetroRack/src/plugin", "-c",
        str(source), "-o", str(probe.with_suffix(".o"))]
elif mode == "link":
    args = shlex.split((target / "link.txt").read_text())
    output = args.index("-o")
    command = [args[0], str(probe.with_suffix(".o")), "-o", str(probe), *args[output+2:]]
    if mode == "link" and len(sys.argv) == 2:
        command.append("-lX11")
else:
    raise SystemExit("use compile or link")
subprocess.run(command, cwd=build, check=True)
