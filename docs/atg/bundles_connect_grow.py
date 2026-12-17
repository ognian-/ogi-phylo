"""Grow projected contact supports from positions of paid or tight constraints."""

import itertools
from collections import Counter
from time import monotonic

import active_parity as ap
import numpy as np
from bundles_connect import calc, start
from bundles_connect_moves import check, dump


def grow(s, seeds, x, p, alpha, rng, jitter):
    val = (1 - alpha) * x + alpha * p
    choices = {}
    for j, c in enumerate(s.codes):
        if len(c) - max(Counter(c).values()) > max(c) and (
            c not in choices or val[j] < val[choices[c]]
        ):
            choices[c] = j
    choices = sorted(choices.values())
    rows = {}
    t = monotonic()
    for k in range(31):
        candidates = []
        ptr = [0]
        for c in seeds:
            if len(c) < 32:
                candidates.extend(tuple(sorted((*c, j))) for j in choices if j not in c)
            ptr.append(len(candidates))
        if not candidates:
            break
        est, A, _, rhs = calc(s, candidates)
        xa = rhs - A @ x[: s.bank.sites]
        pa = rhs - A @ p[: s.bank.sites]
        flags = est[:, 4]
        quality = (1 - alpha) * xa + alpha * pa + flags * 0.80
        for i in np.flatnonzero((xa + flags > 1e-6) | (pa + flags > 0)):
            rows[candidates[i]] = (float(xa[i] + flags[i]), int(pa[i] + flags[i]))
        ranking = quality + rng.random(len(candidates)) * jitter
        seeds = [
            candidates[i + int(np.argmax(ranking[i:j]))]
            for i, j in itertools.pairwise(ptr)
            if j > i
        ]
        if k % 6 == 0:
            print(
                "grow",
                k,
                len(candidates),
                len(rows),
                max(pa),
                max(xa),
                round(monotonic() - t, 2),
                flush=True,
            )
    return rows


def search(s, seed, rounds, name):
    x = s.x
    p = s.pt
    paid = [s.keys[i] for i in s.act[s.y > 1e-9] if i in s.keys]
    slack = s.A @ p - s.B
    tight = np.array([i for i in s.keys if not slack[i]])
    rng = np.random.default_rng(seed)
    known = set(s.keys.values())
    selected = {}
    for k in range(rounds):
        extra = [s.keys[i] for i in rng.choice(tight, 30, replace=False)]
        frac = [0.78, 0.6, 0.87][k % 3]
        alpha = [0.85, 0.30, 1.0][k % 3]
        base = paid + extra
        seeds = [
            tuple(
                sorted(
                    rng.choice(
                        row, max(1, int(len(row) * frac)), replace=False
                    ).tolist()
                )
            )
            for row in base
        ]
        rows = grow(s, seeds, x, p, alpha, rng, [0.45, 0.70, 0.25][k % 3])
        keys = [r for r in rows if r not in known]
        if keys:
            keys.sort(key=lambda r: (rows[r][1], rows[r][0]), reverse=True)
            selected.update(check(s, keys[:1800], x, p, k))
            known.update(keys[:1800])
            dump(s, selected, name)
        print("search", k, len(rows), len(keys), len(selected), flush=True)
    return selected


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("seed", type=int)
    cli.add_argument("rounds", type=int)
    cli.add_argument("name")
    a = cli.parse_args()
    search(start(a), a.seed, a.rounds, a.name)
