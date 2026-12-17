"""Score conditional work forecasts against fully purchased calls and real charge meters."""

from statistics import mean, median

from frontier_actions import require
from repairs_race_grade import evaluate, histories, registered, run
from repairs_race_model import RAW, UNIT


def score(actual, old, new, budget):
    margin = budget - actual
    return {
        "work": actual,
        "ordinary": old,
        "quote": new,
        "headroom": margin,
        "error": new - actual,
        "old_error": old - actual,
        "false_skip": int(new > budget >= actual),
        "old_false_skip": int(old > budget >= actual),
    }


def audit(w):
    plans, labels = registered(w)
    results, paid = histories(w, plans)
    pairs = evaluate(plans, labels, results, paid)
    records, summary = [], []
    for c, values in pairs.items():
        for q in values:
            b = q["parent"]
            called = paid[c, "candidate-" + b]
            actual = sum(
                int(r["work"]) for r in called if r["step"] in (*RAW, "terminal")
            )
            require(actual == q["used"] - (256 * UNIT - q["room"]), "mispriced prefix")
            forecast_ok = 0
            active = [r for r in called if r["step"] in RAW]
            for r in active:
                role = "leader" if r["arm"] == q["leader"] else "parent"
                forecast_ok += q[r["step"] + "_" + role + "_defer"] == int(
                    r["deferred"]
                )
            summary.append(
                {
                    "case": c,
                    "parent": b,
                    "room": q["room"],
                    "projected": q["projected"],
                    "cost": actual,
                    "mae": abs(q["projected"] - actual),
                    "horizon": q["horizon"],
                    "realized": 8
                    if q["full_work"] != ""
                    else 4
                    if q["first_work"] != ""
                    else 2,
                    "pred_terminal": q["terminal"],
                    "terminal": sum(
                        int(r["work"]) for r in called if r["step"] == "terminal"
                    ),
                    "calls": len(active),
                    "mode_correct": forecast_ok,
                    "any_defer": q["full_deferred"],
                    "jobs": q["jobs"],
                    "margin": q["margin"],
                }
            )
            predicted = 0
            for key, step in zip(("first", "full"), RAW, strict=True):
                predicted += q[step + "_parent"] + q[step + "_leader"]
                if q[key + "_work"] != "":
                    records.append(
                        {
                            "case": c,
                            "parent": b,
                            "stage": key,
                            "suppressed": q[key + "_deferred"],
                            **score(
                                q[key + "_work"],
                                q["deadline_" + key],
                                predicted,
                                q["room"],
                            ),
                        }
                    )
    return {"time": records, "lease": summary, "errors": errors(records)}


def errors(records):
    for stage in ("first", "full"):
        for mode in ("all", 0, 1):
            rows = [
                r
                for r in records
                if r["stage"] == stage and (mode == "all" or r["suppressed"] == mode)
            ]
            if not rows:
                continue
            yield {
                "stage": stage,
                "deferred": mode,
                "n": len(rows),
                "actual": mean(r["work"] for r in rows),
                **{
                    prefix + key: fn(r[prefix + "error"] for r in rows)
                    for prefix in ("old_", "")
                    for key, fn in [
                        ("bias", mean),
                        ("mae", lambda xs: mean(map(abs, xs))),
                        ("median_ae", lambda xs: median(map(abs, xs))),
                    ]
                },
                **{
                    k: sum(r[k] for r in rows) for k in ("old_false_skip", "false_skip")
                },
            }


if __name__ == "__main__":
    run(audit)
