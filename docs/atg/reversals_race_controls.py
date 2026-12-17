"""Exploratory backward replay and controls that forecast returns above the paid chart."""

from pathlib import Path
from time import process_time_ns

import numpy as np
from alternatives_rights import read_rows
from frontier_actions import read, require, table
from futures_tail_fit import MODES
from reversals_race_fit import design, estimate, evaluate, weight
from reversals_race_geometry import (
    alignment,
    grams,
    operator,
    prefix,
    readout,
    reversal,
    state_function,
)
from reversals_race_grade import RESERVE, grade, inspect, locked, run, select
from reversals_race_history import OLD
from stitches_rights import fee, owner


def reversed_grams(parts):
    """Backward structural incidence also negates birth/death relative to persistence."""
    rev = reversal()
    flipped = [p[np.ix_(rev, rev)] for p in parts]
    signs = np.where(np.arange(42) % 3 == 2, 1, -1)
    flipped[0] = flipped[0] * np.outer(signs, signs)
    return flipped


def tensors(row, run):
    seed = row["seed"]
    x = alignment(seed, row["case"], row["group"] == "multi")
    _, paths, chart, pins, _ = prefix(run, x, [])
    require(row["pins"] == pins, "wrong prediction history")
    state = state_function(x)
    histories = [[state(p) for p in seq] for seq in (*paths, chart)]
    parts, direct, _ = grams(histories)
    backward = readout(operator(reversed_grams(parts)))
    arms = []
    shared = row["prices"][-1]
    capped = []
    for arm, track in enumerate(row["prices"][:2]):
        cost = track[2] - shared[-1]
        forecast = max(0, shared[-1] - track[-1])
        capped.append(forecast)
        gains = np.subtract(track[:-1], track[1:])
        facts = np.r_[
            shared[-1],
            cost,
            forecast,
            gains,
            direct[arm, :2].sum(0),
            direct[arm, 2:].sum(0),
        ]
        arms.append(facts)
    return {
        **row,
        "arms": np.asarray(arms),
        "benefit": capped,
        "backwards": backward,
        "clipped": capped[1] - capped[0],
    }


def train(root, history):
    archive = root.parent / OLD
    folder_by = {
        (7719464 if study == "tail" else 7719465, owner(p), p["policy"]): p
        for study in ("tail", "hold")
        for p in read_rows(archive / study / "live.tsv")
    }
    enriched = []
    values = []
    for r in history:
        a, b = [folder_by[r["seed"], owner(r), p] for p in MODES]
        enriched.append(tensors(r, Path(a["folder"])))
        y = [r["prices"][-1][-1] - int(v["price"]) for v in (a, b)]
        require(min(y) >= 0 and y[1] - y[0] == r["target"], "response mismatch")
        values.extend(y)
    return enriched, np.asarray(values)


def margins(train, y, test):
    w = weight(train)

    def estimator(x, t, truth, penalty, weights):
        fit = estimate(x, truth, weights, penalty)
        return evaluate(fit, x), evaluate(fit, t)

    def v(rows, name):
        return np.array([q[name] for q in rows])

    z, n = design(train, "counts"), design(test, "counts")
    observed = v(train, "target")
    costs = v(train, "greedy")
    prev, guess = estimator(z, n, observed - costs, 0.6, w)
    _, b = estimator(
        v(train, "backwards"), v(test, "backwards"), observed - costs - prev, 0.5, w
    )
    result = {"backwards": v(test, "greedy") + guess + b}
    costs = v(train, "clipped")
    prev, guess = estimator(z, n, observed - costs, 0.6, w)
    result["cap_direct"] = v(test, "clipped") + guess
    _, b = estimator(
        design(train, "time"), design(test, "time"), observed - costs - prev, 0.5, w
    )
    result["cap_spectral"] = result["cap_direct"] + b
    for target in ("step", "zero"):
        m = v(train, "benefit").ravel() if target == "step" else 0
        baseline = v(test, "benefit") if target == "step" else 0
        _, b = estimator(
            np.vstack(v(train, "arms")),
            np.vstack(v(test, "arms")),
            y - m,
            0.6,
            np.repeat(w / 2, 2),
        )
        left, right = np.maximum(0, baseline + b.reshape(-1, 2)).T
        result["branch_" + target] = right - left
    return result


def alternate(root):
    votes, designs, costs = locked(root)
    trainrows, labels = train(root, read(root / "race/train.json"))
    trials = inspect(root / "panel", designs)
    trace = []
    test = []
    for k, q in designs.items():
        tic = process_time_ns()
        test.append(tensors(q, trials[k, MODES[0]]["folder"]))
        trace.append(
            {"group": k[0], "case": k[1], "measured": fee(process_time_ns() - tic)}
        )
    tic = process_time_ns()
    curves = margins(trainrows, labels, test)
    bill = fee(process_time_ns() - tic)
    for r in trace:
        r["estimate"] = r["measured"] + (bill + 79) // 80
    path = root / "race/control_fees.tsv"
    if not path.exists():
        table(path, trace)
    control_fees = {owner(r): int(r["estimate"]) for r in read_rows(path)}
    require(max(control_fees.values()) <= RESERVE, "control budget")
    for idx, row in enumerate(test):
        k = owner(row)
        costs[k] = max(costs[k], control_fees[k])
        for method, m in curves.items():
            value = float(m[idx])
            choice = int((value or row["gap"]) > 0)
            votes[k, method] = {
                **votes[k, "greedy4"],
                "method": method,
                "margin": value,
                "choose": choice,
            }
    details = select(votes, designs, costs, trials, MODES)
    return {
        "controls": [r for r in grade(details) if r["method"] in curves],
        "control_choices": [r for r in details if r["method"] in curves],
    }


if __name__ == "__main__":
    run(alternate)
