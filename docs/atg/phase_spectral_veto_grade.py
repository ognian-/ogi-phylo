"""Measure the frozen one-call alternatives after the native ledger closes."""

import argparse
import json
from pathlib import Path

import geo_panel as ep
import next_paid_menu as ledger
from directed_geometry import check
from phase_spectral import METHODS
from survive_predict import read_rows


def grade(q, verify):
    root = q / "spectral/veto"
    lock = json.loads((root / "freeze.json").read_bytes())
    ep.require_pins(root, lock["files"])
    ep.require_pins(ep.SOURCE, lock["sources"])
    ep.require_pins(q / "policy", lock["inputs"])
    ledger.label(q, 64)
    results = {(r["case"], r["candidate_id"]): r for r in read_rows(q / ledger.LEDGER)}
    rows = read_rows(root / "choices.tsv")
    summary, changes = [], []
    for m in ("proof", *METHODS):
        selected = [r for r in rows if r["method"] == m]
        check(len(selected) == len({r["case"] for r in selected}) == 64, "scope")
        calls = [results[r["case"], r["choice"]] for r in selected]
        summary.append(
            {
                "method": m,
                "changed": sum(r["choice"] != r["base"] for r in selected),
                "score": sum(int(r["score"]) for r in calls),
                "proofs": sum(bool(r["floor"]) for r in calls),
                "work": sum(int(r["work"]) for r in calls),
            }
        )
        for choice, new in zip(selected, calls, strict=True):
            if choice["choice"] != choice["base"]:
                old = results[choice["case"], choice["base"]]
                changes.append(
                    {
                        **choice,
                        "old_score": old["score"],
                        "new_score": new["score"],
                        "old_floor": old["floor"],
                        "new_floor": new["floor"],
                        "work_change": int(new["work"]) - int(old["work"]),
                    }
                )
    files = {"summary.tsv": ep.tsv(summary), "changes.tsv": ep.tsv(changes)}
    files["report.json"] = ep.encode(
        {
            "inputs": ep.pins(q, [ledger.LEDGER, "spectral/veto/freeze.json"]),
            "sources": ep.pins(
                ep.SOURCE, ["phase_spectral_veto_grade.py", "next_paid_menu.py"]
            ),
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(root, files, verify)
    print(files["summary.tsv"].decode(), files["changes.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check)
