#!/usr/bin/env python3
"""Validate every machines/*.json CPU config against machines/machine_schema.json, and each
<CPU>.system.json against machines/system_schema.json, each <board>.board.json against
machines/board_schema.json and devices.json against machines/devices_schema.json (structure only;
ptasm checks cross-references when it loads a file).

Exits 77 (ctest's skip code here) when the jsonschema module is missing.
"""
import json
import pathlib
import sys

try:
    import jsonschema
except ImportError:
    print("jsonschema not installed -- skipping machine file schema check")
    sys.exit(77)

MACHINES = pathlib.Path(__file__).resolve().parent.parent / "machines"
SCHEMA = MACHINES / "machine_schema.json"
SYSTEM_SCHEMA = MACHINES / "system_schema.json"  # for <CPU>.system.json (plan 0.3:E1.T1)
BOARD_SCHEMA = MACHINES / "board_schema.json"  # for <board>.board.json (plan 0.3:E1.T3)
DEVICES_SCHEMA = MACHINES / "devices_schema.json"  # for devices.json

validator = jsonschema.Draft202012Validator(json.loads(SCHEMA.read_text()))
system_validator = jsonschema.Draft202012Validator(json.loads(SYSTEM_SCHEMA.read_text()))
board_validator = jsonschema.Draft202012Validator(json.loads(BOARD_SCHEMA.read_text()))
devices_validator = jsonschema.Draft202012Validator(json.loads(DEVICES_SCHEMA.read_text()))
failed = False
for path in sorted(MACHINES.glob("*.json")):
    if path.name.endswith("_schema.json"):
        continue
    if path.name.endswith(".system.json"):
        checker = system_validator
    elif path.name.endswith(".board.json"):
        checker = board_validator
    elif path.name == "devices.json":
        checker = devices_validator
    else:
        checker = validator
    for error in checker.iter_errors(json.loads(path.read_text())):
        failed = True
        location = "/".join(str(part) for part in error.absolute_path) or "(top level)"
        print(f"{path.name}: {location}: {error.message}")
sys.exit(1 if failed else 0)
