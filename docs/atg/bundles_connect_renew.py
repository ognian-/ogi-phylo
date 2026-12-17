"""Generate broader batches, combining independent feedback branches."""

import json
from pathlib import Path
from time import monotonic

import active_parity as ap
import construct_records_bank as banks
import numpy as np
from active_parity_project import query
from bundles_connect import calc
from bundles_connect_fit import close, publish, read, refit
from bundles_connect_follow import resume, truncate
from bundles_connect_grow import grow
from foundry_parity import alias, combine


def union(s, label, branches):
    base = s.extent
    truncate(s)
    for branch in branches:
        if branch.startswith("+"):
            rows = read(s, branch[1:])
        else:
            parent = json.loads((s.q / (branch + ".json")).read_text())
            n = len(parent)
            b = np.load(s.q / (branch + ".npz"))["B"][-n:]
            rows = {tuple(r): int(v) for (r, _), v in zip(parent, b, strict=True)}
        combine(s, rows)
    return refit(s, label, base)


def broad(s, keys, x, p):
    est, A, base, rhs = calc(s, keys)
    delta = rhs - A @ x[: s.bank.sites]
    gap = rhs - A @ p[: s.bank.sites]
    flag = np.where(est[:, 4] > 0)[0]
    flag = sorted(flag, key=lambda i: (-gap[i], -delta[i]))[:150]
    if flag:
        out = query(
            s.original / "network", s.raw, [keys[i] for i in flag], work=6_000_000
        )
        rhs[flag] = np.maximum(rhs[flag], out[:, 2] - base[flag])
    delta = rhs - A @ x[: s.bank.sites]
    gap = rhs - A @ p[: s.bank.sites]
    ids = np.flatnonzero((delta > 1e-6) | (gap > 0))
    print(
        "broad",
        len(keys),
        len(ids),
        len(flag),
        int(sum(gap > 0)),
        round(float(delta.max()), 5),
        flush=True,
    )
    return {keys[i]: int(rhs[i]) for i in ids}


def run(a):
    s = resume(a, a.source)
    if a.point:
        s.pt = banks.decode(a.point.read_bytes(), b"POINTS2")[0]
    rng = np.random.default_rng(a.seed)
    v = union(s, a.label, a.branches)
    known = set(s.keys.values())
    for k in range(a.rounds):
        t = monotonic()
        paid = [s.keys[i] for i in s.act[s.y > 1e-9] if i in s.keys]
        frac = rng.uniform(0.55, 0.9)
        seeds = []
        for row in paid:
            r = set(row)
            if k % 4 == 3:
                others = [b for b in paid if b != row]
                overlap = np.array([len(r.intersection(b)) for b in others])
                alt = others[int(np.argmax(overlap + rng.uniform(0, 4, len(overlap))))]
                core = sorted(r.intersection(alt))
                choices = sorted(r.symmetric_difference(alt))
                n = min(len(choices) // 2, max(0, 30 - len(core)))
                core += rng.choice(choices, n, replace=False).tolist()
                if not core:
                    core = [row[0]]
            else:
                core = rng.choice(
                    row, max(1, int(len(row) * frac)), replace=False
                ).tolist()
            seeds.append(tuple(sorted(core)))
        alpha = [0, 0.18, 0.45, 0.08][k % 4] if a.point else 0
        jitter = rng.uniform(0.15, 0.80)
        values = grow(s, seeds, s.x, s.pt, alpha, rng, jitter)
        keys = [key for key in values if key not in known]
        if not keys:
            continue
        rows = broad(s, keys, s.x, s.pt)
        for row, value in alias(s, s.x).items():
            rows[row] = max(rows.get(row, 0), value)
        if not rows:
            continue
        known.update(rows)
        old = s.extent
        truncate(s)
        combine(s, rows)
        v = refit(s, a.label + str(k), old)
        print("stage", k, v, len(keys), round(monotonic() - t, 2), flush=True)
        if v > a.target - 1 + 1e-5:
            break
    for j in range(a.parity):
        close(s, a.label + "-r" + str(j))
    v = s.bank.base + s.x[: s.bank.sites].sum()
    print("price", v, len(s.B), flush=True)
    if v > 623.00001 or a.publish:
        publish(s, s.act, s.y, s.extent, s.cuts, a.label + "-" + str(int(v) + 1))


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("source")
    cli.add_argument("label")
    cli.add_argument("branches", nargs="*")
    cli.add_argument("--point", type=Path)
    cli.add_argument("--rounds", type=int, default=8)
    cli.add_argument("--parity", type=int, default=1)
    cli.add_argument("--seed", type=int, default=245)
    cli.add_argument("--target", type=int, default=624)
    cli.add_argument("--publish", action="store_true")
    run(cli.parse_args())
