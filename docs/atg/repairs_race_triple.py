"""Reconcile exploratory preservation of one additional branch at the four-job checkpoint."""

from collections import defaultdict

from alternatives_race_model import CASES
from frontier_actions import require
from reach_panel_runs import pin
from repairs_race_grade import interval, run
from survive_predict import read_rows


def validate(w):
    t = w / "panel/triple"
    for p in (
        w / "race/expand.json",
        w / "panel/live/summary.json",
        t / "summary.json",
    ):
        pin(p)
    fees = {r["case"]: int(r["fee"]) for r in read_rows(w / "panel/fees.tsv")}
    decisions = {r["case"]: r for r in read_rows(w / "race/expand.tsv")}
    calls = {q["folder"]: q for q in read_rows(t / "calls.tsv")}
    results = {(r["case"], r["method"]): r for r in read_rows(t / "results.tsv")}
    uses = defaultdict(list)
    for r in read_rows(t / "usages.tsv"):
        c, m = r["case"], r["method"]
        z = calls[r["folder"]]
        bill = int(z["work"])
        old = uses[c, m]
        prior = fees[c] + sum(int(y["work"]) for y in old)
        require(
            z["case"] == c
            and z["arm"] == r["arm"]
            and z["step"] == r["step"]
            and prior == int(r["before"])
            and int(r["after"]) == prior + bill
            and bill == int(r["bill"]) <= int(z["limit"]) == int(r["limit"])
            and prior + int(r["limit"]) <= 256000000,
            "trial payment",
        )
        old.append(z)
    require(
        set(uses)
        == set(results)
        == {(c, m) for c in CASES for m in ("double", "triple")},
        "incomplete control",
    )
    for (c, m), rs in uses.items():
        rr = results[c, m]
        require(
            int(rr["used"]) == fees[c] + sum(int(r["work"]) for r in rs)
            and max(int(r["lower"]) for r in rs) == int(rr["lower"])
            and min(int(r["score"]) for r in rs) == int(rr["score"])
            and any(
                r["witness"] == rr["witness"] and r["score"] == rr["score"] for r in rs
            )
            and any(
                r["proof"] == rr["proof"] and r["lower"] == rr["lower"] for r in rs
            ),
            "lost owner",
        )
    primary = {
        (r["case"], r["method"]): r for r in read_rows(w / "panel/live/results.tsv")
    }
    plans = []
    for c in CASES:
        double, triple = (results[c, m] for m in ("double", "triple"))
        if c not in decisions:
            require(
                double["defer"] == triple["defer"] == "1"
                and uses[c, "double"] == uses[c, "triple"],
                "trigger changed",
            )
            continue
        r = decisions[c]
        a, b, d = r["leader"], r["first"], r["last"]
        forced = primary[c, "candidate-" + b]
        require(
            all(
                double[k] == forced[k]
                for k in ("score", "lower", "used", "witness", "proof")
            ),
            "changed paired path",
        )
        require(
            double["continuation"].split(",") == [a, b]
            and triple["continuation"].split(",") == [a, b, d],
            "reordered arms",
        )

        def prefix(method, c=c, d=d):
            return [
                z
                for z in uses[c, method]
                if z["step"] in ("initial", "step0")
                or (z["step"] == "step2" and z["arm"] != d)
            ]

        common = prefix("double")
        require(
            common == prefix("triple")
            and int(r["remaining"])
            == 256000000 - fees[c] - sum(int(k["work"]) for k in common),
            "outcomes differ before decision",
        )
        long = [k for k in uses[c, "triple"] if k["step"] in ("step2", "tail4")]
        extra = [k for k in long if k["arm"] == d]
        paid_without = common + [k for k in long if k["arm"] != d]
        before = min(int(k["score"]) for k in paid_without)
        plans.append(
            {
                **{
                    k: r[k]
                    for k in (
                        "case",
                        "leader",
                        "first",
                        "last",
                        "safe",
                        "value",
                        "joint",
                    )
                },
                "both": int(double["score"]),
                "all": int(triple["score"]),
                "uplift": before - int(triple["score"]),
                "delay": before - int(double["score"]),
                "net": int(double["score"]) - int(triple["score"]),
                "proof_change": int(triple["lower"]) - int(double["lower"]),
                "difference": int(triple["used"]) - int(double["used"]),
                "additional": sum(int(k["work"]) for k in extra),
                "new_jobs": sum(int(k["jobs"]) for k in extra),
                "lost_jobs": int(double["jobs"])
                - int(triple["jobs"])
                + sum(int(k["jobs"]) for k in extra),
                "completion": int(
                    len(long) == 6 and all(int(k["complete"]) for k in long)
                ),
            }
        )
    return plans, results


def summary(plans, results):
    by = {p["case"]: p for p in plans}
    for method in ("double", "triple", "safe", "value", "joint"):
        cases = [
            c
            for c, r in by.items()
            if method == "triple" or (method != "double" and int(r[method]))
        ]
        chosen = {c: results[c, "triple" if c in cases else "double"] for c in CASES}
        yield {
            "method": method,
            "extra": len(cases),
            **{
                k: sum(int(r[k]) for r in chosen.values())
                for k in (
                    "score",
                    "lower",
                    "used",
                    "jobs",
                    "producer_work",
                    "verify_work",
                    "terminal",
                )
            },
            "max": max(int(r["used"]) for r in chosen.values()),
            **{
                k: sum(by[c][k] for c in cases)
                for k in (
                    "uplift",
                    "delay",
                    "proof_change",
                    "difference",
                    "additional",
                    "new_jobs",
                    "lost_jobs",
                    "completion",
                )
            },
            **interval([by[c]["net"] if c in cases else 0 for c in CASES]),
        }


def run_trial(w):
    plans, results = validate(w)
    return {"extension": plans, "expanded": summary(plans, results)}


if __name__ == "__main__":
    run(run_trial)
