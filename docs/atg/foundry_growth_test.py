"""Small independent checks on the two backbone discovery rules."""

import argparse
import subprocess
from itertools import combinations
from pathlib import Path
from random import Random

from construct_records import require
from foundry_growth_backbone import score


def small_sankoff(code, clades):
    """Enumerate all color subsets including an attachment state."""
    inf = 1000
    data = {
        1 << i: [0 if a == value else inf for a in range(4)]
        for i, value in enumerate(code)
    }
    for c in [*clades, (1 << len(code)) - 1]:
        children = [data.pop(t) for t in list(data) if c & t]
        v = [inf] * 4
        for color in range(1, 16):
            used = [a for a in range(4) if (color >> a) & 1]
            cost = (
                len(used) - 1 + sum(min(child[a] for a in used) for child in children)
            )
            for a in used:
                v[a] = min(v[a], cost)
        data[c] = v
    return min(next(iter(data.values())))


def check(pair):
    rng = Random(3687)
    for it in range(30):
        sites = [tuple(rng.randrange(4) for i in range(10)) for j in range(5)]
        groups = [
            (0, 1),
            (2, 3),
            (4, 5),
            (0, 1, 2, 3),
            (4, 5, 6),
            (0, 1, 2, 3, 4, 5, 6),
        ]
        use = [g for g in groups if rng.randrange(3)]
        clades = [sum(1 << j for j in g) for g in use]
        for c in sites:
            require(score(c, clades) == small_sankoff(c, clades), "polytomy")
        # Cover both study sizes. Repetition of the original ten tips never
        # changes the number of distinct observed words.
        n = len(use)
        tips = rng.choice((10, 106, 298))
        rows = [f"{tips} 5 {n + 1}"]
        for i, s in enumerate(clades):
            parent = next((k for k, t in enumerate(clades) if k > i and not s & ~t), n)
            rows.append(f"{i} {parent}")
        rows.append(f"-1 {n + 1}")
        for t in range(tips):
            rows.append(str(next((k for k, g in enumerate(use) if t % 10 in g), n)))
        for j, c in enumerate(sites):
            rows.append(f"{j} -1 " + " ".join(str(c[t % 10]) for t in range(tips)))
        for args, width, count in (([pair], 2, 15), ([pair, "--triples"], 3, 10)):
            out = subprocess.check_output(args, input=("\n".join(rows) + "\n").encode())
            require(len(out.splitlines()) == count, "every combination")
            for line in out.splitlines():
                optimum, *indices = map(int, line.split())
                focus, chosen = indices[:width], indices[width:]

                def objective(cols, sites=sites, focus=focus, use=use):
                    words = {
                        (*(sites[h][i] for h in focus), *(i in use[t] for t in cols))
                        for i in range(10)
                    }
                    return len(words) - 1 - len(cols)

                expect = max(
                    objective(cols)
                    for k in range(n + 1)
                    for cols in combinations(range(n), k)
                )
                require(expect == optimum == objective(chosen), "DP disagreement")
    print("150 polytomies and 750 subset optima checked against enumeration")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("pair", type=Path)
    check(cli.parse_args().pair)
