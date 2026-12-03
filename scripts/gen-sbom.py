#!/usr/bin/env python3
"""Write ptasm's software bill of materials (CycloneDX 1.6 JSON) from the
build files: the packages CMakeLists.txt fetches through CPM, the ANTLR
tool jar, and CPM itself.

Usage: gen-sbom.py            write docs/qualification/sbom.cdx.json
       gen-sbom.py --check    exit 1 if that file is out of date
"""

import json
import pathlib
import re
import sys
import uuid

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "docs" / "qualification" / "sbom.cdx.json"

# What each package is for, and its license. A package not listed here
# stops the script, so a new dependency can't go unrecorded.
KNOWN = {
    "antlr/antlr4": ("required", "BSD-3-Clause", "ANTLR 4 C++ runtime: the parsers of source and machine-file patterns"),
    "nlohmann/json": ("required", "MIT", "reads machine files"),
    "CLIUtils/CLI11": ("required", "BSD-3-Clause", "the command line"),
    "stlab/cpp-library": ("excluded", "BSL-1.0", "build only: CMake project setup"),
}
# Packages a CPM package fetches in turn, by that package's version.
TRANSITIVE = {
    ("stlab/cpp-library", "5.7.0"): [
        ("doctest/doctest", "2.5.3", "excluded", "MIT", "tests only: the unit-test framework"),
        ("jothepro/doxygen-awesome-css", "2.5.0", "excluded", "MIT",
         "the API documentation's theme only (the docs preset)"),
    ],
}


def cpm_packages(cmake):
    found = [(m[1], m[2]) for m in re.finditer(r'CPMAddPackage\("gh:([\w.-]+/[\w.-]+)@([\w.-]+)"\)', cmake)]
    for block in re.finditer(r"CPMAddPackage\(\s*\n(.*?)\n\)", cmake, re.S):
        repo = re.search(r"GITHUB_REPOSITORY\s+(\S+)", block[1])
        tag = re.search(r"GIT_TAG\s+(\S+)", block[1])
        if repo and tag:
            found.append((repo[1], tag[1]))
    return found


def component(name, version, scope, license_id, description, hashes=None, purl=None):
    entry = {
        "type": "library",
        "bom-ref": f"{name}@{version}",
        "name": name,
        "version": version,
        "description": description,
        "scope": scope,
        "licenses": [{"license": {"id": license_id}}],
        "purl": purl or f"pkg:github/{name}@{version}",
    }
    if hashes:
        entry["hashes"] = [{"alg": "SHA-256", "content": hashes}]
    return entry


def build():
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    cpm = (ROOT / "cmake" / "CPM.cmake").read_text(encoding="utf-8")
    version = re.search(r"set\(PTASM_VERSION ([\w.]+)\)", cmake)[1]
    components = []
    for name, tag in cpm_packages(cmake):
        if name not in KNOWN:
            sys.exit(f"gen-sbom.py: {name} isn't described; add it to KNOWN")
        scope, license_id, description = KNOWN[name]
        components.append(component(name, tag, scope, license_id, description))
        for sub in TRANSITIVE.get((name, tag), []):
            components.append(component(*sub))
        if name in {key[0] for key in TRANSITIVE} and (name, tag) not in TRANSITIVE:
            sys.exit(f"gen-sbom.py: what {name} {tag} fetches isn't described; update TRANSITIVE")
    jar_version = re.search(r'set\(ANTLR_JAR_VERSION "([\w.]+)"\)', cmake)[1]
    jar_hash = re.search(r'set\(ANTLR_JAR_SHA256 "([0-9a-f]+)"\)', cmake)[1]
    components.append(component("antlr/antlr4-complete.jar", jar_version, "excluded", "BSD-3-Clause",
                                "build only, when a grammar changes: generates the parsers, committed as source",
                                jar_hash, f"pkg:maven/org.antlr/antlr4@{jar_version}?classifier=complete"))
    cpm_version = re.search(r"set\(CPM_DOWNLOAD_VERSION ([\w.]+)\)", cpm)[1]
    cpm_hash = re.search(r'set\(CPM_HASH_SUM "([0-9a-f]+)"\)', cpm)[1]
    components.append(component("cpm-cmake/CPM.cmake", cpm_version, "excluded", "MIT",
                                "build only: fetches the packages above", cpm_hash))
    components.sort(key=lambda entry: entry["bom-ref"].lower())
    ptasm = f"ptasm@{version}"
    return {
        "bomFormat": "CycloneDX",
        "specVersion": "1.6",
        # The same for the same version: the file is generated, not dated.
        "serialNumber": f"urn:uuid:{uuid.uuid5(uuid.NAMESPACE_URL, 'ptasm-sbom/' + version)}",
        "version": 1,
        "metadata": {
            "component": {
                "type": "application",
                "bom-ref": ptasm,
                "name": "ptasm",
                "version": version,
                "description": "A table-driven assembler for custom CPUs",
                "licenses": [{"license": {"id": "MIT"}}],
            },
        },
        "components": components,
        "dependencies": [
            {"ref": ptasm, "dependsOn": [entry["bom-ref"] for entry in components if entry["scope"] == "required"]},
        ],
    }


def main():
    text = json.dumps(build(), indent=2) + "\n"
    if "--check" in sys.argv[1:]:
        if not OUT.exists() or OUT.read_text(encoding="utf-8") != text:
            sys.exit(f"{OUT.relative_to(ROOT)} is out of date: run scripts/gen-sbom.py")
        return
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    main()
