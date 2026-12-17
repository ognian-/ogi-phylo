"""Reconcile each imported grammar, all paid publication clocks and literal/proof owners."""

import argparse
from pathlib import Path

from bundles_panel_starts import ARMS, CASES, audit, folder
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def detail(q, spec, first, later, extended):
    case, arm = first["case"], first["arm"]
    before = Path(spec["snapshot"])
    value = int(spec["admission"])
    accrued = 0
    owner = int(spec["floor"] or 0)
    calls = []
    checkpoints = []
    jobs = []
    prices = {"case": case, "arm": arm, "start": value, "arrival": first["admission"]}
    for r in [first, *later]:
        segment = r.get("segment", "step0")
        path = folder(q, case, arm, segment)
        offset = int(r.get("offset", 0))
        require(
            path == Path(r["folder"])
            and digest(path / "check.stdout") == r["receipt"]
            and digest(path / "run/LEDGER.jsonl") == r["ledger"],
            "call pin",
        )
        require(
            r["initial_pin"] == digest(before / "COMMIT.txt") and offset == len(jobs),
            "wrong predecessor",
        )
        summary, states, moves, end = audit(path, spec, before)
        require(
            int(r["count"]) == len(moves)
            and value == summary["before"]
            and summary["score"] == int(r["score"])
            and digest(end / "COMMIT.txt") == r["end_pin"],
            "run outcome changed",
        )
        if not offset:
            require(
                int(first["work"]) == summary["work"]
                and int(first["arrival"]) == summary["admission"],
                "prefix price",
            )
        else:
            require(summary["admission"] == value, "late admission")
        call = {
            "case": case,
            "arm": arm,
            "segment": segment,
            "offset": offset,
            "folder": str(path),
        }
        calls.append(
            {
                **call,
                **summary,
                "solve_cpu": r["solve_cpu"],
                "check_cpu": r["check_cpu"],
                "rss_kib": r["rss_kib"],
                "receipt": r["receipt"],
                "ledger": r["ledger"],
            }
        )
        # The verifier may report a weak or missing endpoint after a later
        # improvement. Credit each verified publication at its own barrier.
        charges = {}
        seen = None
        for e in ledger(path / "run"):
            if e["event"] == "commit":
                seen = e["snapshot"]
                charges[seen] = []
            if e["event"] == "proof" and e["verified"] and e["lower_bound"] is not None:
                charges[seen].append((e["lower_bound"], e["dir"]))
        require(
            max((v for pairs in charges.values() for v, _ in pairs), default=None)
            == summary["lower"],
            "proof clock",
        )
        for state in states:
            proof, directory = max(charges[state["snapshot"]], default=(0, ""))
            pair = offset + state["jobs"]
            owner = max(owner, proof)
            require(owner <= state["price"], "inverted owner interval")
            checkpoints.append(
                {
                    **call,
                    **state,
                    "lower": proof or "",
                    "evidence": directory,
                    "arm_work": accrued + state["work"],
                    "pair": pair,
                }
            )
            if state["reason"] == "search":
                prices.update(
                    {
                        f"score{pair}": state["price"],
                        f"work{pair}": accrued + state["work"],
                        f"proof{pair}": owner or "",
                    }
                )
        jobs.extend(
            {**call, **move, "position": offset + move["job"]} for move in moves
        )
        accrued += summary["work"]
        value = summary["score"]
        before = end
    require(
        len(jobs) == (20 if extended else 8) and accrued == prices[f"work{len(jobs)}"],
        "incomplete history",
    )
    return prices, calls, checkpoints, jobs


def run(q, extended, check):
    root = q / "panel"
    prefix = read_rows(root / "prefix.tsv")
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    later = {(c, a): [] for c in CASES for a in ARMS}
    paths = [root / "prefix.tsv", Path(__file__)]
    for label in ["suffix", "long"] if extended else ["suffix"]:
        lock = root / (label + "-start.json")
        pin(lock)
        data = root / (label + ".tsv")
        paths.extend([lock, data])
        for r in read_rows(data):
            later[r["case"], r["arm"]].append(r)
    results = [
        detail(q, specs[r["case"]], r, later[r["case"], r["arm"]], extended)
        for r in prefix
    ]
    require(len(results) == len(CASES) * len(ARMS), "history coverage")
    for i, name in enumerate(("history", "segments", "checkpoints", "jobs")):
        path = root / (("long-" if extended else "") + name + ".tsv")
        data = (
            [r[0] for r in results]
            if not i
            else [item for group in results for item in group[i]]
        )
        if not check and not path.exists():
            temp = path.with_suffix(".part")
            table(temp, data)
            temp.rename(path)
        table(path, data, check=True)
        print(path.name, len(data), digest(path), flush=True)
        paths.append(path)
    seal(root / ("long-audit.json" if extended else "audit.json"), paths, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--long", action="store_true")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.long, a.check)
