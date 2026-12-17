"""Reconcile opportunity costs across the full counterfactual challenger menu."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from bundles_clock import CAPS, METHODS, simulate
from bundles_clock_grade import interval
from bundles_clock_marginal import contrast
from frontier_actions import require, table
from survive_predict import read_rows


def trajectory(a, key):
    return np.array([[int(a[f"{key}{j}"]) for j in (4, 6, 8)]])


def settle(a, b, gap, room):
    raw = (
        trajectory(a, "work"),
        trajectory(b, "work"),
        trajectory(a, "gain"),
        trajectory(b, "gain"),
    )
    val, p4, p8, flip = simulate(*raw, gap, room)
    net, loss, extra, cross = contrast(*raw, gap, room)
    require(
        flip[0] == cross[0] == (extra[0] > 0) and net[0] == extra[0] - loss[0],
        "settlement",
    )
    return {
        "save": int(val[0]),
        "net": int(net[0]),
        "solo": int(val[0] - net[0]),
        "loss": int(loss[0]),
        "extra": int(extra[0]),
        "cross": int(flip[0]),
        "p4": int(p4[0]),
        "p8": int(p8[0]),
    }


def archive(root):
    def keyed(name, key):
        return {(r["case"], r[key]): r for r in read_rows(root / (name + ".tsv"))}

    measured = keyed("observed", "arm")
    pred = keyed("predictions", "arm")
    decisions = keyed("decisions", "method")
    contrasts = keyed("contrast", "parent")
    contests = keyed("contests", "parent")
    require(
        len(measured) == len(pred) == 256
        and len(contrasts) == len(contests) == 192
        and len(decisions) == 320,
        "lock sizes",
    )
    races = []
    picks = []
    metrics = []
    totals = []
    for limit in (*CAPS, "full"):
        menu = defaultdict(list)
        for (c, p), q in contests.items():
            first = q["incumbent"]
            a, b = measured[c, first], measured[c, p]
            bill = int(q["bill"])
            gap = int(q["gap"])
            require(
                gap == int(b["score"]) - int(a["score"]) >= 0
                and bill
                == int(a["bootstrap"])
                + sum(int(v["prefix"]) for (k, _), v in measured.items() if k == c),
                "timing",
            )
            room = np.inf if limit == "full" else 1e6 * limit - bill
            item = dict(
                case=c,
                incumbent=first,
                parent=p,
                cap=limit,
                gap=gap,
                bill=bill,
                funded=int(room >= 0),
                **settle(a, b, gap, room),
            )
            for k in ("save", "p4", "p8", "cross"):
                item["hat_" + k] = float(q[f"{k}_{limit}"])
            for k in ("net", "extra", "loss", "mean", "separate"):
                item["hat_" + k] = float(contrasts[c, p][f"{k}{limit}"])
            require(
                abs(item["hat_net"] - item["hat_extra"] + item["hat_loss"]) < 1e-10,
                "expected balance",
            )
            menu[c].append(item)
            races.append(item)
        for k in (
            "p4",
            "p8",
            "cross",
            "save",
            "net",
            "loss",
            "extra",
            "mean",
            "separate",
        ):
            name = k if k not in ("mean", "separate") else "net"
            y = np.array([[r[name] for r in rs] for rs in menu.values()])
            z = np.array([[r["hat_" + k] for r in rs] for rs in menu.values()])
            err = z - y
            metrics.append(
                {
                    "cap": limit,
                    "target": name,
                    "method": k,
                    "rate": float(y.mean()),
                    "forecast": float(z.mean()),
                    "mae": float(np.abs(err).mean()),
                    "mse": float(np.mean(err**2)),
                    "centered_mse": float(
                        np.mean((err - err.mean(1, keepdims=True)) ** 2)
                    ),
                }
            )
        batch = defaultdict(list)
        for c, rs in menu.items():
            leader = rs[0]["incumbent"]
            by = {x["parent"]: x for x in rs}
            require(
                len(by) == 3 and leader not in by and len({x["solo"] for x in rs}) == 1,
                "disagreement",
            )
            selected = {m: decisions[c, m]["parent"] for m in METHODS}
            for m in ("latest", "structural", "gain8"):
                selected[m] = min(
                    by,
                    key=lambda p, by=by, m=m, c=c: (
                        by[p]["gap"] - float(pred[c, p][m]),
                        by[p]["gap"],
                        p,
                    ),
                )
            for m in ("extra", "net", "cross", "mean", "separate", "save"):
                selected[m] = min(
                    by,
                    key=lambda p, by=by, m=m, c=c: (
                        -by[p]["hat_" + m],
                        -float(contests[c, p]["save_full"]) if m == "save" else 0,
                        by[p]["gap"],
                        p,
                    ),
                )
            if limit == 256:
                require(
                    selected["save"] == selected["verified"], "primary selector drift"
                )
            best = max(x["net"] for x in rs)
            selected["oracle"] = max(by, key=lambda p, by=by: by[p]["net"])
            selected["solo"] = ""
            selected["abstain"] = (
                selected["net"] if by[selected["net"]]["hat_net"] > 0 else ""
            )
            for method, parent in selected.items():
                keys = ("save", "net", "extra", "loss", "cross", "p4", "p8")
                v = (
                    by[parent]
                    if parent
                    else {k: rs[0]["solo"] if k == "save" else 0 for k in keys}
                )
                discarded = sum(
                    int(measured[c, t]["prefix"]) for t in by if t != parent
                )
                row = dict(
                    case=c,
                    cap=limit,
                    method=method,
                    incumbent=leader,
                    parent=parent,
                    discarded=discarded,
                    **{k: v[k] for k in keys},
                    regret=max(0, best) - v["net"],
                )
                batch[method].append(row)
                picks.append(row)
        for m, rows in batch.items():
            line = {
                "cap": limit,
                "method": m,
                "nominees": sum(bool(r["parent"]) for r in rows),
            }
            for k in (
                "save",
                "extra",
                "loss",
                "net",
                "cross",
                "p4",
                "p8",
                "regret",
                "discarded",
            ):
                line[k] = sum(r[k] for r in rows)
            for baseline in ("price", "random", "solo"):
                d = [
                    x["net"] - y["net"]
                    for x, y in zip(rows, batch[baseline], strict=True)
                ]
                line.update({baseline + "_" + k: v for k, v in interval(d).items()})
            totals.append(line)
    return {
        "races": races,
        "choices": picks,
        "selection": totals,
        "calibration": metrics,
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.r.resolve() / "clock"
    for name, batch in archive(root).items():
        table(root / f"{name}.tsv", batch, args.check)
        print(name, len(batch))
