"""Regrow paired supports on reconstructed LPs using old and fresh assignments."""

import json
from time import monotonic

import numpy as np
from active_parity_project import query
from alternatives_growth import base_cli, duos, estimate, panel, representative, state
from bundles_connect_fit import publish
from preserve_growth import add


def seeds(s, pts, focus, extra, frac, rng):
    # Prefer broad rows which are tight on the most recent survivor, including
    # rows that no longer appear in today's basis.
    paid = [int(i) for i in s.act[s.y > 1.0e-9] if i in s.keys]
    ids = np.fromiter(s.keys, dtype=np.int64)
    cold = np.flatnonzero(
        (s.A @ pts[focus] == s.B)
        & (s.A @ s.x < s.B + 0.9)
        & (np.diff(s.A.indptr) >= 14)
    )
    cold = np.setdiff1d(np.intersect1d(ids, cold), paid)
    paid.extend(rng.choice(cold, min(extra, len(cold)), replace=False).tolist())
    out = []
    for i in paid:
        row = s.keys[i]
        n = max(1, int(len(row) * frac))
        if (len(row) - n) % 2:
            n += 1
        if n >= len(row) and n >= 4:
            n -= 2
        out.append(tuple(sorted(rng.choice(row, n, replace=False).tolist())))
    return out


def grow(s, pts, front, cost, noise, keep, rng, probe):
    t = monotonic()
    known = set(s.keys.values())
    choices = representative(s, cost)
    costs = cost[: s.bank.sites] + s.single
    screen = {}
    total = 0
    for _ in range(16):
        front = list(dict.fromkeys(c for c in front if len(c) <= 30))
        if not front:
            break
        listed = duos(
            s.q / "duos.so",
            s.raw,
            front,
            choices,
            costs,
            keep,
            int(rng.integers(2**30)),
            noise,
        )
        keys = [
            tuple(sorted((*c, i, j)))
            for c, pairs in zip(front, listed.tolist(), strict=True)
            for i, j, d in pairs
            if d >= 0
        ]
        if len(keys) != len(front) * keep:
            raise ValueError("duos keep too large")
        base, rhs, gap, flag = estimate(s, keys, cost, pts)
        scores = gap[:, 0] + 0.62 * flag + rng.random(len(keys)) * (0.2 + 0.65 * noise)
        top = np.arange(len(front)) * keep + np.argmax(
            scores.reshape(len(front), keep), axis=1
        )
        front = [keys[i] for i in top]
        high = np.maximum(
            gap.max(axis=1), rhs - np.array([sum(s.x[i] for i in k) for k in keys])
        )
        for i in np.flatnonzero(
            (high > 1.0e-6) | ((flag > 0) & (high > -1.0 + 1.0e-6))
        ):
            if keys[i] not in known:
                screen[keys[i]] = True
        total += len(keys)
    print("traverse", total, len(screen), round(monotonic() - t, 3), flush=True)
    keys = list(screen)
    if not keys:
        return {}, {}
    base, rhs, gap, flag = estimate(s, keys, s.x, pts)
    ids = np.flatnonzero(flag)
    ids = sorted(ids, key=lambda i: (-np.sum(gap[i, 1:] >= 0), -gap[i, 0], i))[:probe]
    if ids:
        out = query(
            s.original / "network", s.raw, [keys[i] for i in ids], work=5_000_000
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
        round(monotonic() - t, 3),
        flush=True,
    )
    offers = {keys[i]: int(rhs[i]) for i in np.flatnonzero(keep)}
    full = {key: int(b) for key, b in zip(keys, rhs, strict=True) if b > 0}
    return offers, full


def run(a):
    s = state(a)
    pts = panel(s, a.points)
    s.pt = pts[0]
    rng = np.random.default_rng(a.seed)
    for k in range(a.rounds):
        tag = a.name + str(k)
        count = np.sum(s.A @ pts.T < s.B[:, None], axis=0)
        w = 1 / (count + 1.0)
        w /= w.sum()
        focus = int(rng.choice(len(pts), p=w))
        point = pts[focus] if k % 2 == 0 else w @ pts
        alpha = [0.64, 0.18, 0.90, 0.0][k % 4]
        cost = (1 - alpha) * s.x + alpha * point
        frac = rng.uniform(0.36, 0.86)
        noise = rng.uniform(0.65, 2.1)
        front = seeds(s, pts, focus, a.extra, frac, rng)
        print("route", tag, focus, alpha, len(front), frac, noise, flush=True)
        offers, full = grow(s, pts, front, cost, noise, a.keep, rng, a.probe)
        (s.q / f"{tag}-pool.json").write_text(json.dumps(list(full.items())))
        value = add(s, tag, offers, pts)
        if value and value > 625.00001:
            break
    score = 375 + s.x[:667].sum()
    print("endpoint", score, len(s.B), flush=True)
    if score > 625.00001 or a.publish:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(score) + 1))


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--rounds", type=int, default=5)
    cli.add_argument("--keep", type=int, default=20)
    cli.add_argument("--extra", type=int, default=100)
    cli.add_argument("--seed", type=int, default=198)
    cli.add_argument("--probe", type=int, default=512)
    run(cli.parse_args())
