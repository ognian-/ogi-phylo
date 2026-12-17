"""Supplementary stop-or-probe gate from the two common receipts only."""

import argparse
import time
from pathlib import Path

import frontier_trials as ft
import numpy as np
from foundry_time_data import Physical
from frontier_actions import read, table, write
from preserve_fit import evaluate, fit
from preserve_race_lock import seal
from reach_panel_runs import pin
from repairs_race_model import ARMS, MINIMUM, UNIT, keys
from stitches_race_model import SEED
from stitches_race_train import OLD, witness
from survive_predict import read_rows

GATES = ("median", "high", "either", "both", "linear", "residual", "placebo")


def history(w, files):
    groups = {"step2": [], "tail4": []}
    for path, _, _ in OLD:
        q = w.parent / path
        files.append(q / "panel/prefix.tsv")
        opened = {(x["case"], x["arm"]): x for x in read_rows(files[-1])}
        seen = set()
        for arm in ("live", "control"):
            files.append(q / f"panel/{arm}/calls.tsv")
            for r in read_rows(files[-1]):
                if (
                    r["folder"] in seen
                    or r["step"] not in groups
                    or r["complete"] != "1"
                ):
                    continue
                seen.add(r["folder"])
                x = opened[r["case"], r["arm"]]
                groups[r["step"]].append(
                    [
                        ARMS.index(r["arm"]),
                        int(x["work"]),
                        int(x["score"]),
                        int(x["verify_work"]),
                        int(x["j2"]),
                        int(r["work"])
                        - int(r["verify_work"])
                        - int(r["proof_work"])
                        + 2,
                    ]
                )
    return {k: np.asarray(v) for k, v in groups.items()}


def quote(h, row):
    d = (
        (h[:, 0] != ARMS.index(row["arm"])) * 2
        + abs(h[:, 1] - int(row["work"])) / (4 * UNIT)
        + abs(h[:, 2] - int(row["score"])) / 80
        + abs(h[:, 3] - int(row["verify_work"])) / (3 * UNIT)
        + abs(h[:, 4] - int(row["j2"])) / 4
    )
    near = h[np.argsort(d, kind="stable")[:12], 5]
    return np.percentile(near, [50, 90]).astype(int)


def records(q, bank, files, prior):
    panel = q / "panel"
    files.extend(
        [panel / "prefix.tsv", q / "race/decisions.tsv", q / "race/forecasts.tsv"]
    )
    starts = {(r["case"], r["arm"]): r for r in read_rows(panel / "prefix.tsv")}
    bids = {(r["case"], r["parent"]): r for r in read_rows(q / "race/forecasts.tsv")}
    if prior:
        files.extend(
            [
                panel / "triple/calls.tsv",
                panel / "triple/usages.tsv",
                q / "race/extension.tsv",
                q / "race/features.tsv",
            ]
        )
        calls = {r["folder"]: r for r in read_rows(files[-4])}
        opened = {(r["case"], r["arm"]): keys(r) for r in read_rows(files[-1])}
        done = {
            (r["case"], r["arm"]): calls[r["folder"]]
            for r in read_rows(files[-3])
            if r["method"] == "double" and r["step"] == "step2"
        }
        orders = {
            r["case"]: (r["leader"], r["first"], r["last"])
            for r in read_rows(files[-2])
        }
    else:
        files.append(panel / "four.tsv")
        orders = {
            r["case"]: r["continuation"].split(",")
            for r in read_rows(q / "race/decisions.tsv")
            if r["method"] == "triple" and len(r["continuation"].split(",")) == 3
        }
        done = {
            (r["case"], r["arm"]): r
            for r in read_rows(files[-1])
            if r["case"] in orders and r["arm"] in orders[r["case"]][:2]
        }
    for c, (a, b, d) in orders.items():
        if (c, d) not in bids or any(
            (c, i) not in done or done[c, i]["complete"] != "1" for i in (a, b)
        ):
            continue
        if not prior:
            g = Physical(ft.data(f"literal-{SEED}/{c}"))
            opened = {
                (c, i): set(witness(g, starts[c, i], files, {})["keys"])
                for i in (a, b, d)
            }
        lead, first = done[c, a], done[c, b]
        room = int(first["limit"]) - int(first["work"])
        probe = quote(bank["step2"], starts[c, d])
        tails = {i: quote(bank["tail4"], starts[c, i]) for i in (a, b, d)}
        need = probe + tails[a] + np.maximum(tails[b], tails[d]) + 8 * UNIT
        advantage = int(lead["score"]) - int(first["score"])
        private = len(opened[c, d] - opened[c, b] - opened[c, a])
        score = float(bids[c, d]["linear"])
        x = [
            score,
            float(bids[c, b]["linear"]),
            int(bids[c, d]["gap"]),
            int(bids[c, b]["gap"]),
            private,
            len(opened[c, d]),
            len(opened[c, b]),
            len(opened[c, a]),
            advantage,
            int(lead["arrival"]) - int(lead["score"]),
            int(first["arrival"]) - int(first["score"]),
            int(first["score"]),
            int(first["work"]) / UNIT,
            int(lead["work"]) / UNIT,
            room / UNIT,
            int(need[0]) / UNIT,
            int(need[1]) / UNIT,
            int(probe[0]) / UNIT,
            (room - int(need[0])) / UNIT,
        ]
        yield {
            "case": c,
            "leader": a,
            "first": b,
            "other": d,
            "receipt1": lead["receipt"],
            "receipt2": first["receipt"],
            "left": room,
            "median_work": int(need[0]),
            "high_work": int(need[1]),
            "private": private,
            "benefit": score - max(0, advantage),
            "x": x,
        }


