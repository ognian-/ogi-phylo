"""Exploratory forecast from physical cursor files only. Include neutral and costly moves."""

import argparse
from functools import cache
from pathlib import Path
from time import process_time
from unittest.mock import patch

import repairs_rights as old
from alternatives_rights import read_rows
from frontier_actions import digest, ledger, require
from futures_race_profile import DNA, profile, tip_tree
from futures_tail_grade import SEED
from phase_tie_repair import snapshot
from preserve_rights_nni import neighbors
from stitches_rights import owner, save


def packed(x):
    full = (1 << len(x["reference"])) - 1

    def leaf(s):
        return tuple(sum(1 << j for j, c in enumerate(s) if c == a) for a in "ACGT") + (
            0,
        )

    inputs = {k: leaf(s) for k, s in x["leaves"].items()}
    reference = leaf(x["reference"])

    def join(p, q):
        a, b, c, d, i = p
        u, v, w, t, j = q
        m, n, o, r = a & u, b & v, c & w, d & t
        gap = full ^ (m | n | o | r)
        return (
            m | ((a | u) & gap),
            n | ((b | v) & gap),
            o | ((c | w) & gap),
            r | ((d | t) & gap),
            i + j + gap.bit_count(),
        )

    @cache
    def message(tree):
        if isinstance(tree, str):
            return inputs[tree]
        return join(message(tree[0]), message(tree[1]))

    def price(tree):
        return join(message(tree), reference)[-1]

    return price


def survey(tree, price):
    initial = price(tree)
    first = [(price(t), t) for t in neighbors(tree)]
    bounds = [initial] + [p for p, t in first]
    require(len(first) > 0, "no neighbors")
    # Include every first move, even when it worsens the score.
    best = min(bounds)
    count = 0
    pair = best
    strict = best
    for p, t in first:
        for u in neighbors(t):
            q = price(u)
            count += 1
            pair = min(pair, q)
            if p < initial:
                strict = min(strict, q)
    steps = [initial]
    cur = tree
    for step in range(8):
        choices = first if step == 0 else [(price(v), v) for v in neighbors(cur)]
        low, winner = min(choices, key=lambda r: r[0])
        if low < steps[-1]:
            cur = winner
        steps.append(min(steps[-1], low))
    require(steps[1] == best and pair <= strict <= steps[2], "incoherent depth")
    return {
        "price": initial,
        "one": best,
        "strict2": strict,
        "pair": pair,
        "greedy2": steps[2],
        "greedy4": steps[4],
        "greedy8": steps[8],
        "sum": initial - sum(max(0, initial - p) for p, t in first),
        "pairs": count,
    }


def collect(study):
    values = []
    for r in read_rows(study / "tail/live.tsv"):
        if r["policy"] != "forecast":
            continue
        g, c = owner(r)
        run = Path(r["folder"]) / "run"
        with patch.object(old, "SEED", SEED):
            x = old.inputs(c, g == "multi")
        dna = DNA(x)
        for i in range(2):
            events = ledger(run / f"search-{i:06d}")
            step = [e for e in events if e["event"] == "cursor"][-1]
            path = Path(step["path"])
            require(
                path.parent in (run, run / f"search-{i:06d}"), "invalid cursor path"
            )
            tree, _, literal = snapshot(path)
            direct = profile(dna, tip_tree(dna, tree), literal)
            s = survey(tree, packed(x))
            require(
                s["price"] == step["after"] == literal
                and s["one"] == literal - direct["top"]
                and s["sum"] == literal - direct["data"][1],
                "mismatched Fitch predictions",
            )
            values.append(dict(group=g, case=c, position=i, pin=digest(path), **s))
    return values


def run(study, check):
    root = study / "tail"
    tic = process_time()
    panel = collect(study)
    require(len(panel) == 160, "coverage")
    save(root / "paths.tsv", panel, check)
    print("seconds", process_time() - tic)
    # Access the terminal labels only after acquiring all local forecasts.
    labels = {
        owner(r): int(r["target"])
        for r in read_rows(root / "choices.tsv")
        if r["policy"] == "price"
    }
    out = []
    for g in ("base", "multi"):
        cases = [
            (a, b, labels[owner(a)])
            for a, b in zip(panel[::2], panel[1::2], strict=True)
            if a["group"] == g
        ]
        for k in (
            "price",
            "sum",
            "one",
            "strict2",
            "pair",
            "greedy2",
            "greedy4",
            "greedy8",
        ):
            switches = right = regret = gross = loss = 0
            for a, b, y in cases:
                require(owner(a) == owner(b), "mispaired panel")
                alt = a[k] - b[k]
                g0 = a["price"] - b["price"]
                choose = int((alt or g0) > 0)
                changes = choose - int(g0 > 0)
                switches += abs(changes)
                right += int(y != 0 and (y > 0) == choose)
                regret += max(0, y) - y * choose
                gross += max(0, changes * y)
                loss += max(0, -changes * y)
            row = {
                "group": g,
                "method": k,
                "switches": switches,
                "correct": right,
                "regret": regret,
                "gross": gross,
                "loss": loss,
                "net": gross - loss,
            }
            print(row)
            out.append(row)
    save(root / "lookahead.tsv", out, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), args.check)
