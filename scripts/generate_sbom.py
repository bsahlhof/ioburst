#!/usr/bin/env python3
"""Emit a minimal SPDX 2.3 SBOM for a source-only C release."""
import datetime
import json
import pathlib
import sys

if len(sys.argv) != 2:
    raise SystemExit("usage: generate_sbom.py OUTPUT_PATH")

document = {
    "spdxVersion": "SPDX-2.3",
    "dataLicense": "CC0-1.0",
    "SPDXID": "SPDXRef-DOCUMENT",
    "name": "ioburst-source",
    "documentNamespace": "https://github.com/ioburst/ioburst/sbom/" + datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ"),
    "creationInfo": {"created": datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z"), "creators": ["Tool: ioburst-sbom-generator"]},
    "packages": [{"SPDXID": "SPDXRef-Package-ioburst", "name": "ioburst", "downloadLocation": "NOASSERTION", "filesAnalyzed": False, "licenseConcluded": "Apache-2.0", "licenseDeclared": "Apache-2.0", "copyrightText": "NOASSERTION"}],
}
pathlib.Path(sys.argv[1]).write_text(json.dumps(document, indent=2) + "\n", encoding="utf-8")
