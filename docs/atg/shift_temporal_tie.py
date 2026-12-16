"""Exploratory paired continuation for equal-price physical donors that differ."""

import argparse
from pathlib import Path

from construct_panel_snapshots import tree
from construct_policy_audit import audit
from construct_policy_run import files
from frontier_actions import digest, require, table
from shift_policy_audit import inspect
from shift_policy_plan import PLAN
from shift_policy_prefix import dispatch
from shift_policy_run import POS
from shift_temporal_report import read as rows


def clades(path):
    shape = tree(path)[0]
    groups = set()

    def leaves(t):
        if isinstance(t, str):
            return frozenset([t])
        group = frozenset.union(*(leaves(u) for u in t))
        groups.add(group)
        return group

    leaves(shape)
    return groups


def arm(q, row, mode, cpu, check, timing):
    root = q / "temporal/tie"
    install = q / "band/install"
    snap = Path(row["snapshot"])
    spec = {
        "case": row["case"],
        "candidate_id": "hold",
        "seed": str(PLAN["seed"]),
        "source": row["source"],
        "snapshot": str(snap),
        "commit": digest(snap / "COMMIT.txt"),
        "literal": row["sha256"],
        "source_sha": digest(Path(row["source"])),
        "four": row["job4"],
        "spread": "",
    }
    branch = files(root, spec, mode)
    prefix = dispatch(branch, install, spec, cpu, check, ["--construct", mode], 0)
    info = audit(root, spec, mode, prefix)
    donor = branch / "run/construct-000000.pb"
    require(
        digest(donor) == digest(q / "temporal/donors" / row["case"] / (mode + ".pb")),
        "changed donor",
    )
    admission = branch / "run" / info["admission"]
    spec.update(
        {
            "snapshot": str(admission),
            "commit": digest(admission / "COMMIT.txt"),
            "literal": info["witness_sha"],
            "admission": info["arrival"],
            "alignment": info["alignment"],
            "reference": info["reference"],
        }
    )
    suffix = "" if timing == "ordinary" else "-" + timing
    restart = branch / ("restart" + suffix)
    opts = ["--paths-after", POS[timing]]
    result = inspect(
        restart, spec, timing, dispatch(restart, install, spec, cpu, check, opts, 4)
    )
    require(result["rounds"] == 4 and result["jobs"] == 8, "incomplete comparison")
    end = restart / "run" / result["terminal"]
    spec.update(
        {
            "snapshot": str(end),
            "commit": digest(end / "COMMIT.txt"),
            "literal": result["witness_sha"],
            "admission": result["score"],
        }
    )
    certify = branch / ("terminal-proof" + suffix)
    proof = inspect(
        certify, spec, "ordinary", dispatch(certify, install, spec, cpu, check, [], 0)
    )
    require(proof["score"] == result["score"], "terminal fresh owner")
    return {
        "case": row["case"],
        "mode": mode,
        "four": info["four"],
        "donor": info["donor"],
        "price": info["arrival"],
        "admit_lower": info["best_lower"],
        "admit_upper": info["best_upper"],
        "admit_work": info["work"],
        "proposal": info["construct_work"],
        **{f"job{2 * i}": result[f"search{i}"] for i in range(1, 5)},
        "restart_lower": result["best_lower"],
        "restart_upper": result["best_upper"],
        "restart_work": result["work"],
        "producer": result["producer_work"],
        "jobs": result["producers"],
        "end_lower": proof["best_lower"],
        "end_upper": proof["best_upper"],
        "end_work": proof["work"],
        "total_work": info["work"] + result["work"] + proof["work"],
        "prefix_receipt": info["receipt"],
        "restart_receipt": result["receipt"],
        "end_receipt": proof["receipt"],
    }, (donor, admission / "witness.pb", end / "witness.pb")


def run(args):
    q = args.archive.resolve()
    data = {(r["case"], r["policy"]): r for r in rows(q / "temporal/physical.tsv")}
    tied = [
        key.split("/")[1]
        for (key, m), r in data.items()
        if m == "wide"
        and r["sha256"] != data[key, "band"]["sha256"]
        and r["terminal"] == data[key, "band"]["terminal"]
    ]
    require(tied == ["test-018"], "unexpected retrospective sample")
    (case,) = [r for r in rows(q / "panel/snapshots.tsv") if r["case"] in tied]
    result = []
    witnesses = []
    for mode in ("wide", "band"):
        stats, paths = arm(q, case, mode, args.cpu, args.check, args.timing)
        result.append(stats)
        witnesses.append(paths)
    for k, (a, b) in zip(
        ("donor", "admit", "end"), zip(*witnesses, strict=True), strict=True
    ):
        ca, cb = clades(a), clades(b)
        for r in result:
            r[k + "_clades_changed"] = len(ca ^ cb)
            r[k + "_order_changed"] = int(tree(a)[0] != tree(b)[0])
    file = "results" if args.timing == "ordinary" else "results-" + args.timing
    path = q / "temporal/tie" / (file + ".tsv")
    table(path, result, check=args.check or path.exists())
    print(path.read_text())


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpu", type=int, default=13)
    cli.add_argument("--timing", choices=POS, default="ordinary")
    cli.add_argument("--check", action="store_true")
    run(cli.parse_args())
