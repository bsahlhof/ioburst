#!/usr/bin/env python3
"""Fail when GCC JSON coverage for ioburst falls below project thresholds."""
import argparse
import gzip
import json
import pathlib


parser = argparse.ArgumentParser()
parser.add_argument("report", type=pathlib.Path)
parser.add_argument("--line-threshold", type=float, required=True)
parser.add_argument("--branch-threshold", type=float, required=True)
args = parser.parse_args()

with gzip.open(args.report, "rt", encoding="utf-8") as report_file:
    report = json.load(report_file)

source = next((item for item in report["files"] if item["file"].endswith("src/ioburst.c")), None)
if source is None:
    raise SystemExit("coverage report does not contain src/ioburst.c")

lines = source["lines"]
line_percent = 100.0 * sum(line["count"] > 0 for line in lines) / len(lines)
branches = [branch for line in lines for branch in line["branches"]]
branch_percent = 100.0 * sum(branch["count"] > 0 for branch in branches) / len(branches)
print(f"line coverage: {line_percent:.2f}% ({sum(line['count'] > 0 for line in lines)}/{len(lines)})")
print(f"branch coverage: {branch_percent:.2f}% ({sum(branch['count'] > 0 for branch in branches)}/{len(branches)})")
if line_percent < args.line_threshold or branch_percent < args.branch_threshold:
    raise SystemExit("coverage threshold not met")
