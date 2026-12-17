"""Supplement exact verifier depletion with explicit unsuccessful status, preserving both rosters."""

import argparse
from pathlib import Path
from unittest.mock import patch

import preserve_live as live
import preserve_reserve as reserve
from alternatives_panel_final import LIMIT, PRODUCTION, charge, routes
from alternatives_panel_order import inputs
from alternatives_panel_plan import ARMS
from alternatives_panel_rescue import GUARDS, acquire, cases
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require, table
from reach_panel_runs import pin
from response_schedule import save
from survive_predict import read_rows


def unresolved(spec):
    return not spec["floor"] and any(
        e["event"] == "proof" and e["stop"] == "verification_unresolved"
        for e in ledger(Path(spec["snapshot"]).parent)
    )


def run(q, cpu, check):
    root = q / "panel"
    base = root / "rescue"
    pin(base / "audit.json")
    out = base / "status"
    out.mkdir(exist_ok=True)
    literal = {s["case"] for s in cases(q)}
    chosen = [s for s in read_rows(root / "roster.tsv") if unresolved(s)]
    require(literal.issubset({s["case"] for s in chosen}), "trigger sets differ")
    extra = [s for s in chosen if s["case"] not in literal]
    save(
        out / "plan.json",
        {
            "base": sorted(literal),
            "supplement": [s["case"] for s in extra],
            "trigger": "No initial lower and verification_unresolved in the bootstrap. This includes work counters that stopped just below the ceiling.",
        },
        check,
    )
    seal(
        out / "start.json",
        [
            Path(__file__),
            Path(__file__).with_name("alternatives_panel_final.py"),
            base / "audit.json",
            out / "plan.json",
        ],
        check,
    )
    offers = {(r["case"], r["method"]): r for r in read_rows(q / "paired/offers.tsv")}
    original = inputs(root)
    old = {k: r[0] for k, r in original.items()}
    segments = []
    checkpoints = []
    results = []
    attempts = {}
    for spec in extra:
        c = spec["case"]
        supplement = {k: {} for k in GUARDS}
        for guard, (first, purse) in GUARDS.items():
            with (
                patch.object(reserve.guard, "PURSE", purse),
                patch.object(reserve, "FIRST", first),
                patch.object(live, "call", reserve.reserve),
                patch.object(live, "audit", reserve.audit),
            ):
                for a in ARMS:
                    for r in acquire(q, out, spec, a, guard, offers, old, cpu, check):
                        states = [
                            {**m, "evidence": m["proof"] if m["lower"] else ""}
                            for m in r.pop("states")
                        ]
                        segments.append(r)
                        checkpoints.extend(
                            {
                                **{
                                    k: r[k] for k in ("case", "arm", "segment", "guard")
                                },
                                **s,
                            }
                            for s in states
                        )
                        supplement[guard][c, a, r["segment"]] = r, states
        for name, d in routes(root, spec, original, supplement):
            source = Path(d["witness"])
            sha = digest(source)
            for work in (0, *PRODUCTION):
                old_bound = int(d["lower"] or 0)
                final = bill = 0
                proof = d["proof"]
                if work:
                    key = c, sha, work
                    if key not in attempts:
                        attempts[key] = charge(
                            q,
                            out / "final" / c / sha / str(work),
                            spec,
                            source,
                            d["score"],
                            work,
                            cpu,
                            check,
                        )
                    row = attempts[key]
                    final = int(row["lower"] or 0)
                    bill = row["bill"]
                    if final > old_bound:
                        proof = row["proof"]
                require(
                    d["used"] + bill <= LIMIT and max(old_bound, final) <= d["score"],
                    "status terminal overrun",
                )
                results.append(
                    {
                        "case": c,
                        "mode": name,
                        "cap": work,
                        "price": d["score"],
                        "witness": str(source),
                        "jobs": d["jobs"],
                        "before": old_bound or "",
                        "new": final or "",
                        "lower": max(old_bound, final) or "",
                        "proof": proof,
                        "search": d["used"],
                        "charge": bill,
                        "work": d["used"] + bill,
                    }
                )
    files = [out / "start.json"]
    for k, data in (
        ("segments", segments),
        ("checkpoints", checkpoints),
        ("routes", results),
        ("literal", list(attempts.values())),
    ):
        file = out / (k + ".tsv")
        table(file, data, check=check or file.exists())
        files.append(file)
        print(k, len(data), digest(file), flush=True)
    seal(out / "audit.json", files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpu", type=int, default=0)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.cpu, args.check)
