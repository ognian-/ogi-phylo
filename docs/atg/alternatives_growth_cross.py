"""Generate small exchange cubes around intersecting successful projections."""

import itertools
from pathlib import Path

import numpy as np
from active_parity_project import query
from alternatives_growth import apply, base_cli, estimate, panel, state
from alternatives_growth_merge import collect


def cube(row, other):
    fixed = sorted(set(row) & set(other))
    choices = sorted(set(row) ^ set(other))
    for k in range(max(0, 2 - len(fixed)), min(len(choices), 32 - len(fixed)) + 1):
        for c in itertools.combinations(choices, k):
            yield tuple(sorted((*fixed, *c)))


def generate(rows, maxbits, total, rng):
    pairs = []
    for i, r in enumerate(rows):
        for other in rows[:i]:
            width = len(set(r) ^ set(other))
            if 2 <= width <= maxbits:
                pairs.append((r, other))
    rng.shuffle(pairs)
    seen = {}
    for r, other in pairs:
        for x in cube(r, other):
            if x not in seen:
                seen[x] = 1
                if len(seen) >= total:
                    return seen
    return seen


def run(a):
    s = state(a)
    pts = panel(s, a.points)
    _, rows = collect(s, a.menus)
    known = set(s.keys.values())
    keys = [
        key
        for key in generate(list(rows), a.bits, a.budget, np.random.default_rng(a.seed))
        if key not in known
    ]
    if not keys:
        raise ValueError("no new supports")
    base, rhs, gap, flag = estimate(s, keys, s.x, pts)
    # A delta of one can exclude any exactly tight assignment. Check each
    # prognosed conflict before passing its credit to the next stage.
    viable = np.max(gap, axis=1) > -1 + 1.0e-6
    ids = np.lexsort((-gap[:, 0], -np.sum(gap[:, 1:] >= 0, axis=1), -flag))
    ids = ids[viable[ids]][: a.probe]
    print("scope", len(keys), int(sum(flag)), int(sum(viable)), len(ids), flush=True)
    if len(ids):
        out = query(
            s.original / "network", s.raw, [keys[i] for i in ids], work=a.work_limit
        )
        up = np.maximum(out[:, 2] - base[ids] - rhs[ids], 0)
        rhs[ids] += up
        gap[ids] += up[:, None]
        print("probe", len(ids), int(sum(up > 0)), int(sum(out[:, 4] > 0)), flush=True)
    keep = np.max(gap, axis=1) > 1.0e-6
    print(
        "metric",
        len(keys),
        int(keep.sum()),
        int((gap[:, 0] > 1.0e-6).sum()),
        list(map(int, np.sum(gap[:, 1:] > 0, axis=0))),
        int(np.max(np.sum(gap[:, 1:] > 0, axis=1))),
        flush=True,
    )
    offers = {keys[i]: int(rhs[i]) for i in np.flatnonzero(keep)}
    full = {key: int(b) for key, b in zip(keys, rhs, strict=True) if b > 0}
    apply(s, a, pts, offers, full)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--menus", nargs="+", type=Path, required=True)
    cli.add_argument("--bits", type=int, default=16)
    cli.add_argument("--budget", type=int, default=240000)
    cli.add_argument("--seed", type=int, default=837)
    cli.add_argument("--work-limit", type=int, default=5_000_000)
    cli.add_argument("--probe", type=int, default=2000)
    run(cli.parse_args())
