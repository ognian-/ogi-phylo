"""Measure job-four opportunities, later physical uptake, and paid versus latent shifts."""

from pathlib import Path

import frontier_trials as ft
import numpy as np
from frontier_actions import require
from phase_tie_repair import snapshot
from stitches_race_grade import data, run
from stitches_race_model import SEED
from turns_race_trace import Follow

NAMES = (
    "hold",
    "strict",
    "static",
    "dynamic",
    "residual",
    "quarter",
    "placebo",
    "spectral",
    "shuffle",
)


def signal(q, m, h, disagree):
    if m in ("hold", "strict"):
        return q[m]
    if m in ("spectral", "shuffle"):
        m = ("quarter" if m == "spectral" else "placebo") if disagree else "dynamic"
    return q[m + str(h)]


def follow(pairs, tails, results, paid):
    records = []
    for c, qs in pairs.items():
        reader = Follow(ft.data(f"literal-{SEED}/{c}"))
        a = qs[0]["leader"]
        common = [r for r in paid[c, "fixed"] if r["step"] == "step2"]
        require(len(common) == 3, "full probe needed")
        best = min(int(r["score"]) for r in common)
        strict = {}
        for r in common:
            shape, _, price = snapshot(Path(r["witness"]))
            require(
                price == int(r["score"]) == reader.g.price(shape), "unmatched quote"
            )
            strict[r["arm"]] = reader.g.swaps(shape)
        for q, m in zip(qs, ("fixed", "forced2"), strict=True):
            b = q["parent"]
            donor = next(k for k in strict if k not in (a, b))
            route = paid[c, m]
            lead = reader.branch(route, a)
            branch = reader.branch(route, b)
            require(
                lead[1][0] == branch[1][0] == 4
                and q["hold"] == lead[1][1] - branch[1][1]
                and q["strict"] - q["hold"]
                == sum(strict[b].values()) - sum(strict[a].values()),
                "price or gain changed",
            )
            targets = set(strict[b])
            private = targets - set(strict[donor]) - set(strict[a])
            require(not targets & branch[1][2], "already present")
            acquired = set().union(
                *(s for k, _, _, offers in branch if k > 4 for s in offers)
            )
            witnessed = set().union(*(w for k, _, w, _ in branch if k > 4))
            retained = targets & branch[-1][2]
            kprice = {k: u for k, u, _, _ in lead}
            price = {k: u for k, u, _, _ in branch}
            value = min(best, lead[-1][1]) - int(results[c, m]["score"])
            require(
                value == max(0, min(best, lead[-1][1]) - branch[-1][1]),
                "unearned value",
            )
            row = {
                "case": c,
                "arm": b,
                "role": m,
                "common": best,
                "disagree": int(tails[c, "strict"] != tails[c, "dynamic"]),
                "count": len(targets),
                "private": len(private),
                "offered": len(targets & acquired),
                "witnessed": len(targets & witnessed),
                "retained": len(retained),
                "retained_private": len(private & retained),
                "gains": sum(strict[b].values()),
                "later_gain": branch[1][1] - branch[-1][1],
                "leader4": lead[1][1],
                "price4": branch[1][1],
                "leader_jobs": lead[-1][0],
                "paid_jobs": branch[-1][0],
                "tail_work": sum(
                    int(r["work"])
                    for r in route
                    if r["arm"] == b and r["step"] == "tail4"
                ),
                "value": value,
            }
            for h in (6, 8):
                viable = h in kprice and h in price
                row[f"leader{h}"] = kprice.get(h, "")
                row[f"price{h}"] = price.get(h, "")
                row[f"gap{h}"] = kprice[h] - price[h] if viable else ""
                row[f"value{h}"] = (
                    max(0, min(best, kprice[h]) - price[h]) if viable else ""
                )
            records.append(row)
    return records


def choose_stats(records, pairs):
    for x, y in zip(records[::2], records[1::2], strict=True):
        c = x["case"]
        require(y["case"] == c and x["common"] == y["common"], "unmatched pair")
        q, u = pairs[c]
        require(
            q["parent"] == x["arm"] and u["parent"] == y["arm"], "different direction"
        )
        for h in (6, 8):
            if x[f"gap{h}"] == "" or y[f"gap{h}"] == "":
                continue
            require(x[f"leader{h}"] == y[f"leader{h}"], "different leader")
            yield {
                "case": c,
                "horizon": h,
                "disagree": x["disagree"],
                "gain0": x[f"value{h}"],
                "gain1": y[f"value{h}"],
                "utility": x[f"value{h}"] - y[f"value{h}"],
                "gap": x[f"gap{h}"] - y[f"gap{h}"],
                **{
                    m: signal(q, m, h, x["disagree"]) - signal(u, m, h, x["disagree"])
                    for m in NAMES
                },
            }


def compare(contrasts):
    for h in (6, 8):
        for scope in ("all", "agree", "disagree"):
            rows = [
                r
                for r in contrasts
                if r["horizon"] == h
                and (scope == "all" or bool(r["disagree"]) == (scope == "disagree"))
            ]
            if not rows:
                continue
            for m in NAMES:
                score = np.array([r[m] for r in rows])
                signed = np.array([r["gap"] for r in rows])
                net = np.array([r["utility"] for r in rows])
                base = np.array([r["dynamic"] for r in rows])
                error = signed - base
                delta = score - base
                yield {
                    "horizon": h,
                    "scope": scope,
                    "model": m,
                    "n": len(rows),
                    "raw": int((signed != 0).sum()),
                    "raw_right": int((signed * score > 0).sum()),
                    "raw_tied": int(((signed != 0) & (score == 0)).sum()),
                    "exposed": int((net != 0).sum()),
                    "correct": int((score * net > 0).sum()),
                    "tie": int(((net != 0) & (score == 0)).sum()),
                    "regret": int(np.maximum(0, np.where(score < 0, net, -net)).sum()),
                    "mae": float(np.abs(score - signed).mean()),
                    "dot": float(error @ delta),
                    "energy": float(delta @ delta),
                    "improvement": float(2 * error @ delta - delta @ delta),
                }


def uptake(rows, tails):
    for m in (
        "both",
        "fixed",
        "forced2",
        "hold",
        "strict",
        "static",
        "dynamic",
        "residual",
        "spectral",
        "shuffle",
    ):
        batch = [
            r
            for r in rows
            if m == "both" or tails[r["case"], m].endswith("," + r["arm"])
        ]
        yield {
            "method": m,
            "n": len(batch),
            "paid": sum(r["paid_jobs"] > 4 for r in batch),
            **{
                k: sum(r[k] for r in batch)
                for k in (
                    "count",
                    "private",
                    "offered",
                    "witnessed",
                    "retained",
                    "retained_private",
                    "gains",
                    "later_gain",
                    "tail_work",
                    "value",
                )
            },
            "wins": sum(r["value"] > 0 for r in batch),
            "hit": sum(r["value"] > 0 and bool(r["retained"]) for r in batch),
            "unique": sum(
                r["value"] > 0 and bool(r["retained_private"]) for r in batch
            ),
        }


def trace(s):
    _, tails, pairs, _, results, paid = data(s)
    rows = follow(pairs, tails, results, paid)
    paired = list(choose_stats(rows, pairs))
    return {
        "follow": rows,
        "contrasts": paired,
        "ranking": compare(paired),
        "uptake": uptake(rows, tails),
    }


if __name__ == "__main__":
    run(trace)
