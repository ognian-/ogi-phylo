"""Resolve affordability under a specific proof policy, then forecast paid gains by horizon."""

import json

import numpy as np
from frontier_actions import require
from preserve_fit import evaluate, fit
from survive_predict import read_rows
from turns_race_model import ARMS, decision
from turns_race_model import fallback as partial
from turns_race_model import forecast as retained
from turns_race_model import load as baseline
from turns_race_model import opening as previous_opening

SEED = 7719459
CAP = 256
METHODS = (
    "single",
    "leader",
    "price",
    "price-rank",
    "linear",
    "strict",
    "strict-linear",
    "strict-full",
    "guarded",
    "mode",
    "temporal",
    "spectral",
    "shuffle",
)
UNIT = 1000000
MINIMUM = 12 * UNIT
RAW = ("step2", "tail4")


def prior(w):
    return w.parent / "atg-turns.jvVVmx1v"


def opening(w, row):
    return previous_opening(w, row)


def keys(a):
    return {int(x) for x in a["strict_keys"].split(",") if x}


def observations(paid, q):
    a = paid[q["leader"]]
    b = paid[q["parent"]]
    other = next(v for k, v in paid.items() if k not in (q["leader"], q["parent"]))
    x, y, z = keys(a), keys(b), keys(other)
    require(
        len(x) == a["strict"] and len(y) == b["strict"], "lost future opportunities"
    )
    delta = np.array(a["blocks"]) - np.array(b["blocks"])
    return [
        q["gap"],
        q["linear"],
        q["room"] / UNIT,
        q["deadline_first"] / UNIT,
        len(x),
        len(y),
        len(y - x),
        len(y - x - z),
        len(x & y),
        len(z & y),
        len(y) - len(x),
        a["j2"],
        b["j2"],
        len(x - y),
        b["j2"] - b["j1"],
        b["sum_gain"],
        b["max_gain"],
        a["sum_gain"],
        b["score"] - b["max_gain"] - a["score"],
        b["nodes"] - a["nodes"],
        b["nodes"],
        b["edges"] - b["nodes"],
        b["chart_work"] / UNIT,
        b["work"] / UNIT,
        b["verify_work"] / UNIT,
        np.abs(delta).sum(),
        np.count_nonzero(delta),
        delta.max(),
        int(q["parent"] == "none"),
        int(q["parent"] == "shared"),
    ]


def features(d):
    states = {
        (r["case"], r["arm"]): {
            k: json.loads(v) for k, v in r.items() if k not in ("case", "arm")
        }
        for r in read_rows(d / "race/features.tsv")
    }
    for r in read_rows(d / "race/probes.tsv"):
        states[r["case"], r["arm"]]["strict_keys"] = r["strict_keys"]
    follow = {(r["case"], r["parent"]): r for r in read_rows(d / "race/follow.tsv")}
    records = []
    for r in read_rows(d / "race/forecasts.tsv"):
        c = r["case"]
        q = {
            k: float(v) if k not in ("case", "leader", "parent") else v
            for k, v in r.items()
        }
        y = follow[c, r["parent"]]
        if y["net8"] == "":
            continue
        records.append(
            {
                "case": c,
                "x": observations({a: states[c, a] for a in ARMS}, q),
                "y": [int(y["net" + k]) for k in ("4", "6", "8")],
            }
        )
    require(len(records) == 107, "incomplete old paired support")
    return fit(records)


def load(w):
    base, bank = baseline(w)
    d = prior(w)
    calls = {}
    starts = {(r["case"], r["arm"]): r for r in read_rows(d / "panel/prefix.tsv")}
    for root in ("live", "control"):
        for r in read_rows(d / f"panel/{root}/calls.tsv"):
            if r["step"] in RAW and int(r["complete"]):
                calls[r["folder"]] = r
    history = {}
    for step in RAW:
        packed = []
        for r in calls.values():
            if r["step"] != step:
                continue
            prefix = starts[r["case"], r["arm"]]
            packed.append(
                [
                    ARMS.index(r["arm"]),
                    int(prefix["work"]) / UNIT,
                    int(prefix["score"]),
                    int(prefix["verify_work"]) / UNIT,
                    int(prefix["j2"]),
                    int(r["purse"]) / UNIT,
                    int(r["work"]) - int(r["verify_work"]) - int(r["proof_work"]),
                    int(r["proof_work"]),
                    int(r["verify_work"]),
                ]
            )
        history[step] = np.array(packed, float)
    terminal = int(
        np.median([int(r["compact"]) for r in read_rows(d / "compact/results.tsv")])
    )
    return (base, features(d), history, terminal), bank


