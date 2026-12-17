"""Exploratory old-to-new transfer from paid fourth-job witnesses.

This diagnostic conditions only on the leader and one challenger paid to four.
Deliver signed and clipped responses before joining against archived outcomes.
"""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
import numpy as np
from foundry_time_data import Physical
from frontier_actions import digest, require, table, write
from phase_tie_repair import snapshot
from preserve_fit import evaluate, fit
from preserve_race_lock import seal
from reach_panel_runs import pin
from repairs_race_model import SEED, prior
from survive_predict import read_rows
from turns_race_model import SEED as OLD_SEED

MODELS = (
    "hold",
    "drift",
    "strict",
    "absolute",
    "static",
    "dynamic",
    "residual",
    "quarter",
    "shuffle",
    "uplift",
    "joint",
)
HORIZONS = (6, 8)


def potential(event):
    return sum(event["keys"].values())


def proposal(old, now):
    old_keys = set(old["keys"])
    now_keys = set(now["keys"])
    paid = now["groups"] - old["groups"]
    return [
        old["score"] - now["score"],
        len(paid),
        len(paid & old_keys),
        len(old_keys & now_keys),
        len(now_keys - old_keys),
        potential(now) - potential(old),
        np.abs(old["blocks"] - now["blocks"]).sum(),
    ]


def designs(a, b, l, r, arm):
    """Opening pair a,b and fourth-job pair l,r, each in leader,challenger order."""
    current = l["score"] - r["score"]

    def available(x, y):
        u, v = set(x["keys"]), set(y["keys"])
        f = lambda t: max(t["keys"].values(), default=0)
        return [
            y["score"],
            len(u),
            len(v),
            len(v - u),
            len(u & v),
            potential(x),
            potential(y),
            f(y) - f(x),
            len(x["groups"] ^ y["groups"]),
            np.abs(x["blocks"] - y["blocks"]).sum(),
        ]

    snapshot = [current, *available(l, r), int(arm == "none"), int(arm == "shared")]
    history = [
        *snapshot,
        a["score"] - b["score"],
        *proposal(a, l),
        *proposal(b, r),
        np.dot(a["blocks"] - l["blocks"], b["blocks"] - r["blocks"]),
        len((set(a["keys"]) | set(b["keys"])) & (l["groups"] ^ r["groups"])),
        len(set(r["keys"]) - set(l["keys"]) - l["groups"]),
    ]
    return {
        "absolute": [current, 1],
        "static": snapshot,
        "dynamic": history,
        "strict": current + potential(r) - potential(l),
        "drift": current + current - (a["score"] - b["score"]),
    }


def sample(w, seed, inputs):
    panel = w / "panel/live"
    registration = panel / "summary.json"
    pin(registration)
    inputs.append(registration)
    calls = {
        r["folder"]: r
        for r in read_rows(panel / "calls.tsv")
        if r["step"] in ("step0", "step2")
    }
    done = defaultdict(dict)
    for r in read_rows(panel / "usages.tsv"):
        if r["step"] not in ("step0", "step2") or not r["method"].startswith(
            "candidate-"
        ):
            continue
        paid = calls[r["folder"]]
        require(
            paid["receipt"] == digest(Path(r["folder"]) / "check.stdout"),
            "unverified state",
        )
        files = done[r["case"], r["method"].removeprefix("candidate-")]
        files[r["arm"], r["step"]] = paid
    cases = read_rows(w / "race/forecasts.tsv")
    inputs.append(w / "race/forecasts.tsv")
    rows = []
    for q in cases:
        c, x, y = q["case"], q["leader"], q["parent"]
        source = done[c, y]
        order = [(k, t) for t in ("step0", "step2") for k in (x, y)]
        if not all(
            k in source and int(source[k]["jobs"]) == 2 and int(source[k]["complete"])
            for k in order
        ):
            continue
        physical = Physical(ft.data(f"literal-{seed}/{c}"))
        states = []
        expected = None
        for k in order:
            row = source[k]
            witness = Path(row["witness"])
            inputs.append(witness)
            shape, obs, price = snapshot(witness)
            expected = obs if expected is None else expected
            require(
                expected == obs and int(row["score"]) == price == physical.price(shape),
                "unmatched witness",
            )
            groups, blocks = physical.state(shape)
            states.append(
                {
                    "score": price,
                    "keys": physical.swaps(shape),
                    "groups": groups,
                    "blocks": blocks,
                }
            )
        rows.append({"case": c, "parent": y, "leader": x, **designs(*states, y)})
    return rows


def truth(root):
    return {(r["case"], r["parent"]): r for r in read_rows(root / "race/follow.tsv")}


def targets(y, current):
    require(int(y["front4"]) - int(y["alt4"]) == current, "misaligned decision")
    return [int(y[f"front{h}"]) - int(y[f"alt{h}"]) for h in HORIZONS]


