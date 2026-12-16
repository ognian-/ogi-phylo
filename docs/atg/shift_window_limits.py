"""Credit completed window checkpoints affordable under common work caps."""

import argparse
from pathlib import Path

from frontier_actions import ledger, read, require, table
from shift_policy_audit import charges
from shift_policy_grade import prefix
from shift_window_grade import contrast
from survive_predict import read_rows


def grade(q):
    control = {
        r["case"]: r
        for r in read_rows(q / "survival/ordinary.tsv")
        if r["method"] == "ordinary"
    }
    rows = []
    for r in read_rows(q / "survival/rows.tsv"):
        case = r["case"]
        c = control[case]
        run = q / "survival" / case / r["mode"] / "run"
        events = ledger(run)
        commits = [e for e in events if e["event"] == "commit"]
        proofs = [e for e in events if e["event"] == "proof"]
        totals = charges(run, events, commits, read(run / "RESULT.json"), proofs)
        stages = [(int(r["before"]), 0, 0)]
        for idx, (e, cost) in enumerate(zip(commits, totals, strict=True)):
            if idx or len(commits) == 5:
                stages.append((e["total"], e["jobs"], cost + int(r["proposal_work"])))
        require(
            stages[-1] == (int(r["job8"]), 8, int(r["work"])), "mismatched final budget"
        )
        for cap in (16, 64, 256):
            old, j0, w0 = prefix(c, cap * 1000000)
            score, j, w = next(s for s in reversed(stages) if s[2] <= cap * 1000000)
            rows.append(
                {
                    "case": case,
                    "mode": r["mode"],
                    "millions": cap,
                    "ordinary": old,
                    "jobs0": j0,
                    "work0": w0,
                    "score": score,
                    "jobs": j,
                    "work": w,
                    "saving": old - score,
                }
            )
    out = q / "survival/limits.tsv"
    table(out, rows, check=out.exists())
    for cap in (16, 64, 256):
        for mode in ("window", "larger", "shift", "neutral"):
            group = [r for r in rows if r["millions"] == cap and r["mode"] == mode]
            print(
                cap,
                mode,
                sum(x["score"] for x in group),
                contrast([x["saving"] for x in group]),
                sum(x["jobs"] for x in group),
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    grade(cli.parse_args().archive.resolve())