def estimate(history, step, arm, x, limit, bill, defer):
    """Match the actual call lease, clamping old production and replay separately."""
    if defer:
        cap = purse = 1
    else:
        cap = 3 * UNIT
        base = x["work"] - x["proof_work"] - x["verify_work"]
        first = max(UNIT, bill - base * (1 if step == "step2" else 2) - cap)
        purse = min(60 * UNIT, limit // 2 - cap, first + UNIT)
    h = history[step]
    distance = (
        (h[:, 0] != ARMS.index(arm)) * 2
        + abs(h[:, 1] - x["work"] / UNIT) / 4
        + abs(h[:, 2] - x["score"]) / 80
        + abs(h[:, 3] - x["verify_work"] / UNIT) / 3
        + abs(h[:, 4] - x["j2"]) / 4
    )
    if not defer:
        distance += abs(h[:, 5] - purse / UNIT) / 8
    nearest = h[np.argsort(distance, kind="stable")[:12]]
    return int(
        np.median(
            nearest[:, 6]
            + np.minimum(nearest[:, 7], cap)
            + np.minimum(nearest[:, 8], purse)
        )
    )


def projected(models, paid, timing, row, owner):
    room = row["room"]
    sticky = any(int(r.get("deferred", 0)) for r in paid.values())
    result = {}
    jobs = 2
    total = 0
    stopped = False
    for step, key in (("step2", "deadline_first"), ("tail4", "deadline_tail")):
        for role in ("leader", "parent"):
            a = row[role]
            remaining = room - total
            bill = timing[a][key]
            if remaining < bill and owner:
                sticky = True
            if remaining < MINIMUM or (not owner and remaining < bill):
                stopped = True
            quote = estimate(
                models[2], step, a, paid[a], max(MINIMUM, remaining), bill, sticky
            )
            result[f"{step}_{role}"] = quote
            result[f"{step}_{role}_defer"] = int(sticky)
            if stopped or quote > remaining:
                stopped = True
            else:
                total += quote
                if role == "parent":
                    jobs = 4 if step == "step2" else 8
    terminal = models[3] if sticky and room - total >= 5 * UNIT else 0
    return {
        **result,
        "terminal": terminal,
        "projected": total + terminal,
        "horizon": jobs,
    }


def select(method, labels, owner):
    eligible = [r for r in labels if r["eligible"]]
    if method == "guarded":
        if eligible and max(r["linear"] for r in eligible) <= 0:
            return ""
        if not eligible and owner and labels[0]["room"] >= 2 * MINIMUM:
            eligible = labels
    else:
        eligible = [r for r in labels if r["horizon"] >= 4]
    if not eligible:
        return ""

    def rank(r):
        if method in ("guarded", "mode"):
            return r["strict"], r["linear"]
        return (r[method],)

    return max(eligible, key=rank)["parent"]


def forecast(models, bank, c, paid, bootstrap, fee=0):
    expenses, labels, plans = retained(models[0], bank, c, paid, bootstrap, fee)
    by = {r["method"]: r for r in plans}
    timing = {r["arm"]: r for r in expenses}
    owner = any(x.get("owner", False) for x in paid.values())
    predictions = evaluate(models[1], [observations(paid, q) for q in labels])
    for i, r in enumerate(labels):
        r.update(projected(models, paid, timing, r, owner))
        r["owner"] = int(owner)
        for k, m in (
            ("linear", "temporal"),
            ("residual", "spectral"),
            ("shuffle", "shuffle"),
        ):
            values = predictions[k][i]
            r.update(
                {f"{m}{h}": float(v) for h, v in zip((4, 6, 8), values, strict=True)}
            )
            r[m] = (
                float(values @ [0.1, 0.3, 0.6])
                if r["horizon"] == 8
                else float(values[0])
            )
    first = labels[0]["leader"]
    for m in METHODS[8:]:
        b = select(m, labels, owner)
        by[m] = decision(c, m, ARMS, [first, b] if b else [first])
    return expenses, labels, [by[m] for m in METHODS] + plans[-2:]


def fallback(c, starts, trigger):
    bills, labels, choices = partial(c, starts, trigger)
    by = {r["method"]: r for r in choices}
    return bills, labels, [{**by.get(m, by["leader"]), "method": m} for m in METHODS]
