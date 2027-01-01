#!/usr/bin/env python3
"""Prepare a private TU containing pinned pbkit and project-only optional HD target/queue leaves.
No edits in the selected SDK; no data from the title. Fail for other snapshots.
"""
import hashlib,json
from pathlib import Path
import sys
if len(sys.argv)!=3:raise SystemExit("usage: prepare-nxdk-hd720.py NXDK_DIR PRIVATE_OUTPUT_C")
sdk=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
if out==sdk or sdk in out.parents:raise SystemExit("refusing to write inside NXDK")
for name,want in (("pbkit.c","69984d6e98e246eaeeda183be6206f548a6df3603a66ef8794dc421551ad84b9"),
                 ("pbkit.h","769411036b1e50eb24c72f9aacd8dc3c0a9d718560dbf03c718770d8bca6c03e")):
 if hashlib.sha256((sdk/"lib/pbkit"/name).read_text().encode()).hexdigest()!=want:
  raise SystemExit("unrecognized pinned NXDK pbkit source; no HD build")
out.write_text('#include '+json.dumps((sdk/"lib/pbkit/pbkit.c").as_posix())+'\n#include "xbox/present_sdk_receipt.inl"\n#include "xbox/hd720_sdk.inl"\n')
