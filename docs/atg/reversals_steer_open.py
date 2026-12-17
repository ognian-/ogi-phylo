"""Price the option of a second cursor before observing admission or continuation."""

import argparse
from hashlib import sha256
from pathlib import Path
from time import process_time_ns

import numpy as np
from alternatives_rights import read_rows
from construct_panel_donors import seal
from frontier_actions import require
from futures_race_lock import load
from futures_race_model import apply
from futures_rights import cost
from futures_tail_fit import MODES
from stitches_rights import collection, fee, owner, save

PRIOR = "atg-futures.nXwQj86H"
SEED = 7719466
GATES = ("profit", "survival", "shuffled", "uniform")


def menu(folder, files):
    def index(file):
        files.append(folder / f"{file}.tsv")
        return collection(folder, file)

    openings = index("opening")
    quotes = index("entry/roster")
    files.append(folder / "scans.tsv")
    scans = {owner(r): r for r in read_rows(files[-1]) if r["mode"] == "original"}
    require(len(openings) == len(quotes) == len(scans) == 80, "coverage")
    for key, row in openings.items():
        q, m = scans[key], quotes[key]
        start, tbr, label = int(row["price"]), int(q["best"]), int(m["price"])
        yield (
            key,
            [
                start,
                int(row["lower"] or 0),
                start - tbr,
                int(q["cuts"]),
                int(q["expanded"]),
                int(q["evaluated"]),
                int(q["both"]),
                int(q["work"]),
                int(key[0] == "multi"),
                start - label,
                tbr - label,
                int(m["missing"]),
                int(m["debt"]),
                int(m["count"]),
                int(m["proposals"]),
                label - int(m["sitewise"]),
            ],
        )


def acquire(prior, files):
    tail = prior / "tail"
    hold = prior / "hold"
    files.extend(
        [
            tail / "choices.tsv",
            prior / "rights/extended/runs.tsv",
            hold / "choices.tsv",
            hold / "live.tsv",
        ]
    )
    local = {
        owner(r): r for r in read_rows(tail / "choices.tsv") if r["policy"] == "local"
    }
    tbr = collection(prior / "rights/extended", "runs")
    held = collection(hold, "choices")
    trials = {(*owner(r), r["policy"]): r for r in read_rows(hold / "live.tsv")}
    for key, x in menu(prior / "rights", files):
        if key[0] == "base":
            yield x, int(tbr[key]["price"]) - int(local[key]["price"])
    for key, x in menu(hold / "rights", files):
        if key[0] == "base":
            code = MODES[int(held[key]["local"])]
            yield (
                x,
                int(trials[*key, "tbr24"]["price"]) - int(trials[*key, code]["price"]),
            )


def predict(x, y, test):
    center = x.mean(axis=0)
    scale = np.maximum(1e-8, x.std(axis=0))

    def standardize(m):
        return np.clip((m - center) / scale, -6, 6)

    z = standardize(x)
    centered = z - z.mean(axis=0)
    coef = np.linalg.solve(
        centered.T @ centered + 64 * np.eye(x.shape[1]), centered.T @ (y - y.mean())
    )
    return y.mean() + (standardize(test) - z.mean(axis=0)) @ coef


def decide(study, check):
    root = study / "steer"
    prior = study.parent / PRIOR
    files = [
        root / "plan.json",
        Path(__file__).resolve(),
        prior / "race/frozen.npz",
        prior / "tail/models.tsv",
    ]
    start = process_time_ns()
    rows = list(acquire(prior, files))
    x, y = map(np.asarray, zip(*rows, strict=True))
    require(x.shape == (128, 16), "training")
    model = {
        k[7:]: v
        for k, v in load(prior / "race")["menu"].items()
        if k.startswith("direct_")
    }
    old = dict(menu(prior / "hold/rights", files))
    _, estimates = apply(model, np.asarray(list(old.values()), float))
    old_votes = collection(prior / "hold/race", "decisions")
    require(
        all(
            abs(estimates[i, 1] - float(old_votes[k]["direct_survive"])) < 1e-9
            for i, k in enumerate(old)
        ),
        "survival features",
    )
    roster = dict(menu(study / "panel/rights", files))
    test = np.asarray(list(roster.values()), float)
    _, direct = apply(model, test)
    permuted = np.random.default_rng(SEED).permutation(y)
    profit = predict(x, y, test)
    placebo = predict(x, permuted, test)
    votes = []
    for i, (g, c) in enumerate(roster):
        noise = int.from_bytes(sha256(f"{SEED}/{g}/{c}".encode()).digest()[:8], "big")
        votes.append(
            {
                "group": g,
                "case": c,
                "profit": float(profit[i]),
                "survival": float(direct[i, 1]),
                "shuffled": float(placebo[i]),
                "uniform": noise,
                "positive": int(profit[i] > 0),
            }
        )
    for g in ("base", "multi"):
        cases = [r for r in votes if r["group"] == g]
        for field in GATES:
            for i, r in enumerate(
                sorted(cases, key=lambda r, k=field: (-r[k], r["case"]))
            ):
                r["buy_" + field] = int(i < len(cases) // 4)
    elapsed = fee(process_time_ns() - start)
    save(root / "votes.tsv", votes, check)
    if not (root / "timing.tsv").exists() and not check:
        save(root / "timing.tsv", [{"work": elapsed}], False)
    charged = int(read_rows(root / "timing.tsv")[0]["work"])
    maximum = max(
        cost(r) for r in collection(study / "panel/rights", "entry/timing").values()
    )
    require(charged < 80 * 1_250_000 and maximum + 1_250_000 <= 4_000_000, "reserve")
    lock = root / "lock.json"
    seal(
        lock,
        files
        + [
            root / "votes.tsv",
            root / "timing.tsv",
            study / "panel/rights/entry/timing.tsv",
        ],
        check or lock.exists(),
    )
    print(
        "work",
        charged,
        "decline",
        maximum,
        "positive",
        sum(r["positive"] for r in votes),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    decide(args.study.resolve(), args.check)
