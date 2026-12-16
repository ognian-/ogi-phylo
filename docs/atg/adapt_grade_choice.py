"""Audit decision sequences by conditioning only on their own earlier results."""

from fractions import Fraction

import numpy as np

from frontier_actions import require
from survive_predict import ALL

CAP = 160_000_000
BRANCH = 16_000_000
GATE = BRANCH + 100_000_000
LIMIT = CAP - 1_000_000
POLICIES = (
    "full",
    "current",
    "response",
    "single",
    "pair",
    "independent",
    "per_work",
    "adaptive",
    "insured",
)


def tariff(ns):
    require(type(ns) is int and ns >= 0, "invalid CPU meter")
    return (ns + 79) // 80


def observe(values, chosen, row, jobs, keep):
    actual = [int(row["arrival"])] + [
        int(row[f"search{i}"]) for i in range(1, 4 // jobs + 1)
    ]
    next_keep = keep & (values[:, chosen, ::jobs] == actual).all(1)
    return next_keep


def evidence(weights, keep, terminal, used):
    if not keep.any():
        return {"retained": 0, "mass": 0, "remaining": -1, "support": -1, "worst": -1}
    selected = terminal[:, used].min(1)
    slack = selected - terminal.min(1)
    require(np.all(slack >= 0), "negative regret")
    return {
        "retained": int(keep.sum()),
        "mass": int(weights[keep].sum()),
        "remaining": int(weights[keep] @ slack[keep]),
        "support": int((keep & (slack > 0)).sum()),
        "worst": int(slack[keep].max()),
    }


def cost(events, forecast_ns, stop_ns, slate):
    paid = tariff(forecast_ns)
    branch = external = thinking = duration = 0
    for i, e in enumerate(events):
        name = e["name"]
        duration += e["think_ns"]
        now = tariff(e["think_ns"])
        require(
            e["index"] == i and 0 <= now <= CAP - LIMIT and paid + now + GATE <= LIMIT,
            "unauthorized launch",
        )
        paid += now
        thinking += now
        row = slate[name]
        units = int(row["work"])
        cpu = tariff(round(float(row["check_cpu"]) * 1e9))
        require(
            e["before"] == paid
            and 0 < units <= BRANCH
            and cpu <= GATE - BRANCH
            and e["bill"] == units + cpu
            and e["after"] == paid + units + cpu <= LIMIT,
            "unreconciled bill",
        )
        branch += units
        external += cpu
        paid += units + cpu
    thinking += tariff(stop_ns)
    paid += tariff(stop_ns)
    require(tariff(stop_ns) <= CAP - LIMIT and paid <= CAP, "portfolio overrun")
    return {
        "forecast_ns": forecast_ns,
        "think_ns": duration + stop_ns,
        "forecast": tariff(forecast_ns),
        "thinking": thinking,
        "native": branch,
        "external": external,
        "charged": paid,
    }


def fixed_queues(f, values, weights):
    """Integer expectations for the one-action, pair and static queues."""
    arms = f["queue"]["response"]
    reps = [ALL.index(a) for a in arms]
    leaf = values[:, :, -1]
    expected = weights @ leaf
    ordered = sorted(reps, key=expected.__getitem__)
    pair = {(i,): int(expected[i]) for i in reps}
    independent = {(i,): int(expected[i]) * 120 for i in reps}
    for k, i in enumerate(reps):
        for j in reps[k + 1 :]:
            pair[i, j] = int(weights @ np.minimum(leaf[:, i], leaf[:, j]))
            cross = np.minimum(leaf[:, i, None], leaf[None, :, j])
            independent[i, j] = int(weights @ cross @ weights)
    checked = {
        "pair": [ALL[k] for k in min(pair, key=pair.get)],
        "independent": [ALL[k] for k in min(independent, key=independent.get)],
        "single": [ALL[ordered[0]]],
    }
    selected = [ordered[0]]
    while True:
        predicted = leaf[:, selected].min(1)
        gain = weights @ np.maximum(0, predicted[:, None] - leaf)

        def price(j, gain=gain):
            return Fraction(int(gain[j]), int(f["estimated_cost"][ALL[j]]))

        best = max(ordered, key=price)
        if gain[best] == 0:
            break
        selected.append(best)
    for p in ("adaptive", "per_work", "insured"):
        checked[p] = [ALL[j] for j in selected]
    require(
        all(f["queue"][p] == q for p, q in checked.items()), "wrong ex ante choices"
    )


def propose(f, policy, keep, values, weights, selected, have_proof):
    """Select using only earlier job scores and proof availability."""
    arms = f["queue"][policy]
    if not selected or policy not in ("adaptive", "insured") or not keep.any():
        choice = next((a for a in arms if ALL.index(a) not in selected), None)
    else:
        incumbent = values[:, selected, -1].min(axis=1)
        gains = (weights * keep) @ np.maximum(0, incumbent[:, None] - values[:, :, -1])
        valid = [a for a in f["queue"]["response"] if gains[ALL.index(a)] > 0]
        ranked = {
            a: Fraction(int(gains[ALL.index(a)]), int(f["estimated_cost"][a]))
            for a in valid
        }
        choice = max(valid, key=ranked.get, default=None)
    if choice is None and policy == "insured" and not have_proof:
        choice = next(
            (a for a in f["proof_order"] if ALL.index(a) not in selected), None
        )
        return choice, True
    return choice, False


def check(f, slate, stream, jobs):
    weights = np.array(f["weights"], dtype=np.int64)
    values = np.array(f["scores"], dtype=np.int64)
    require(
        weights.shape == (50,)
        and weights.sum() == 120
        and weights.min() > 0
        and values.shape == (50, len(ALL), 5)
        and np.all(values[:, :, :-1] >= values[:, :, 1:]),
        "forecast shape",
    )
    fixed_queues(f, values, weights)
    seen = {}
    groups = {p: [] for p in POLICIES}
    for e in stream["events"]:
        require(e["budget"] == "joint" and e["policy"] in groups, "wrong event")
        groups[e["policy"]].append(e)
        seen.setdefault(e["name"], e["policy"])
    require(
        stream["requests"] == list(seen) and set(stream["stop_ns"]) == set(groups),
        "wrong requests",
    )
    require(
        [e["policy"] for e in stream["events"]]
        == [p for p, items in groups.items() for _ in items],
        "event order",
    )
    out = {}
    slices = []
    for p, entries in groups.items():
        require(entries, "no launch")
        stop_ns = stream["stop_ns"][p]
        bills = cost(entries, f["forecast_ns"][p], stop_ns, slate)
        keep = np.ones(len(weights), bool)
        selected = []
        have = False
        for e in entries:
            name = e["name"]
            expected, extra = propose(f, p, keep, values, weights, selected, have)
            require(name == expected and extra is e["insurance"], "unexpected action")
            require(
                not extra or (e is entries[-1] and stop_ns == 0),
                "insurance must be final",
            )
            k = ALL.index(name)
            row = slate[name]
            keep = observe(values, k, row, jobs, keep)
            selected.append(k)
            have |= row["floor"] != ""
            slices.append(
                {
                    "case": f["case"],
                    "policy": p,
                    "calls": len(selected),
                    "name": name,
                    "insurance": int(extra),
                    "proof": int(have),
                    **evidence(weights, keep, values[:, :, -1], selected),
                    "last": int(e is entries[-1]),
                }
            )
        if not entries[-1]["insurance"]:
            candidate, _ = propose(f, p, keep, values, weights, selected, have)
            require(
                candidate is None or bills["charged"] + GATE > LIMIT, "unjustified stop"
            )
        out[p] = ([ALL[k] for k in selected], bills)
    return out, slices
