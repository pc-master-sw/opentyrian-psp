"""Snapshot the existing licensed DOSBox PSP OPL component, preserving baseline."""
import hashlib
import json
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
out=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/"out/fmopl"
out.mkdir(parents=True,exist_ok=True)
if not (ROOT.parent/"src/hardware/fmopl.c").exists():
    # Corresponding-source packages contain the exact verified snapshot.
    pinned=json.loads((out/"provenance.json").read_text())
    for name,entry in pinned["files"].items():
        if hashlib.sha256((out/name).read_bytes()).hexdigest()!=entry["snapshot_sha256"]:
            raise RuntimeError("archived FMOPL snapshot differs from its provenance")
    print(out); raise SystemExit(0)
manifest={"license":"GPL-2.0-or-later (ScummVM/Satoh notices preserved)","origin":"existing DOSBox PSP source component","files":{}}
for name in ("fmopl.c","fmopl.h"):
    source=ROOT.parent/"src/hardware"/name
    raw=source.read_bytes(); text=raw.decode()
    if name=="fmopl.c":
        if text.count("(-0x8000<<OPL_OUTSB)")!=1: raise RuntimeError("review OPL_MINOUT declaration")
        # Same mathematical value; avoid shifting a negative signed operand.
        text=text.replace("(-0x8000<<OPL_OUTSB)","(-(0x8000<<OPL_OUTSB))")
        if text.count("int(pom / EG_STEP)")!=1: raise RuntimeError("review C++ cast")
        text=text.replace("int(pom / EG_STEP)","(int)(pom / EG_STEP)")
    (out/name).write_text(text)
    manifest["files"][name]={"original_sha256":hashlib.sha256(raw).hexdigest(),"snapshot_sha256":hashlib.sha256((out/name).read_bytes()).hexdigest()}
manifest["change"]="OPL_MINOUT constant: -(positive shift); C++ functional cast -> C cast; no numerical approximation"
(out/"provenance.json").write_text(json.dumps(manifest,indent=2)+"\n")
print(out)
