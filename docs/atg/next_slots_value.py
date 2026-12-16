"""Frozen forecast diagnostics at a fixed first choice, averaged over that menu."""

import argparse
import csv
import sys
from collections import Counter, defaultdict
from math import log2
from pathlib import Path

from frontier_actions import digest, read, require


def uncertainty(masses, mass):
    return sum(m * log2(mass / m) for m in masses)


def measure(paths, rows, weights, first, depth):
    groups = defaultdict(lambda: defaultdict(list))
    losses = []
    targets = []
    for i, (trajectory, row) in enumerate(zip(paths, rows, strict=True)):
        f = trajectory[first]
        trace = f[1 : 1 + depth]
        p, count = row["part"], row["slots"][first].bit_count()
        for name, key in (
            ("none", ()),
            ("slots", f[0]),
            ("trace", trace),
            ("trace+part", (trace, p)),
            ("trace+count", (trace, p, count)),
            ("trace+slots", (trace, f[0])),
            ("trace+slots+end", (trace, f[0], f[-1])),
        ):
            groups[name][key].append(i)
        best = min(t[-1] for t in trajectory)
        losses.append([weights[i] * (min(f[-1], t[-1]) - best) for t in trajectory])
        # Stop is its own class when no further improvement is possible.
        targets.append(
            ()
            if f[-1] == best
            else tuple(j for j, t in enumerate(trajectory) if t[-1] == best)
        )
    for name, blocks in groups.items():
        hd = hw = ambiguous = mixed = regret = 0
        for indices in blocks.values():
            mass = sum(weights[i] for i in indices)
            counts, donors = Counter(), Counter()
            for i in indices:
                counts[targets[i]] += weights[i]
                donors[rows[i]["key"]] += weights[i]
            hd += uncertainty(donors.values(), mass)
            hw += uncertainty(counts.values(), mass)
            costs = [losses[i] for i in indices]
            value = min(map(sum, zip(*costs, strict=True)))
            regret += value
            if value:
                ambiguous += mass
            if len({paths[i][first][-1] for i in indices}) > 1:
                mixed += mass
        yield name, (hd, hw, ambiguous, mixed, regret)


def report(q):
    root = q / "policy"
    locked = read(root / "freeze.json")
    prefix = root / "prefix.json"
    require(digest(prefix) == locked["inputs"][str(prefix)], "changed prefix")
    founders = read(prefix)["rows"]
    output = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    output.writerow(
        [
            "forecast",
            "channel",
            "donor_bits",
            "winner_bits",
            "incompatible_mass",
            "mixed_end_mass",
            "expected_regret",
        ]
    )
    for tag in locked["forecast"]:
        total = defaultdict(Counter)
        denominator = 0
        for founder in founders:
            key = f"{tag}-slot/{founder['case']}.model"
            path = root / key
            require(digest(path) == locked["models"][key], "model changed")
            lines = path.read_text().splitlines()
            n, d, stages, depth = map(int, lines[0].split()[1:])
            w = tuple(map(int, lines[1].split()))
            rows = founder["rows"]
            require(w == tuple(r["mass"] for r in rows), "prior changed")
            flat = [tuple(map(int, line.split())) for line in lines[2 + n :]]
            require(
                len(flat) == n * d and all(len(r) == stages + 1 for r in flat), "model"
            )
            paths = [flat[i : i + n] for i in range(0, d * n, n)]
            for j in range(n):
                denominator += sum(w)
                for name, vals in measure(paths, rows, w, j, depth):
                    total[name].update(dict(enumerate(vals)))
        for key, sums in total.items():
            output.writerow(
                [tag, key, *(f"{sums[k] / denominator:.6f}" for k in range(5))]
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    opt = cli.parse_args()
    report(opt.archive.resolve())
