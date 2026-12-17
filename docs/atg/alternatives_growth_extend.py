"""Recombine incremental offers before signed parity separation on d10."""

from pathlib import Path

import memory_parity_merge as wire
import numpy as np
from active_parity import restore
from alternatives_growth import base_cli, panel, state
from alternatives_growth_merge import collect
from bundles_connect_fit import publish, save
from preserve_growth import add
from preserve_growth_cuts import separate


def run(a):
    s = state(a)
    pts = panel(s, a.points)
    s.pt = pts[0]
    if a.menus:
        offers, _ = collect(s, a.menus)
        if offers:
            add(s, a.name, offers, pts)
    _, p, c = wire.parse(s.path)
    rng = np.random.default_rng(a.seed)
    for k in range(a.rounds):
        old = len(s.B)
        if not separate(s, len(p), len(p) + len(c), rng, limit=a.batch):
            break
        active = np.r_[s.act[s.y > 1.0e-9], np.arange(old, len(s.B))]
        val, s.x, s.y, s.act = restore(s.bank, s.A, s.B, active)
        print("new", k, len(s.B), val, flush=True)
        if (k + 1) % 3 == 0 or k == a.rounds - 1 or val > 625.00001:
            save(s, a.name + str(k))
        if val > 625.00001:
            break
    score = 375 + s.x[:667].sum()
    print("endpoint", score, len(s.B), flush=True)
    full = np.sum(s.A @ pts.T < s.B[:, None], axis=0)
    print("violations", list(map(int, full)), flush=True)
    if a.publish or score > 625.00001:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(score) + 1))


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--menus", nargs="+", type=Path)
    cli.add_argument("--rounds", type=int, default=6)
    cli.add_argument("--batch", type=int, default=384)
    cli.add_argument("--seed", type=int, default=986)
    run(cli.parse_args())
