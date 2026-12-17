"""Secondary frozen forecasts isolating delayed leader publication and joint pricing."""

import argparse
from pathlib import Path

import numpy as np
from bundles_clock import CAPS, features, group, neighbors, simulate, standardized
from frontier_actions import digest, read, require, table, write
from survive_predict import read_rows


def contrast(a, b, g, h, gap, room):
    both, _, _, cross = simulate(a, b, g, h, gap, room)
    alone = np.max(np.where(a <= room, g, 0.0), axis=1)
    delayed = a.copy()
    delayed[:, 1:] += b[:, :1]
    lead = np.max(np.where(delayed <= room, g, 0.0), axis=1)
    return both - alone, alone - lead, both - lead, cross


def diagnostics(train, test):
    groups = group(train)
    n = len(train)
    z = standardized(np.array([features(r) for r in train + test], float), n)
    pairs = np.array(
        [
            (i, j)
            for idx in groups.values()
            for pos, i in enumerate(idx)
            for j in idx[pos + 1 :]
        ]
    )
    diffs = np.array([train[j]["score"] - train[i]["score"] for i, j in pairs], float)
    money = np.array([r["labels"]["work"] for r in train], float)
    response = np.array([r["labels"]["gain"] for r in train], float)
    events = []
    solutions = []
    for i, r in enumerate(test):
        distance = np.mean((z[:n] - z[n + i]) ** 2, axis=1)
        idx, w = neighbors(distance)
        now = {"case": r["case"], "arm": r["arm"]}
        for horizon in (16, 32, 64, 128, 256):
            gain = np.max(
                np.where(money[idx] <= horizon * 1e6, response[idx], 0.0), axis=1
            )
            now[f"strict{horizon}"] = float(w @ (gain > 0))
            now[f"save{horizon}"] = float(w @ gain)
        events.append(now)
    for c, idx in group(test).items():
        first, *menu = idx
        bill = int(test[first]["bootstrap"]) + sum(int(test[k]["work"]) for k in idx)
        for j in menu:
            gap = int(test[j]["score"]) - int(test[first]["score"])
            left = np.mean((z[pairs[:, 0]] - z[n + first]) ** 2, axis=1)
            right = np.mean((z[pairs[:, 1]] - z[n + j]) ** 2, axis=1)
            nearest, w = neighbors(
                left + right + 0.4 * (np.log1p(gap) - np.log1p(diffs)) ** 2
            )
            a, b = pairs[nearest].T
            paths = money[a], money[b], response[a], response[b]
            mean = [(w @ x)[None, :] for x in paths]
            row = {"case": c, "parent": test[j]["arm"], "leader": test[first]["arm"]}
            for k in (*CAPS, "full"):
                room = np.inf if k == "full" else k * 1e6 - bill
                net, loss, extra, cross = contrast(*paths, gap, room)
                require(np.allclose(net, extra - loss), "unbalanced clock")
                row[f"net{k}"] = float(w @ net)
                row[f"loss{k}"] = float(w @ loss)
                row[f"extra{k}"] = float(w @ extra)
                row[f"flip{k}"] = float(w @ cross)
                row[f"mean{k}"] = float(contrast(*mean, gap, room)[0][0])
                # Keep the distribution of publication work, suppress conditional dependence on the gain.
                row[f"separate{k}"] = float(
                    w @ contrast(*paths[:2], *mean[2:], gap, room)[0]
                )
            solutions.append(row)
    return events, solutions


def main(r, check):
    root = r / "clock"
    train = read(root / "prior.json")
    test = read_rows(root / "features.tsv")
    features_int = (
        "score",
        "nodes",
        "edges",
        "strict",
        "sum_gain",
        "max_gain",
        "paths",
        "paid",
        "j1",
        "j2",
        "work",
        "verify_work",
        "producer_work",
        "chart_work",
    )
    for row in test:
        for k in features_int:
            row[k] = int(row[k])
    events, solutions = diagnostics(train, test)
    registry = {(r["case"], r["parent"]): r for r in read_rows(root / "contests.tsv")}
    for row in solutions:
        actual = registry[row["case"], row["parent"]]
        for k in (*CAPS, "full"):
            require(
                abs(row[f"flip{k}"] - float(actual[f"cross_{k}"])) < 1e-10,
                "primary mismatch",
            )
    paths = [Path(__file__).resolve(), root / "lock.json"]
    for k, data in (("first", events), ("contrast", solutions)):
        path = root / f"{k}.tsv"
        table(path, data, check)
        paths.append(path)
    path = root / "supplement.json"
    values = {str(p): digest(p) for p in paths}
    if check:
        require(read(path) == values, "supplement drift")
    else:
        write(path, values)
    print(len(events), len(solutions), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("r", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.r.resolve(), args.check)
