"""Follow each locked improving clade, with the paired no-challenger branch as control."""

import frontier_trials as ft
from frontier_actions import require
from repairs_race_grade import evaluate, histories, registered, run
from repairs_race_model import METHODS, SEED, keys
from survive_predict import read_rows
from turns_race_trace import Follow, summarize


def trace(root):
    plans, labels = registered(root)
    results, paid = histories(root, plans)
    pairs = evaluate(plans, labels, results, paid)
    obs = {
        (r["case"], r["arm"]): keys(r) for r in read_rows(root / "race/features.tsv")
    }
    records = []
    for c, qs in pairs.items():
        follower = Follow(ft.data(f"literal-{SEED}/{c}"))
        a = qs[0]["leader"]
        alone = follower.branch(paid[c, "leader"], a)
        for q, other in (qs, qs[::-1]):
            b = q["parent"]
            targets = obs[c, b]
            route = paid[c, "candidate-" + b]
            front = follower.branch(route, a)
            branch = follower.branch(route, b)
            check = alone[-1][1] - min(front[-1][1], branch[-1][1])
            require(
                check == q["margin"] and len(targets) == q["strict"],
                "inconsistent price or split count",
            )
            unique = targets - obs[c, a] - obs[c, other["parent"]]
            records.append(
                {
                    "case": c,
                    "leader": a,
                    "parent": b,
                    "count": len(targets),
                    "unique": len(unique),
                    "unique_retained": len(unique & branch[-1][2]),
                    "margin": check,
                    **summarize(targets, alone, front, branch),
                }
            )
    return {"follow": records, "uptake": uptake(plans, records)}


def uptake(plans, records):
    for method in ("both", "zero", "positive", *METHODS[2:]):
        if method == "both":
            rows = records
        elif method in ("zero", "positive"):
            rows = [r for r in records if bool(r["count"]) == (method == "positive")]
        else:
            rows = [
                r for r in records if r["parent"] == plans[r["case"], method]["parent"]
            ]
        yield {
            "method": method,
            "n": len(rows),
            "paid": sum(r["last"] > 2 for r in rows),
            **{
                k: sum(r[k] for r in rows)
                for k in (
                    "count",
                    "margin",
                    "offers",
                    "offered",
                    "witnessed",
                    "retained",
                    "exclusive",
                    "lost",
                    "leader_overlap",
                    "unique",
                    "unique_retained",
                )
            },
            "wins": sum(r["margin"] > 0 for r in rows),
            "winner_hit": sum(r["margin"] > 0 and bool(r["retained"]) for r in rows),
            "winner_exclusive": sum(
                r["margin"] > 0 and bool(r["exclusive"]) for r in rows
            ),
            "winner_unique": sum(
                r["margin"] > 0 and bool(r["unique_retained"]) for r in rows
            ),
        }


if __name__ == "__main__":
    run(trace)
