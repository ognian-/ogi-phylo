"""Frozen decisions for admission and the paid checkpoint."""

from hashlib import sha256

import numpy as np
from frontier_actions import require
from preserve_fit import evaluate
from repairs_race_late import designs
from repairs_race_model import select
from turns_race_model import ARMS, decision, fallback, forecast

SEED = 7719461
BASE = ("leader", "guarded", "double", "triple")
METHODS = (
    "fixed",
    "hold",
    "strict",
    "static",
    "dynamic",
    "residual",
    "quarter",
    "spectral",
    "shuffle",
    "forced2",
    "random",
)


def prepare(c, starts, trigger, models, bank, paid, bootstrap, fee):
    if trigger or len(paid) != 3:
        costs, labels, records = fallback(c, starts, trigger)
        root = next(r for r in records if r["method"] == "leader")
        return costs, labels, [{**root, "method": m} for m in BASE]
    costs, bids, _ = forecast(models, bank, c, paid, bootstrap, fee)
    first = bids[0]["leader"]
    alternatives = [q["parent"] for q in sorted(bids, key=lambda r: -r["linear"])]
    fallback_arm = select("guarded", bids, True)
    options = (
        [],
        [fallback_arm] if fallback_arm else [],
        alternatives[:1],
        alternatives,
    )
    return (
        costs,
        bids,
        [decision(c, m, ARMS, [first, *x]) for m, x in zip(BASE, options, strict=True)],
    )


def quotes(models, case, order, old, now):
    leader, *others = order
    raw = [designs(old[leader], old[b], now[leader], now[b], b) for b in others]
    pred = {k: evaluate(model, [r[k] for r in raw]) for k, model in models.items()}
    for i, b in enumerate(others):
        result = {
            "case": case,
            "leader": leader,
            "parent": b,
            "slot": i,
            "hold": raw[i]["absolute"][0],
            "strict": raw[i]["strict"],
        }
        for j, h in enumerate((6, 8)):
            base = pred["dynamic"]["linear"][i, j]
            for k, amount in (
                ("static", pred["static"]["linear"][i, j]),
                ("dynamic", base),
                ("residual", pred["dynamic"]["residual"][i, j]),
                ("quarter", base + 0.25 * (pred["dynamic"]["residual"][i, j] - base)),
                ("placebo", base + 0.25 * (pred["dynamic"]["shuffle"][i, j] - base)),
            ):
                require(np.isfinite(amount), "bad prediction")
                result[f"{k}{h}"] = float(result["hold"] + amount)
        yield result


def choices(case, rows):
    require(len(rows) == 2 and len({r["parent"] for r in rows}) == 2, "no alternative")

    def pick(name):
        return max(rows, key=lambda r: r[name])["parent"]

    direct = pick("dynamic8")
    strict = pick("strict")
    bit = sha256(f"{SEED}/{case}".encode()).digest()[0] % 2
    return {
        "fixed": rows[0]["parent"],
        "hold": pick("hold"),
        "strict": strict,
        "static": pick("static8"),
        "dynamic": direct,
        "residual": pick("residual8"),
        "quarter": pick("quarter8"),
        "spectral": pick("quarter8") if strict != direct else direct,
        "shuffle": pick("placebo8") if strict != direct else direct,
        "forced2": rows[1]["parent"],
        "random": rows[bit]["parent"],
    }
