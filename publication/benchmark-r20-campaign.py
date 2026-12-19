#!/usr/bin/env python3
"""Audit R20 campaign lineage and replay first and winning gains over R19."""

import argparse
import csv
import importlib.util
import json
from pathlib import Path
import sys
from types import SimpleNamespace


def reader(name):
    with name.open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("mode", choices=("comparison", "public"))
    parser.add_argument("--replay", type=Path, help="new directory for isolated receipts")
    parser.add_argument("--binary", type=Path, help="installed verifier that produced this mode")
    args = parser.parse_args()
    if bool(args.binary) != bool(args.replay):
        parser.error("--replay and --binary must be used together")
    sys.dont_write_bytecode = True
    here = Path(__file__).resolve().parent
    spec = importlib.util.spec_from_file_location("campaign", here / "benchmark-r19-campaign.py")
    campaign = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(campaign)
    root = args.archive.resolve(strict=True) / args.mode
    settings = SimpleNamespace(root=root, binary=args.binary, replay=args.replay)
    if args.replay:
        settings.binary = args.binary.resolve(strict=True)
        args.replay.mkdir(parents=True)
        sha = campaign.digest(settings.binary)
        (args.replay / "binary.sha256").write_text(f"{sha}  {settings.binary}\n")
    prior = reader(here / "R20-baseline.tsv")
    out = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    out.writerow(("panel case stage policy parent donor lower producer checks end_ns baseline first_gain "
                  "winner replay_work paid_n paid_d extra_n extra_d prime splits leaves proof_sha256 "
                  "trial pack_n pack_d start_pass passes restore_work rows survivors "
                  "branch_work branch_proved branch_timeout").split())
    for panel in ("cold", "repeat"):
        report = root / f"{panel}-report" / "runs.tsv"
        rows = reader(report)
        runs = {run["case"]: run for run in rows}
        campaign.require(len(rows) == len(runs) == 10 and set(runs) == {row["case"] for row in prior},
                         report, "ten distinct founders")
        for old in prior:
            case = old["case"]
            run = runs[case]
            if args.replay:
                campaign.require(sha == run["binary_sha256"], report, "executable hash")
            if run["status"] not in ("bounded", "optimal"):
                continue
            folder = root / panel / case / "solution"
            raw = json.loads((folder / "RUN.json").read_bytes())
            baseline = int(old[panel + "_lower"])
            for line in campaign.audit(case, panel, baseline, settings):
                stage = line[2]
                path = folder / ("certificate" if stage == raw["winner"] else f"step-{stage}")
                item = json.loads((path / "RESULT.json").read_bytes())
                for key in ("observations_sha256", "reference_sha256"):
                    campaign.require(run[key] == item[key], path, key)
                summary = raw["campaign"][stage]
                discovery = item.get("discovery", {})
                extra = [run["trial"], summary["pack_n"], summary["pack_d"],
                         discovery.get("start_pass"), discovery.get("passes"),
                         summary["restore_work"], summary["rows"], discovery.get("survivors"),
                         discovery.get("branch_work"), discovery.get("branch_proved"),
                         discovery.get("branch_timeout")]
                out.writerow("-" if v is None else v for v in (*line, *extra))


if __name__ == "__main__":
    main()
