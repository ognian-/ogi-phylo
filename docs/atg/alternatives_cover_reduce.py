"""Contract network projections along active point violations."""

import argparse
import json
from collections import Counter
from pathlib import Path

import numpy as np
from alternatives_cover import chart, incidence, inputs, packed, query, sparse


def step(w, raw, keys, prices):
    single = raw.max(axis=1).astype(np.int64)
    r = sparse(w / "prices.so", raw, keys)
    m = incidence(keys, raw.shape[0])
    base = m @ single
    rhs = r[:, 0] - 1 + np.maximum(r[:, 2], r[:, 3]) - base
    target = (m @ prices.T).min(axis=1)
    k = target + base - r[:, 0] + 1
    idx = np.flatnonzero((rhs <= target) & (r[:, 1] >= 3) & (r[:, 1] <= 8) & (k <= 10))
    f = rhs.copy()
    if len(idx):
        out = chart(
            w / "chart.so", raw, packed([keys[i] for i in idx]), k[idx], arity=8
        )
        f[idx] = np.maximum(rhs[idx], r[idx, 0] - 1 + out[:, 2] - base[idx])
    return {
        keys[i]: (int(k[i]), int(target[i]), int(f[i]), int(base[i]), int(rhs[i]))
        for i in np.flatnonzero(f > target)
    }


def run(a):
    raw, p, *_ = inputs(a, a.name)
    helper = a.results / "atg-active.yHXtlBEJ/parity/retest-follow/network"
    source = json.loads((a.work / (a.name + "-chart.json")).read_text())
    panel = p[:, : raw.shape[0]]
    keys = {tuple(h["sites"]) for h in source if min(h["gap"][:-1]) == 0 or a.beam}
    seen = set()
    options = {}
    wins = {}
    for depth in range(a.depth + 1):
        if not keys:
            break
        xs = sorted(keys)
        seen.update(keys)
        current = step(a.work, raw, xs, panel)
        options.update(current)
        print(
            "depth",
            depth,
            len(xs),
            len(current),
            sorted(Counter(v[0] for v in current.values()).items()),
            flush=True,
        )
        cheap = [k for k, v in current.items() if v[0] <= 6 or v[-1] > v[1]]
        parents = list(current)
        if a.beam and current:
            gap = (
                incidence(parents, panel.shape[1]) @ panel.T
                - np.array([v[2] for v in current.values()])[:, None]
            )
            seen_types = Counter()
            chosen = []
            cheap = []
            for i in sorted(
                range(len(parents)),
                key=lambda i: (current[parents[i]][0], len(parents[i])),
            ):
                signature = bytes(np.packbits(gap[i] < 0))
                seen_types[signature] += 1
                if seen_types[signature] <= a.beam:
                    chosen.append(parents[i])
                if seen_types[signature] <= 4 and current[parents[i]][0] <= 6:
                    cheap.append(parents[i])
            parents = chosen
            print("frontier", len(seen_types), len(parents), len(cheap), flush=True)
        if cheap:
            got = query(helper, raw, cheap[:100], 300000000)
            for k, g in zip(cheap, got):
                v = int(g[2]) - current[k][3]
                if v > current[k][1]:
                    wins[k] = v
            print(
                "price", len(got), got[:, 3].sum(), "confirmed", len(wins), flush=True
            )
            if wins:
                coverage = np.vstack(
                    [panel[:, k].sum(axis=1) - v for k, v in wins.items()]
                )
                print("coverage", int(sum(coverage.min(axis=0) < 0)), flush=True)
                (a.work / (a.prefix + "-offers.json")).write_text(
                    json.dumps(list(wins.items()))
                )
        keys = {
            k[:i] + k[i + 1 :] for k in parents for i in range(len(k)) if len(k) > 2
        } - seen
    print("done", len(seen), len(options), len(wins), flush=True)
    (a.work / (a.prefix + "-tree.json")).write_text(json.dumps(list(options.items())))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("results", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("name")
    parser.add_argument("points", type=Path)
    parser.add_argument("--beam", type=int, default=0)
    parser.add_argument("--depth", type=int, default=2)
    parser.add_argument("--prefix", default="down2")
    run(parser.parse_args())
