"""Reconcile the E4 disputed union. Entry point is flow_confirm_actions_run.py."""

import json
from concurrent.futures import ProcessPoolExecutor

import geo_actions_grade as audit
from frontier_actions import digest, read, require, table, write
from survive_actions import search

MEASURES = (
    "action",
    "arrival",
    "search1",
    "search2",
    "search3",
    "search4",
    "literal",
    "floor",
    "upper",
    "gap",
    "work",
)


def pairs(plan, rows):
    """The same submission has zero paired change even when no run is needed."""
    measured = {(r["case"], r["candidate_id"]): r for r in rows}
    require(len(rows) == len(measured) == len(plan["jobs"]), "row coverage")
    for case, choices in sorted(plan["choices"].items()):
        observed = case in plan["disputed"]
        direct = choices["direct"]
        a = measured.get((case, direct))
        for model, cid in choices.items():
            b = measured.get((case, cid))
            require((a is not None) == (b is not None) == observed, "missing branch")
            if observed:
                require(
                    a["prefix_sha"] == b["prefix_sha"] and a["prefix"] == b["prefix"],
                    "different prefixes",
                )
            else:
                require(cid == direct, "unmeasured disagreement")
            yield {
                "case": case,
                "model": model,
                "candidate_id": cid,
                "direct_id": direct,
                "measured": int(observed),
                "different": int(cid != direct),
                "literal": b["literal"] if observed else None,
                "direct_literal": a["literal"] if observed else None,
                "work": b["work"] if observed else None,
                "direct_work": a["work"] if observed else None,
                **{f + "_saved": a[f] - b[f] if observed else 0 for f in MEASURES},
            }


def analyze(base, plan, full, workers, check):
    out = base / "actions"
    folder = out / "held"
    require(json.loads(json.dumps(plan)) == read(folder / "PLAN.json"), "changed plan")
    require(digest(folder / "driver.py") == plan["driver"], "driver pin")
    pin = digest(folder / "PLAN.json")
    audit.fields(
        read(folder / "SEALED.json"),
        {"plan": pin, "attempted": len(plan["jobs"]), "failed": 0},
        "incomplete launch",
    )
    jobs = (job for job in audit.packets(base, folder, full) if job[1] in plan["jobs"])
    with ProcessPoolExecutor(max_workers=workers) as pool:
        rows = list(pool.map(audit.grade, jobs, chunksize=2))
    matching = list(pairs(plan, rows))
    table(out / "held.tsv", rows, check)
    search(folder, check)
    table(out / "pairs.tsv", matching, check)
    summary = {
        "rows": len(rows),
        "founders": len(plan["disputed"]),
        "cases": len(plan["choices"]),
        "errors": 0,
        "plan": pin,
        "choices": digest(folder / "choices.tsv"),
        "table": digest(out / "held.tsv"),
        "search": digest(out / "search.tsv"),
        "pairs": digest(out / "pairs.tsv"),
        "sums": {
            k: sum(r[k] for r in rows)
            for k in (
                "proofs",
                "attempts",
                "searches",
                "donors",
                "accepted",
                "installed",
                "next_accepted",
                "work",
            )
        },
    }
    if check:
        require(summary == read(folder / "SUMMARY.json"), "changed grades")
    else:
        write(folder / "SUMMARY.json", summary)
    print(summary)
    for model in ("svd1541", "raw1541"):
        entries = [r for r in matching if r["model"] == model]
        saved = [r["literal_saved"] for r in entries]
        print(
            model,
            "disagreements",
            sum(r["different"] for r in entries),
            "total saved",
            sum(saved),
            "wins",
            sum(d > 0 for d in saved),
            "losses",
            sum(d < 0 for d in saved),
            "work saved",
            sum(r["work_saved"] for r in entries),
        )
