"""Price raw equal-slot batches against the same snapshot with independent LP checks."""

import argparse
import csv
import json
import time
from pathlib import Path

import numpy as np
from construct_records_bank import Bank
from foundry_face import Game, require
from foundry_signal import EPS, POLICIES, QUOTA
from memory_carry import digest
from memory_spectral import Solver


def publish(dst, rows, check):
    if not check:
        with dst.open("x") as stream:
            tab = csv.DictWriter(stream, fieldnames=rows[0], delimiter="\t")
            tab.writeheader()
            tab.writerows(rows)
    with dst.open() as stream:
        old = list(csv.DictReader(stream, delimiter="\t"))
    for v, r in zip(old, rows, strict=True):
        for key, value in r.items():
            if key.endswith("_cpu"):
                continue
            if isinstance(value, (float, np.floating)):
                require(abs(float(v[key]) - value) < 1e-7, "numerical drift")
            else:
                require(v[key] == str(value), "record drift")


def subbank(game, ids):
    return Bank(int(game.c.sum()), game.bank.base, game.a[ids], game.b[ids], {})


def inspect(root, case, check=False):
    started = time.process_time()
    src, out = root / "face" / case, root / "signal" / case
    lock = json.loads((out / "freeze.json").read_text())
    require(
        lock["picks"] == digest(out / "frames.tsv")
        and lock["bank"] == digest(src / "bank.txt"),
        "pin",
    )
    game = Game(src / "bank.txt")
    with (out / "frames.tsv").open() as stream:
        rows = {
            (int(v["frame"]), v["policy"]): v
            for v in csv.DictReader(stream, delimiter="\t")
        }
    results = []
    details = []
    load = time.process_time() - started
    active = np.empty(0, np.int64)
    for j in range(len(lock["frames"])):
        path = src / f"frame-{j:03}.npz"
        ranked = out / f"ranks-{j:03}.npz"
        pin = lock["frames"][str(j)]
        require(
            pin["input"] == digest(path) and pin["ranks"] == digest(ranked), "frame pin"
        )
        with np.load(path) as raw:
            frame = dict(raw)
        with np.load(ranked) as raw:
            ranks = dict(raw)
        t = time.process_time()
        extra = np.setdiff1d(frame["active"], active)
        active = np.r_[active, extra]
        require(np.array_equal(np.sort(active), frame["active"]), "active chain")
        if j == 0:
            solver = Solver(subbank(game, active))
        else:
            solver.add(game.a[extra], game.b[extra])
        value, _, _, iterations = solver.solve(subbank(game, active))
        require(abs(value - frame["before"]) < 1e-6, "prefix price")
        basis = solver.h.getBasis()
        base_cpu = time.process_time() - t
        bundle, weights = frame["bundle"], frame["weights"]
        s = (game.b - game.bank.rows @ frame["x"]) / game.scale
        for model in POLICIES:
            record = rows[j, model]
            ids = np.array(list(map(int, record["ids"].split(","))), np.int64)
            require(
                np.array_equal(ids, ranks[model][:QUOTA])
                and len(ids) == len(np.setdiff1d(ids, active)),
                "shortlist",
            )
            t = time.process_time()
            solver.add(game.a[ids], game.b[ids])
            total, _, mass, pivots = solver.solve(subbank(game, np.r_[active, ids]))
            solver.h.deleteRows(
                len(ids), np.arange(len(active), len(active) + len(ids), dtype=np.int32)
            )
            solver.h.setBasis(basis)
            raw_cpu = time.process_time() - t
            require(total >= value - 1e-6, "monotonicity")
            matched = np.isin(bundle, ids)
            hidden = s[bundle] <= EPS
            selected = mass[-len(ids) :]
            base = {"case": case, "frame": j, "policy": model}
            results.append(
                {
                    **base,
                    "before": value,
                    "rows": len(active),
                    "slots": len(ids),
                    "current": int((s[ids] > EPS).sum()),
                    "hits": int(matched.sum()),
                    "support": len(bundle),
                    "weight": weights[matched].sum(),
                    "all": int(matched.all()),
                    "hidden": int(hidden.sum()),
                    "found_hidden": int((hidden & matched).sum()),
                    "paid": int((selected > EPS).sum()),
                    "hidden_paid": int(((selected > EPS) & (s[ids] <= EPS)).sum()),
                    "payment": selected @ game.scale[ids],
                    "later": int((frame["payment"][ids] > EPS).sum()),
                    "gain": total - value,
                    "oracle_gain": float(frame["after"] - frame["before"]),
                    "improves": int(total - value > 1e-7),
                    "prefix_pivots": iterations,
                    "pivots": pivots,
                    "load_cpu": load,
                    "prefix_cpu": base_cpu,
                    "forecast_cpu": float(record["cpu_seconds"]),
                    "batch_cpu": raw_cpu,
                    "elapsed_cpu": time.process_time() - started,
                }
            )
            inverse = np.zeros(len(game.ids), int)
            inverse[ranks[model]] = np.arange(1, len(ranks[model]) + 1)
            for i, w in zip(bundle, weights, strict=True):
                details.append(
                    {**base, "id": i, "weight": w, "price": s[i], "rank": inverse[i]}
                )
        print(case, j, "time", round(time.process_time() - started, 3), flush=True)
    publish(out / "batches.tsv", results, check)
    publish(out / "support.tsv", details, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("cases", nargs="+", choices=("d1", "d3", "d4", "d7", "d10"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for case in args.cases:
        inspect(args.root, case, args.check)
