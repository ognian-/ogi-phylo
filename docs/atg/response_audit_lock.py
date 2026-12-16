"""Supplementary forecast lock. Only prior predicted words and new prefixes enter.

Determine how many scenarios distinguish all action pairs and whether a
fixed ten-scenario selection transfers. Also price the three-slot donor law
without observing the actual third slot.
"""

import argparse
import csv
import json
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations
from pathlib import Path
from unittest.mock import patch

import diverge_exact
import geo_panel
import numpy as np
from frontier_actions import digest, read, require, write
from realize_geometry import rights
from response_schedule_lock import ALL, CASES, EXTRA, SEED


def triple(prefix, bank):
    seen = [0, 0]
    for v in prefix:
        seen[v.r] |= rights(v.bits)
    probes = []
    for r in range(2):
        template = next(x for x in prefix if x.r == r)
        open_mask = seen[1 - r] & ~seen[r]
        slots = [j for j in range(8) if open_mask & (3 << (2 * j))]
        groups = list(combinations(slots, 3))
        require(groups, "no triples")
        for group in groups:
            bits = template.bits ^ sum(1 << j for j in group)
            free = (1 << bank.states[r, bits]).astype(np.uint8).tobytes()
            for flag, key in ((True, template.genome), (False, free)):
                probes.append((r, bits, key, flag, 0.25 / len(groups)))
    return probes


def differences(codes):
    matrix = np.array([codes[a] for a in ALL])
    i, j = np.triu_indices(len(ALL), 1)
    return matrix[i] != matrix[j]


def covering(rows):
    live = rows.any(axis=1)
    order = []
    gains = []
    while live.any():
        marginal = rows[live].sum(axis=0)
        chosen = int(marginal.argmax())
        order.append(chosen)
        gains.append(int(marginal[chosen]))
        live &= ~rows[:, chosen]
    return order, gains


def learn(file):
    groups = {}
    with file.open() as f:
        for x in csv.DictReader(f, delimiter="\t"):
            words = groups.setdefault(x["uid"], {a: [] for a in ALL})
            for a in ALL:
                require(len(words[a]) == int(x["scenario"]), "prior order")
                words[a].append(int(x[a]))
    rows = np.vstack([differences(g) for g in groups.values()])
    require(rows.shape == (240 * 66, 50), "prior size")
    return covering(rows)


def extend(packet):
    source, raw = packet
    prefix = geo_panel.capture((source, SEED, json.loads(raw)))
    with patch.object(diverge_exact, "scenarios", triple):
        _, answers = diverge_exact.outcomes(prefix)
    return {a: answers[:, i].tolist() for i, a in enumerate(ALL)}


def lock(root, workers, check):
    src = root / "fresh/physical"
    old = root.parent / "atg-diverge.J37CS3H5/labels/test_cases.tsv"
    forecast = root / "schedule/forecast.json"
    dest = root / "audit/forecast.json"
    if not check:
        dest.parent.mkdir(exist_ok=True)
        require(not dest.exists(), "lock exists")
    order, gains = learn(old)
    require(len(order) >= 10, "too few scenarios")
    rows = (src / "test.jsonl").read_bytes().splitlines()
    require(len(rows) == len(CASES), "prefix count")
    with ProcessPoolExecutor(workers) as pool:
        pred = list(pool.map(extend, [(src, line) for line in rows[: len(EXTRA)]]))
    doc = {
        "spec": "Additional tests. Select the first ten greedy covering scenarios on the archived 240 founders. Compare with ten random and all fifty. Price all exposed triples separately for shifted arrivals. Report current, arrival and terminal disagreements by class on every full panel.",
        "inputs": {
            p.name: digest(p)
            for p in (
                src / "test.jsonl",
                old,
                forecast,
                Path(__file__),
                Path(diverge_exact.__file__),
            )
        },
        "order": order,
        "distinct_pairs_added": gains,
        "triple": dict(zip(EXTRA, pred, strict=True)),
    }
    if check:
        require(doc == read(dest), "forecast changed")
    else:
        write(dest, doc)
    print("supplement", digest(dest), order, gains)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    lock(args.archive.resolve(), args.workers, args.check)
