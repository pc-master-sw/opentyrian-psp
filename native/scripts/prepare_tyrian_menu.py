"""Apply the single audited help-buffer fix to a generated source copy.

The pinned dependency checkout stays pristine. Reject unexpected source so an
upstream update cannot silently receive an unreviewed textual patch.
"""
import argparse
import hashlib
import json
from pathlib import Path

OLD = "void JE_drawMainMenuHelpText(void)\n{\n\tchar tempStr[67];"
NEW = "void JE_drawMainMenuHelpText(void)\n{\n\tchar tempStr[sizeof(mainMenuHelp[0])];"
PINNED_SHA256 = "0ce28484581ed9c233e9c4f296faad71745e4448494830ea4e2e64181d9ccae9"

def prepare(source, destination):
    raw = source.read_bytes()
    text = raw.decode().replace("\r\n", "\n")
    if hashlib.sha256(text.encode()).hexdigest() != PINNED_SHA256 or text.count(OLD) != 1:
        raise ValueError("unexpected pinned game_menu.c: help-buffer patch must match once")
    patched = text.replace(OLD, NEW)
    destination.write_text(patched)
    destination.with_suffix(".provenance.json").write_text(json.dumps({
        "upstream_sha256": hashlib.sha256(raw).hexdigest(),
        "generated_sha256": hashlib.sha256(destination.read_bytes()).hexdigest(),
        "change": "copy 66-byte help rows into a buffer of exactly the same size",
        "evidence": "ASan global read past mainMenuHelp in JE_drawMainMenuHelpText",
    }, indent=2) + "\n")

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    prepare(args.source, args.destination)
