"""Remove one donor, rebuild every ID and quote all small-menu truth after sealing the forecasts."""

import argparse
from itertools import combinations
from pathlib import Path
from time import process_time

from d1_contacts import DIGESTS, SOURCES, Menu, digest, dump
from d1_frontier import frontier
from d2_frozen import contexts, local
from d2_frozen_rank import combine, proper
from paired_clades import Union


def subpanel(ids, out):
    start = process_time()
    u = Union()
    for i in ids:
        assert digest(SOURCES[i]) == DIGESTS[i]
        u.add(SOURCES[i])
    m = Menu(u)
    stage = process_time()
    roots, stats = local(m, range(len(m.ref)), 2)
    rows, _ = contexts(m, roots)
    observed = [{**g, "compatible": g["reattach"]} for g in rows]
    best, _, tested = combine(observed, True, True)
    forecasts = {s: v for s, v in best.items() if proper(best, s) < v}
    flat = {s for s in forecasts if not proper(best, s)}
    seal = out / "sealed.json"
    dump(
        seal,
        {
            "donors": [DIGESTS[i] for i in ids],
            "size": len(m.contact),
            "setup": stage - start,
            "dp": stats,
            "analyze": process_time() - stage,
            "tested": tested,
            "rows": [(s, g, s in flat) for s, g in sorted(forecasts.items())],
        },
    )
    print(
        "sealed",
        ids,
        len(m.contact),
        len(forecasts),
        len(flat),
        digest(seal),
        flush=True,
    )
    t = process_time()
    try:
        table, truth = frontier(m, 4)
    except RuntimeError as err:
        dump(
            out / "truth.json",
            {"error": str(err), "seal": digest(seal), "cpu": process_time() - t},
        )
        return
    gain = {s: table[()] - v for s, v in table.items() if s}
    proper_flat = {s for s in gain if not proper(gain, s)}
    hit = {s for s, g in forecasts.items() if gain.get(s) == g}
    stats = []
    for degree in (1, 2, 3, 4):

        def count(pool, k=degree):
            return sum(len(s) == k for s in pool)

        stats.append(
            [
                count(pool)
                for pool in (
                    forecasts,
                    gain,
                    hit,
                    flat,
                    proper_flat,
                    flat & proper_flat,
                )
            ]
        )
    print("stats", ids, stats, flush=True)
    dump(
        out / "truth.json",
        {
            "seal": digest(seal),
            "cpu": process_time() - t,
            "work": truth,
            "summary": stats,
            "rows": [(s, c) for s, c in sorted(table.items())],
        },
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--all", action="store_true", help="also test the other two donor pairs"
    )
    args = parser.parse_args()
    for ids in combinations((0, 2, 1), 2) if args.all else [(0, 2)]:
        out = args.out / ("donors-" + "".join(map(str, ids)))
        out.mkdir()
        subpanel(ids, out)


if __name__ == "__main__":
    main()
