"""Exploratory price and greedy contrasts at exactly the same paid review."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from horizons_value_fit import SEED, history
from horizons_value_policy import Model, choose
from reversals_panel_grade import interval, key
from stitches_rights import owner, save


def comparison(offer, control, arms, marks, accounts):
    a, b = arms[offer], arms[control]
    cap = min(int(accounts[x]["total"]) for x in (a, b))

    def affordable(x):
        return next(
            int(r["price"]) for r in reversed(marks[x]) if int(r["used"]) <= cap
        )

    return {
        "offer": offer,
        "control": control,
        "change": int(offer != control),
        "price": int(accounts[a]["score"]),
        "delta": int(accounts[b]["score"]) - int(accounts[a]["score"]),
        "work": int(accounts[a]["total"]) - int(accounts[b]["total"]),
        "matched": affordable(b) - affordable(a),
    }


def run(root, check):
    q = root / "value"
    model = Model(root)
    records = []
    files = [Path(__file__).resolve()]
    for tag in ("short", "long"):
        directory = q / tag
        manifest = directory / "results.json"
        verify_pins(manifest)
        files.append(manifest)
        panel = root / "panel" if tag == "short" else root / "panel/long"
        accounts = {key(r): r for r in read_rows(panel / "accounts.tsv")}
        marks = defaultdict(list)
        for r in read_rows(panel / "marks.tsv"):
            marks[key(r)].append(r)
        forecasts = {}
        for r in read_rows(directory / "outcomes.tsv"):
            if r["stage"] == "review" and r["model"] in ("native", "kernel"):
                forecasts[*owner(r), r["prefix"], r["model"], int(r["cursor"])] = r
        for g, c, p in sorted({k[:3] for k in forecasts}):
            state = history(panel / "live" / g / c / p, p)[-1]
            greedy = model.greedy(state, (g, c))
            price = choose(state.prices, [0, 0])
            fixed = {
                "price": price,
                "greedy4": choose(state.prices, [-s for s in greedy]),
            }
            for m in ("native", "kernel"):
                pair = [forecasts[g, c, p, m, j] for j in range(2)]
                taken = choose(state.prices, [int(a["return"]) for a in pair])
                arms = [(g, c, a["policy"]) for a in pair]
                for label, b in fixed.items():
                    records.append(
                        {
                            "horizon": tag,
                            "group": g,
                            "case": c,
                            "prefix": p,
                            "model": m,
                            "baseline": label,
                            **comparison(taken, b, arms, marks, accounts),
                        }
                    )
    groups = defaultdict(list)
    for r in records:
        groups[tuple(r[f] for f in ("horizon", "group", "model", "baseline"))].append(r)
    totals = []
    for k, data in groups.items():
        n = len(data) // 2
        require(
            n == (64 if k[1] == "base" else 16)
            and all(data[2 * i]["case"] == data[2 * i + 1]["case"] for i in range(n)),
            "founder pairing",
        )
        draws = np.random.default_rng(SEED).integers(0, n, (5000, n))

        def paired(name, data=data, draws=draws, n=n):
            delta = np.array([r[name] for r in data])
            ci = interval(delta.reshape(n, 2).sum(1), draws)
            return {
                name + "_sum": ci["saved"],
                name + "_lo": ci["low"],
                name + "_hi": ci["high"],
                name + "_wins": int(sum(delta > 0)),
                name + "_losses": int(sum(delta < 0)),
            }

        totals.append(
            {
                "horizon": k[0],
                "group": k[1],
                "model": k[2],
                "baseline": k[3],
                "prefixes": len(data),
                "changes": sum(r["change"] for r in data),
                "work": sum(r["work"] for r in data),
                **paired("delta"),
                **paired("matched"),
            }
        )
    for name, batch in (("fork_cases", records), ("fork", totals)):
        f = q / f"{name}.tsv"
        save(f, batch, check)
        files.append(f)
    seal(q / "fork.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