def select(r):
    safe = r["left"] >= max(MINIMUM, r["median_work"])
    positive = r["benefit"] > 0
    return {
        "median": safe,
        "high": r["left"] >= max(MINIMUM, r["high_work"]),
        "either": safe and bool(positive or r["private"]),
        "both": safe and bool(positive and r["private"]),
        **{k: safe and r["pred_" + k] > 0 for k in ("linear", "residual", "placebo")},
    }


def run(w, check):
    root = w / "race"
    old = w.parent / OLD[1][0]
    files = [
        root / "gate_plan.json",
        root / "probe.json",
        Path(__file__).resolve(),
        old / "panel/triple/summary.json",
    ]
    pin(root / "probe.json")
    pin(old / "panel/triple/summary.json")
    tic = time.process_time()
    bank = history(w, files)
    historical = sorted(records(old, bank, files, True), key=lambda q: q["left"])
    labels = {r["case"]: int(r["net"]) for r in read_rows(old / "race/extension.tsv")}
    # Shuffle across small strata of similar remaining work. There is only
    # one old marginal-probe outcome per case, so case-wise permutation is inert.
    model = fit(
        [
            {"case": str(i // 6), "x": q["x"], "y": [labels[q["case"]]] * 3}
            for i, q in enumerate(historical)
        ]
    )
    fresh = list(records(w, bank, files, False))
    predictions = evaluate(model, [q.pop("x") for q in fresh])
    for i, r in enumerate(fresh):
        base = float(predictions["linear"][i, 0])
        r["pred_linear"] = base
        for model, name in (("residual", "residual"), ("shuffle", "placebo")):
            r["pred_" + name] = base + 0.25 * (float(predictions[model][i, 0]) - base)
        r.update({k: int(v) for k, v in select(r).items()})
    target = root / "gate.tsv"
    table(target, fresh, check=check or target.exists())
    cost = root / "gate_cpu.json"
    if not check and not cost.exists():
        elapsed = time.process_time() - tic
        write(
            cost,
            {
                "gate": elapsed,
                "total": elapsed + read(root / "cost.json")["cpu_s"],
                "training": len(historical),
                "issued": len(fresh),
            },
        )
    print(read(cost), flush=True)
    seal(root, [*files, target, cost], "gate", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    while args.watch and not (args.w / "race/probe.json").exists():
        time.sleep(1)
    run(args.w.resolve(), args.check)
