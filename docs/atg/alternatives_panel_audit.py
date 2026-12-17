"""Reconcile each witness, restart, imported profile, coordination and proof attempt."""

import argparse
from pathlib import Path
from unittest.mock import patch

import bundles_panel_audit as base
import preserve_reserve as reserve
from alternatives_panel_plan import ARMS, CASES
from construct_panel_donors import seal
from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree
from reach_panel_runs import pin
from survive_predict import read_rows


def audit(path, spec, previous):
    run = path / "run"
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    summary, states, moves, end = reserve.audit(
        path, {**spec, "admission": commits[0]["total"]}, previous
    )
    graph = native(Path(spec["source"]))
    leaves, *_ = parse_tree(graph, literal=True)
    by = {}
    for c in commits:
        checked_tree(
            run / c["snapshot"] / "witness.pb",
            (graph.reference, leaves),
            c["total"],
            c["ua"],
        )
        by[c["snapshot"]] = c["commit_sha256"]
    for proof in read(path / "check.stdout")["evidence"]:
        require(by[proof["snapshot"]] == proof["commit_sha256"], "wrong proof source")
    coord = [e for e in events if e["event"] == "coordinate"]
    extra = sum(e["work"] for e in coord)
    require(
        len(coord) == int(path.name == "step0" and path.parent.name == "shared")
        and all(e["mode"] == "complement" for e in coord)
        and read(run / "RESULT.json").get("coordinate_work", 0) == extra,
        "coordinator",
    )
    summary["work"] += extra
    summary["coordinate"] = extra
    for m in states:
        m["work"] += extra
    return summary, states, moves, end


def attempts(run, case, arm, step):
    proofs = [e for e in ledger(run) if e["event"] == "proof"]
    remain = 60_000_000
    for i, r in enumerate(proofs):
        charged = r["verify_work"]
        require(charged <= min(59_000_000, remain), "verification exceeded")
        yield {
            "case": case,
            "arm": arm,
            "segment": step,
            "snapshot": r["snapshot"],
            "index": i,
            "available": remain,
            "verified": int(r["verified"]),
            "lower": r["lower_bound"],
            "work": r["work"] + r["guide_work"],
            "verify_work": charged,
            "stop": r["stop"],
        }
        remain -= charged


def run(q, check):
    root = q / "panel"
    files = [
        Path(__file__),
        Path(base.__file__),
        Path(reserve.__file__),
        root / "roster.tsv",
    ]
    later = {(c, a): [] for c in CASES for a in ARMS}
    for label in ("prefix", "suffix"):
        lock = root / (label + "-start.json")
        pin(lock)
        files.extend([lock, root / (label + ".tsv")])
    for r in read_rows(root / "suffix.tsv"):
        later[r["case"], r["arm"]].append(r)
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    prefix = read_rows(root / "prefix.tsv")
    require(
        len(prefix) == len(CASES) * len(ARMS)
        and all(
            [r["segment"] for r in group] == ["step2", "tail4"]
            for group in later.values()
        ),
        "coverage",
    )
    with patch.object(base, "audit", audit):
        records = [
            base.detail(q, specs[r["case"]], r, later[r["case"], r["arm"]], False)
            for r in prefix
        ]
    proof_rows = []
    for c, s in specs.items():
        proof_rows.extend(attempts(Path(s["snapshot"]).parent, c, "initial", "initial"))
    for _, calls, _, _ in records:
        for call in calls:
            proof_rows.extend(
                attempts(
                    Path(call["folder"]) / "run",
                    call["case"],
                    call["arm"],
                    call["segment"],
                )
            )
    for i, name in enumerate(
        ("history", "segments", "checkpoints", "jobs", "attempts")
    ):
        path = root / (name + ".tsv")
        rows = (
            [r[0] for r in records]
            if not i
            else proof_rows
            if i == 4
            else [item for r in records for item in r[i]]
        )
        if not check and not path.exists():
            tmp = path.with_suffix(".part")
            table(tmp, rows)
            tmp.rename(path)
        table(path, rows, check=True)
        files.append(path)
        print(name, len(rows), digest(path), flush=True)
    seal(root / "audit.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