def learning(w, inputs):
    old = prior(w)
    training = sample(old, OLD_SEED, inputs)
    labels = truth(old)
    inputs.append(old / "race/follow.tsv")
    for x in training:
        y = labels[x["case"], x["parent"]]
        if y["net8"] == "":
            continue
        current = x["absolute"][0]
        u, v = targets(y, current)
        x["response"] = [u - current, v - current, max(0, v) - max(0, current)]
    paid = [x for x in training if "response" in x]
    require(len(paid) == 107, "missing training rows")
    return {
        k: fit([{"case": p["case"], "x": p[k], "y": p["response"]} for p in paid])
        for k in ("absolute", "static", "dynamic")
    }


def predict(models, fresh):
    quotes = {k: evaluate(m, [r[k] for r in fresh]) for k, m in models.items()}
    for i, r in enumerate(fresh):
        current = r["absolute"][0]
        temporal = quotes["dynamic"]
        for j, h in enumerate(HORIZONS):
            linear = current + temporal["linear"][i, j]
            full = current + temporal["residual"][i, j]
            row = {
                "case": r["case"],
                "leader": r["leader"],
                "parent": r["parent"],
                "horizon": h,
                "hold": current,
                "drift": r["drift"],
                "strict": r["strict"],
                "absolute": current + quotes["absolute"]["linear"][i, j],
                "static": current + quotes["static"]["linear"][i, j],
                "dynamic": linear,
                "residual": full,
                "quarter": linear + 0.25 * (full - linear),
                "shuffle": current + temporal["shuffle"][i, j],
                "uplift": max(0, current) + temporal["linear"][i, 2] if h == 8 else "",
                "joint": max(0, current) + temporal["residual"][i, 2] if h == 8 else "",
            }
            yield {
                k: float(v) if isinstance(v, np.floating) else v for k, v in row.items()
            }


def groups(rows):
    for h in HORIZONS:
        for scope in ("all", "tied", "different"):
            selected = [
                r
                for r in rows
                if r["horizon"] == h
                and (scope == "all" or (scope == "tied") == (r["hold"] == 0))
            ]
            if selected:
                yield h, scope, selected


def outcomes(root, rows):
    actual = truth(root)
    for row in rows:
        h = row["horizon"]
        label = actual[row["case"], row["parent"]]
        if label[f"net{h}"] == "":
            continue
        actual4 = int(label["front4"]) - int(label["alt4"])
        future = int(label[f"front{h}"]) - int(label[f"alt{h}"])
        require(row["hold"] == actual4, "changed signature")
        yield {**row, "signed": future, "value": max(0, future)}


def measures(rows):
    for h, scope, selected in groups(rows):
        by = defaultdict(list)
        for row in selected:
            by[row["case"]].append(row)
        for m in MODELS:
            if selected[0][m] == "":
                continue
            clipped = m in ("uplift", "joint")
            signed = np.array([r["signed"] for r in selected])
            value = np.maximum(0, signed)
            prediction = np.array([r[m] for r in selected])
            estimated = np.maximum(0, prediction)
            paired = [
                (bs[0][m] - bs[1][m], bs[0]["value"] - bs[1]["value"])
                for bs in by.values()
                if len(bs) == 2
            ]
            yield {
                "horizon": h,
                "scope": scope,
                "model": m,
                "n": len(selected),
                "positive": int((signed > 0).sum()),
                "signed_mae": float(np.abs(prediction - signed).mean())
                if not clipped
                else "",
                "mae": float(np.abs(estimated - value).mean()),
                "sse": float(np.square(estimated - value).sum()),
                "tp": int(((signed > 0) & (prediction > 0)).sum()),
                "fp": int(((signed <= 0) & (prediction > 0)).sum()),
                "heads": len(paired),
                "events": sum(b != 0 for a, b in paired),
                "right": sum(a * b > 0 for a, b in paired),
                "tie": sum(a == 0 and b != 0 for a, b in paired),
                "regret": sum(max(0, -b if a >= 0 else b) for a, b in paired),
            }


def run(w, check):
    root = w / "race"
    inputs = [
        Path(__file__).resolve(),
        Path(__file__).with_name("preserve_fit.py").resolve(),
    ]
    start = time.process_time()
    models = learning(w, inputs)
    old = time.process_time()
    rows = list(predict(models, sample(w, SEED, inputs)))
    price = time.process_time()
    book = root / "late.tsv"
    table(book, rows, check=check or book.exists())
    fees = root / "late_cpu.json"
    if not check and not fees.exists():
        write(fees, {"old": old - start, "held": price - old})
    seal(root, [*inputs, book, fees], "late", check)
    actual = list(outcomes(w, rows))
    for label, batch in (("future", actual), ("late_stats", list(measures(actual)))):
        here = root / (label + ".tsv")
        table(here, batch, check=check or here.exists())
        print(label, len(batch), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.w.resolve(), args.check)
