"""Frozen rankers for choosing a second active search after three paid openings."""

from alternatives_race_model import ARMS, estimate
from cursors_race_model import coefficients, previous
from cursors_race_model import opening as prior_opening
from frontier_actions import require
from preserve_fit import evaluate
from preserve_fit import load as weights
from preserve_race_model import priority, requests
from survive_predict import read_rows

SEED = 7719458
CAP = 256
RANKERS = (
    "price-rank",
    "linear",
    "strict",
    "strict-linear",
    "strict-shrunk",
    "strict-full",
    "strict-shuffle",
)
METHODS = ("single", "leader", "price", *RANKERS)


def opening(w, row):
    if int(row.get("trigger", 0)):
        return {a: 12_000_000 for a in ARMS}
    return prior_opening(w, dict(row, floor=int(row["floor"] or 0)))


def load(w):
    bank = [
        {k: v if k in ("case", "arm") else int(v) for k, v in x.items()}
        for x in read_rows(previous(w) / "race/timing.tsv")
    ]
    return weights(coefficients(w))["retain"], bank


def order(method, row):
    """Use a strict lexicographic comparison. A residual cannot overwhelm a count difference."""
    if method == "price-rank":
        return (-row["gap"],)
    if method == "linear":
        return (row["linear"],)
    if method == "strict":
        return (row["strict"],)
    require(method in RANKERS, "unknown tie rule")
    return row["strict"], row[method.removeprefix("strict-")]


def choose(method, labels):
    if method in ("single", "leader"):
        return ""
    eligible = [r for r in labels if r["eligible"]]
    if not eligible:
        return ""
    if method == "price":
        return eligible[0]["parent"]
    if max(r["linear"] for r in eligible) <= 0:
        return ""
    return max(eligible, key=lambda r: order(method, r))["parent"]


def decision(c, m, prefix, continuation):
    return {
        "case": c,
        "method": m,
        "prefix": ",".join(prefix),
        "continuation": ",".join(continuation),
        "incumbent": continuation[0] if continuation else "",
        "parent": ",".join(continuation[1:]),
        "cap": CAP,
    }


def forecast(models, bank, c, paid, bootstrap, fee=0):
    """Use only the purchased prefix observations, initial work and prepaid tariff."""
    require(
        tuple(paid) == ARMS and bootstrap >= 0 and fee >= 0, "wrong start order or cost"
    )
    bill = bootstrap + fee + sum(r["work"] for r in paid.values())
    room = CAP * 10**6 - bill
    require(room >= 0, "unfunded decision")
    first, *others = priority(paid)
    timing = {a: estimate(bank, a, r) for a, r in paid.items()}
    expenses = [
        {"case": c, "arm": a, "leader": first, "bill": bill, **v}
        for a, v in timing.items()
    ]
    items = [
        r for r in requests(c, paid, bootstrap + fee, CAP) if r["action"] == "retain"
    ]
    require([r["arm"] for r in items] == others, "mismatched ordering")
    scores = evaluate(models, [r["x"] for r in items])
    labels = []
    for i, b in enumerate(others):
        linear, full, shuffle = (
            float(scores[k][i, 0]) for k in ("linear", "residual", "shuffle")
        )
        cost = sum(timing[a]["deadline_first"] for a in (first, b))
        labels.append(
            {
                "case": c,
                "leader": first,
                "parent": b,
                "cap": CAP,
                "room": room,
                "gap": paid[b]["score"] - paid[first]["score"],
                "deadline_first": cost,
                "deadline_full": cost
                + sum(timing[a]["deadline_tail"] for a in (first, b)),
                "eligible": int(cost <= room),
                "strict": paid[b]["strict"],
                "linear": linear,
                "shrunk": linear + 0.25 * (full - linear),
                "full": full,
                "shuffle": shuffle,
            }
        )
    decisions = []
    for m in METHODS:
        if m == "single":
            decisions.append(decision(c, m, ARMS[:1], ARMS[:1]))
        else:
            parent = choose(m, labels)
            decisions.append(
                decision(c, m, ARMS, [first, parent] if parent else [first])
            )
    for b in others:
        decisions.append(decision(c, "candidate-" + b, ARMS, [first, b]))
    return expenses, labels, decisions


def fallback(c, starts, trigger):
    """A partial opening stops further purchases. Bootstrap deferral continues all completed arms."""
    prefix = list(starts)
    complete = tuple(prefix) == ARMS and all(
        int(r["complete"]) for r in starts.values()
    )
    require(not complete or trigger, "missing primary forecasts")
    keep = (
        sorted(prefix, key=lambda a: (int(starts[a]["score"]), a)) if complete else []
    )
    expenses = [
        {
            "case": c,
            "arm": a,
            "leader": keep[0] if keep else "",
            "bill": "",
            "repeat_first": int(r["work"]),
            "repeat_tail": 2 * int(r["work"]),
            "deadline_first": 12_000_000,
            "deadline_tail": 20_000_000,
        }
        for a, r in starts.items()
    ]
    decisions = []
    for m in METHODS:
        if (
            not trigger
            and m == "single"
            and prefix
            and int(starts[prefix[0]]["complete"])
        ):
            decisions.append(decision(c, m, prefix[:1], prefix[:1]))
        else:
            decisions.append(decision(c, m, prefix, keep))
    return expenses, [], decisions
