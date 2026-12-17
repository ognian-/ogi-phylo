"""Audit post-probe policy effects on two paid forced paths and a native live decision."""

import argparse
from hashlib import sha256
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from frontier_actions import ledger, require
from futures_tail_fit import MODES, SCALE, features, probe
from stitches_rights import owner, save

SEED = 7719464


def predict(token, x):
    coefficients = list(map(int, token.split(",")[1:]))
    if x is None:
        return 0
    return coefficients[0] + sum(
        w * int(d) for w, d in zip(coefficients[1:], x, strict=True)
    )


def quotes(pair, models, key):
    x = features(pair)
    (a, first), (b, second) = pair
    one = max(0, a - sum(e[0] for e in first))
    two = max(0, b - sum(e[0] for e in second))
    return {
        "price": SCALE * (a - b),
        "gain": SCALE * (one - two),
        "first": -SCALE,
        "second": SCALE,
        "random": SCALE
        if sha256(f"7719464/{key}".encode()).digest()[0] % 2
        else -SCALE,
        **{name: predict(token, x) for name, token in models.items()},
    }


def decision(pair, margin):
    return int((margin or pair[0][0] - pair[1][0]) > 0)


def cases(root):
    verify_pins(root / "live.json")
    rows = read_rows(root / "live.tsv")
    trials = {(*owner(r), r["policy"]): r for r in rows}
    require(len(trials) == len(rows) == 240, "duplicate or missing intervention")
    models = {r["name"]: r["token"] for r in read_rows(root / "models.tsv")}
    for live in rows:
        if live["policy"] != "forecast":
            continue
        key = owner(live)
        forced = [trials[*key, p] for p in MODES]
        pair = probe(live["folder"])
        bids = quotes(pair, models, key)
        require(
            all(
                probe(r["folder"]) == pair
                and r["spent"] == live["spent"]
                and r["limit"] == live["limit"]
                and r["alignment"] == live["alignment"]
                and r["job4"] == live["job4"]
                for r in forced
            ),
            "unmatched observations",
        )
        prices = [int(r["price"]) for r in forced]
        target = prices[0] - prices[1]
        decision0 = decision(pair, bids["price"])
        for name, value in bids.items():
            choice = decision(pair, value)
            expect = forced[choice]
            r = expect
            if name == "forecast":
                events = ledger(Path(live["folder"]) / "run")
                for e in [e for e in events if e["event"] == "search"][2:]:
                    require(
                        e["cursor_margin"] == abs(value)
                        and e["cursor_negative"] is (value < 0),
                        "native score",
                    )
                require(MODES[choice].startswith(live["order"]), "live choice")
                require(
                    all(
                        live[k] == expect[k]
                        for k in ("price", "jobs", "floor", "order", "job6", "job8")
                    ),
                    "mismatched live outcome",
                )
                for file in ("source.pb", "witness.pb"):
                    require(
                        (Path(live["checkpoint"]) / file).read_bytes()
                        == (Path(expect["checkpoint"]) / file).read_bytes(),
                        "changed terminal owner",
                    )
                r = live
            yield {
                "group": key[0],
                "case": key[1],
                "policy": name,
                "order": r["order"],
                "margin": value,
                "target": target,
                "price_margin": pair[0][0] - pair[1][0],
                "selected": choice,
                "method": live["cursors"][choice],
                "switch": int(choice != decision0),
                "strict_reversal": int(target * (pair[0][0] - pair[1][0]) < 0),
                "price": int(r["price"]),
                "regret": int(r["price"]) - min(prices),
                "saving": prices[decision0] - int(r["price"]),
                "floor": int(r["floor"]),
                "work": int(r["total"]),
                "jobs": int(r["jobs"]),
                "witness": r["checkpoint"],
                "issuer": r["issuer"],
            }


def grade(study, check):
    root = study / "tail"
    report = list(cases(root))
    results = []
    for group, n in (("base", 64), ("multi", 16)):
        sample = np.random.default_rng(SEED).integers(0, n, (5000, n))
        for mode in sorted({r["policy"] for r in report}):
            arm = [r for r in report if r["group"] == group and r["policy"] == mode]
            require(len(arm) == n, "cohort coverage")

            def field(k, arm=arm):
                return np.array([r[k] for r in arm])

            gain = field("saving")
            low, high = np.quantile(gain[sample].sum(axis=1), [0.025, 0.975])
            stats = {
                k: int(field(k).sum())
                for k in (
                    "price",
                    "floor",
                    "work",
                    "jobs",
                    "regret",
                    "selected",
                    "switch",
                    "strict_reversal",
                    "saving",
                )
            }
            results.append(
                dict(
                    group=group,
                    policy=mode,
                    **stats,
                    low=low,
                    high=high,
                    wins=int(sum(gain > 0)),
                    losses=int(sum(gain < 0)),
                    movers=int(sum(field("target") != 0)),
                    correct=int(sum((field("target") != 0) & (field("regret") == 0))),
                    recovered=int(
                        sum((field("strict_reversal") == 1) & (field("regret") == 0))
                    ),
                    mae=round(
                        float(np.mean(abs(field("margin") / SCALE - field("target")))),
                        4,
                    )
                    if mode not in ("first", "second", "random")
                    else "",
                )
            )
    save(root / "choices.tsv", report, check)
    save(root / "summary.tsv", results, check)
    for r in results:
        print(*r.values())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.study.resolve(), args.check)
