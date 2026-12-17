"""Price metric supports at several restored branch LPs, then replay on the unconditioned bank."""

import json
from pathlib import Path
from time import monotonic

import memory_parity_merge as wire
import numpy as np
from foundry_parity import alias
from preserve_growth import add, base_cli, finalize, load, panel
from preserve_growth_frontier import select, sweep


def mix(s, path, pts):
    if path is None:
        return pts, []
    data = np.load(path)
    f = data["points"] if "points" in data else data["x"]
    wire.require(
        len(f) > 0
        and f.shape[1] == s.bank.columns
        and np.isfinite(f).all()
        and f.min() > -1.0e-6,
        "invalid fractional panel",
    )
    sl = s.A @ f.T - s.B[:, None]
    wire.require(
        sl.min() >= -1.0e-6
        and np.max(f[:, : s.bank.sites].sum(axis=1)) + s.bank.base <= 624.000001,
        "invalid branch LP",
    )
    print(
        "fractional",
        len(f),
        sl.min(),
        np.min(f[:, : s.bank.sites].sum(axis=1)) + s.bank.base,
        flush=True,
    )
    by = {}
    for p, i, z in data.get("paid", []):
        i = int(i)
        wire.require(i in s.keys, "unknown projection")
        by.setdefault(i, []).append((int(p), float(z)))
    rank = sorted(by, key=lambda i: (-len(by[i]), -sum(z for _, z in by[i]), i))
    return np.vstack([pts, f]), rank


def sample(s, extra, rng, coef, pts, roundno, size):
    # Alternate seed populations to avoid repeatedly selecting a high-mass
    # row that was inactive in the harder branch leaves.
    paid = [int(i) for i in s.act[s.y > 1.0e-9] if i in s.keys]
    if extra:
        ranks = [i for i in extra if i not in paid]
        if len(ranks):
            p = np.arange(1, len(ranks) + 1, dtype=float) ** (
                -0.55 if roundno % 2 else 0.0
            )
            paid.extend(
                rng.choice(
                    ranks, min(len(ranks), size), replace=False, p=p / p.sum()
                ).tolist()
            )
    if roundno % 3 == 2:
        ids = [i for i in s.keys if len(s.keys[i]) >= 20]
        p = coef @ pts if len(pts) else s.x
        delta = s.A @ p - s.B
        near = [i for i in ids if delta[i] <= 0.1]
        paid.extend(rng.choice(near, min(len(near), size), replace=False).tolist())
    frac = rng.uniform(0.52, 0.9)
    rows = []
    for i in paid:
        row = s.keys[i]
        n = max(1, int(len(row) * frac))
        rows.append(tuple(sorted(rng.choice(row, n, replace=False).tolist())))
    return rows


def run(a):
    s = load(a)
    integer = panel(s, a.points)
    pts, extra = mix(s, a.branches, integer)
    if len(integer):
        s.pt = integer[0]
    known = set(s.keys.values())
    rng = np.random.default_rng(a.seed)
    if a.menus:
        menu = {}
        for src in a.menus:
            for row, rhs in json.loads(src.read_text()):
                row = tuple(row)
                if row not in known:
                    menu[row] = max(menu.get(row, 0), rhs)
        if menu:
            add(s, a.name, menu, pts)
            known.update(menu)
    for k in range(a.rounds):
        t = monotonic()
        if len(pts):
            misses = (s.A @ pts.T < s.B[:, None] - 1.0e-6).sum(axis=0)
            coef = 1 / np.sqrt(1 + misses)
            coef /= coef.sum()
            if k % 4 == 1:
                coef = np.eye(len(pts))[rng.choice(len(pts), p=coef)]
        else:
            coef = np.array([])
        seeds = sample(s, extra, rng, coef, pts, k, a.extra)
        weight = [0.42, 0.85, 0.67, 0.0][k % 4] if len(pts) else 0
        offers = sweep(s, seeds, pts, coef, weight, rng, rng.uniform(0.25, 0.72))
        keys = [key for key in offers if key not in known]
        if not keys:
            continue
        rows = select(s, keys, pts, a.probe)
        for row, v in alias(s, s.x).items():
            rows[row] = max(rows.get(row, 0), v)
        known.update(rows)
        val = add(s, a.name + str(k), rows, pts)
        print("step", k, val, round(monotonic() - t, 2), flush=True)
        if val and val > 624.00001:
            break
    finalize(s, a)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--branches", type=Path)
    cli.add_argument("--menus", type=Path, nargs="+")
    cli.add_argument("--rounds", type=int, default=5)
    cli.add_argument("--seed", type=int, default=9561)
    cli.add_argument("--extra", type=int, default=60)
    cli.add_argument("--probe", type=int, default=150)
    run(cli.parse_args())
