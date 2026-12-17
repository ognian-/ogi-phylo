"""Price a new replacement relative to an assignment that was already eliminated."""

import json
from pathlib import Path

import numpy as np
from alternatives_growth import base_cli, panel, state
from alternatives_growth_walk import grow
from bundles_connect_fit import publish
from preserve_growth import add
from preserve_growth_frontier import select, sweep


def contrast(s, old, new, count, rng):
    # The price difference identifies projections that get cheaper when the
    # replacement moves costs away from the original support.
    shift = old[: s.bank.sites] - new[: s.bank.sites]
    pressure = s.A[:, : s.bank.sites] @ shift
    gap = s.A @ new - s.B
    eligible = np.flatnonzero((pressure > 0) & (gap == 0) & (np.diff(s.A.indptr) >= 8))
    if not len(eligible):
        eligible = np.flatnonzero((gap == 0) & (np.diff(s.A.indptr) >= 8))
    rows = [
        s.keys[i]
        for i in rng.choice(eligible, min(len(eligible), count), replace=False)
        if i in s.keys
    ]
    cores = []
    for row in rows:
        forced = [j for j in row if shift[j] > 0]
        other = [j for j in row if shift[j] == 0]
        n = min(28 - len(forced), int(rng.uniform(0.25, 0.95) * len(other)))
        if n > 0:
            forced.extend(rng.choice(other, n, replace=False).tolist())
        if 2 <= len(forced) <= 28:
            cores.append(tuple(sorted(forced)))
    return list(dict.fromkeys(cores)), shift


def run(a):
    s = state(a)
    new = panel(s, a.points)
    old = panel(s, a.anchors)
    s.pt = new[0]
    occupied = set(s.keys.values())
    rng = np.random.default_rng(a.seed)
    for k in range(a.rounds):
        tag = a.name + str(k)
        misses = (s.A @ new.T < s.B[:, None]).sum(axis=0)
        focus = int(rng.choice(np.flatnonzero(misses == misses.min())))
        oldid = k % len(old)
        front, shift = contrast(s, old[oldid], new[focus], a.extra, rng)
        alpha = [0.94, 0.72, 0.90, 0.38][k % 4]
        noise = rng.uniform(0.6, 2.1)
        print(
            "contrast",
            tag,
            focus,
            oldid,
            alpha,
            noise,
            len(front),
            list(map(int, np.flatnonzero(shift > 0))),
            flush=True,
        )
        if not front:
            continue
        if k % 2 == 0:
            cost = (1 - alpha) * s.x + alpha * new[focus]
            cost[: s.bank.sites] -= 0.28 * shift
            offers, full = grow(s, new, front, cost, noise, a.keep, rng, a.probe)
        else:
            coef = np.eye(len(new))[focus]
            search = sweep(s, front, new, coef, alpha, rng, noise / 2)
            result = select(s, [r for r in search if r not in occupied], new, a.probe)
            offers = full = result
        (s.q / f"{tag}-pool.json").write_text(json.dumps(list(full.items())))
        occupied.update(offers)
        val = add(s, tag, offers, new)
        if val and val > 625.00001:
            break
    score = 375 + s.x[:667].sum()
    print("endpoint", score, len(s.B), flush=True)
    if score > 625.00001 or a.publish:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(score) + 1))


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--anchors", type=Path, nargs="+", required=True)
    cli.add_argument("--rounds", type=int, default=5)
    cli.add_argument("--keep", type=int, default=24)
    cli.add_argument("--extra", type=int, default=75)
    cli.add_argument("--seed", type=int, default=9473)
    cli.add_argument("--probe", type=int, default=700)
    run(cli.parse_args())
