"""Exploratory fresh proof on the two pairs with distinct active donor bytes."""

import argparse
from pathlib import Path

from frontier_actions import digest, require, table
from shift_policy_audit import inspect
from shift_policy_prefix import dispatch
from shift_temporal_report import read
from shift_temporal_tie import clades


def run(args):
    q = args.archive.resolve()
    data = {(r["case"], r["method"]): r for r in read(q / "active/history.tsv")}
    frozen = {r["case"]: r for r in read(q / "policy/roster.tsv")}
    selected = []
    for case in sorted(frozen):
        a, b = [data[case, k] for k in ("active", "active-wide")]
        require(a["arrival"] == b["arrival"], "unequal prices")
        if a["admission_sha"] != b["admission_sha"]:
            selected.append(case)
    require(selected == ["test-029", "test-054"], ("cohort", selected))
    out = []
    for case in selected:
        groups = []
        for method in ("active", "active-wide"):
            r = data[case, method]
            run = q / "active" / case / method / "run"
            final = run / r["terminal"]
            donor = run / "construct-000001.pb"
            groups.append((clades(donor), clades(final / "witness.pb")))
            require(
                digest(final / "witness.pb") == r["witness_sha"], "unverified owner"
            )
            root = q / "temporal/ties" / case / method
            spec = {
                **frozen[case],
                "snapshot": str(final),
                "commit": digest(final / "COMMIT.txt"),
                "literal": r["witness_sha"],
                "admission": r["score"],
            }
            calls = dispatch(
                root, q / "active-build/install", spec, args.cpu, args.check, [], 0
            )
            proof = inspect(root, spec, "ordinary", calls)
            require(proof["score"] == int(r["score"]), "cold drift")
            out.append(
                {
                    "case": case,
                    "method": method,
                    "price": r["arrival"],
                    "score": r["score"],
                    "live_lower": r["best_lower"],
                    "live_upper": r["best_upper"],
                    "lower": proof["best_lower"],
                    "upper": proof["best_upper"],
                    "live_work": r["work"],
                    "extra_work": proof["work"],
                    "receipt": proof["receipt"],
                }
            )
        for i, k in enumerate(("donor", "terminal")):
            for r in out[-2:]:
                r[k + "_clades_changed"] = len(groups[0][i] ^ groups[1][i])
    path = q / "temporal/tie.tsv"
    table(path, out, check=args.check or path.exists())
    print(path.read_text())


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpu", type=int, default=10)
    cli.add_argument("--check", action="store_true")
    run(cli.parse_args())
