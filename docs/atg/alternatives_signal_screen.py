"""Independent finite-set branch test versus a full exterior pass in size order."""

import argparse
from itertools import islice
from pathlib import Path
from time import process_time_ns

from alternatives_signal import (
    Landscape,
    Panel,
    neighbors,
    read_rows,
    require,
    table,
    transfer,
    triplets,
)
from alternatives_signal_aligned import arrange
from alternatives_signal_oracle import fingerprint, rosters
from alternatives_signal_transfer import bounds, perturbation


def neighbor(tree, j):
    return next(islice(neighbors(tree), j, None))


def solve(x, trees, slack, screen):
    """No advance access to test prices. Every optimistic tie includes its identity."""
    clock = process_time_ns()
    g = Landscape(x)
    w = trees[0]
    start = g.score(w)
    p, e = triplets(w, g, True)
    base = transfer(p, e)
    best = (start, start, 0, -1)
    for j, gain in enumerate(base):
        best = min(best, (int(start - gain), start, 0, j))
    unresolved = []
    sources = 0
    stable = 0
    checks = 0
    for i, t in enumerate(trees[1:], 1):
        parent = g.score(t)
        if parent > start + slack:
            continue
        sources += 1
        if screen:
            local, _ = triplets(t, g)
            delta = perturbation(w, t, g.calc)
            low, high = bounds(local, e, delta)
        else:
            low = high = transfer(*triplets(t, g, True))
        for j, (a, b) in enumerate(zip(low, high, strict=True)):
            record = (int(parent - b), parent, i, j)
            if a == b:
                stable += 1
                best = min(best, record)
            elif record < best:
                unresolved.append(record)
    for key in sorted(unresolved):
        if key >= best:
            break
        _, parent, i, j = key
        checks += 1
        actual = g.score(neighbor(trees[i], j))
        require(actual >= key[0], "unsafe pruning")
        best = min(best, (actual, parent, i, j))
    winner = neighbor(trees[best[2]], best[3]) if best[3] >= 0 else w
    require(g.score(winner) == best[0], "missing owner")
    return best, fingerprint(winner), sources, stable, checks, process_time_ns() - clock


def run(root, check):
    folder = root / "signal"
    for label, seed, roster in rosters(root):
        facts = []
        durations = []
        costs = {
            (r["case"], r["method"]): int(r["best"])
            for r in read_rows(folder / f"oracle-{label}.tsv")
        }
        for i, r in enumerate(roster):
            p = Panel(r, seed)
            trees = list(dict.fromkeys(map(arrange, [p.w, *p.raw])))
            for slack, owner in [(4, "all4"), (999, "oracle")]:
                data = {}
                for flag in [bool(i % 2), not bool(i % 2)]:
                    data[flag] = solve(p.x, trees, slack, flag)
                best, key, n, stable, calls, ns = data[True]
                require(
                    data[True][:3] == data[False][:3]
                    and best[0] == costs[p.case, owner],
                    "winner drift",
                )
                facts.append(
                    {
                        "case": p.case,
                        "slack": slack,
                        "positions": 52 * n,
                        "stable": stable,
                        "extra_prices": calls,
                        "best": best[0],
                        "source": best[1],
                        "position": best[3],
                        "topology": key,
                    }
                )
                durations.append(
                    {
                        "case": p.case,
                        "slack": slack,
                        "screen_ns": ns,
                        "exact_ns": data[False][-1],
                    }
                )
        file = folder / f"screen-{label}.tsv"
        table(file, facts, check=check or file.exists())
        timed = folder / f"screen-{label}-time.tsv"
        if not check and not timed.exists():
            table(timed, durations)
        for slack in (4, 999):
            keys = ("positions", "stable", "extra_prices", "best")
            print(
                label,
                slack,
                *[sum(r[k] for r in facts if r["slack"] == slack) for k in keys],
                *[
                    sum(r[k] for r in durations if r["slack"] == slack) / 1e9
                    for k in ("screen_ns", "exact_ns")
                ],
                flush=True,
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
