"""Re-grow attachment-priced blocks, retaining at most one seed per response."""

import itertools
import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from bundles_connect_fit import publish
from cursors_growth import add, base_cli, panel, state
from cursors_growth_pairs import prices
from preserve_growth_frontier import priority, representative


def signatures(offers, pts, x):
    if not offers:
        return {}
    keys = list(offers)
    M = incidence(keys, 667)
    amount = np.array(list(offers.values()))
    hit = np.packbits((M @ pts[:, :667].T < amount[:, None]), axis=1)
    gap = amount - M @ x[:667]
    chosen = {}
    for i, mask in enumerate(hit):
        kind = mask.tobytes()
        if kind not in chosen or gap[i] > gap[chosen[kind]]:
            chosen[kind] = i
    return {key: keys[i] for key, i in chosen.items()}


def draw(s, pts, anchors, focus, num, rng):
    # Keep one representative per historical response as a seed. Other
    # primitive inequalities are still retained for the subsequent refit.
    examples = list(signatures(anchors, pts, s.x).values())
    tight = np.flatnonzero(
        (s.A @ pts[focus] == s.B) & (np.diff(s.A.indptr) > 10) & (s.A @ s.x < s.B + 0.9)
    )
    tight = [
        s.keys[i]
        for i in rng.choice(tight, min(len(tight), 4096), replace=False)
        if i in s.keys
    ]
    paid = [
        s.keys[i] for i in s.act[s.y > 1.0e-9] if i in s.keys and len(s.keys[i]) >= 8
    ]
    start = []
    for i in range(num):
        source = [examples or paid, paid, tight][i % 3]
        row = source[int(rng.integers(len(source)))]
        n = max(1, int(len(row) * rng.uniform(0.40, 0.92)))
        start.append(tuple(sorted(rng.choice(row, n, replace=False).tolist())))
    return start


def grow(s, pts, seeds, coef, weight, rng, jitter):
    choices = representative(s, (1 - weight) * s.x + weight * (coef @ pts))
    costs = np.vstack([s.x, pts])[:, :667]
    total = np.zeros(5, dtype=np.int64)
    found = {}
    t = monotonic()
    for k in range(31):
        keys = []
        ptr = [0]
        for c in seeds:
            if len(c) < 32:
                keys.extend(tuple(sorted((*c, j))) for j in choices if j not in c)
            ptr.append(len(keys))
        if not keys:
            break
        M, _, _, final, counts = prices(s.q, s.raw, keys, s.single)
        total += counts
        gap = final[:, None] - M @ costs.T
        score = priority(gap, weight, coef) + rng.random(len(keys)) * jitter
        for i in np.flatnonzero(gap.max(axis=1) > 1.0e-6):
            found[keys[i]] = int(final[i])
        seeds = [
            keys[i + int(np.argmax(score[i:j]))]
            for i, j in itertools.pairwise(ptr)
            if j > i
        ]
        if k % 10 == 0:
            print(
                "stage",
                k,
                len(found),
                list(map(int, total)),
                round(monotonic() - t, 2),
                flush=True,
            )
    return found


def run(a):
    s = state(a)
    pts = panel(s, a.points)
    s.pt = pts[0]
    rng = np.random.default_rng(a.seed)
    anchors = {tuple(r): v for src in a.anchors for r, v in json.loads(src.read_text())}
    known = {key: s.B[i] for i, key in s.keys.items()}
    for k in range(a.rounds):
        tag = a.name + str(k)
        misses = (s.A @ pts.T < s.B[:, None]).sum(axis=0)
        focus = int(rng.choice(np.flatnonzero(misses == misses.min())))
        w = 1 / (1 + misses.astype(float))
        w /= w.sum()
        if k % 2 == 0:
            w = np.eye(len(pts))[focus]
        alpha = [0.94, 0.34, 0.82, 0.0][k % 4]
        seeds = draw(s, pts, anchors, focus, a.num, rng)
        print(
            "route", tag, focus, int(np.sum(misses == 0)), len(seeds), alpha, flush=True
        )
        found = grow(s, pts, seeds, w, alpha, rng, rng.uniform(0.25, 0.87))
        forbidden = {s.keys[i] for cut in s.cuts for i in cut if i in s.keys}
        keep = {
            key: v
            for key, v in found.items()
            if v > known.get(key, 0) and key not in forbidden
        }
        print(
            "found", len(found), len(keep), len(signatures(keep, pts, s.x)), flush=True
        )
        anchors.update(keep)
        known.update(keep)
        val = add(s, tag, keep, pts)
        if val and val > 625.00001:
            break
    score = 375 + s.x[:667].sum()
    print("endpoint", score, len(s.B), flush=True)
    if a.publish or score > 625.00001:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(score) + 1))


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--rounds", type=int, default=5)
    cli.add_argument("--num", type=int, default=56)
    cli.add_argument("--seed", type=int, default=893)
    cli.add_argument("--anchors", type=Path, nargs="*", default=[])
    run(cli.parse_args())
