"""Price edits of paid supports against the previous 623 point and the working LP."""

import json
from collections import Counter
from time import monotonic

import active_parity as ap
import numpy as np
from active_parity_project import query, trials
from bundles_connect import calc, start


def check(s, keys, x, pt, tag, cap=6000):
    t = monotonic()
    est, A, base, rhs = calc(s, keys)
    delta = rhs - A @ x[: s.bank.sites]
    gap = rhs - A @ pt[: s.bank.sites]
    raw = np.where((delta > 1e-6) | (gap > 0))[0]
    flag = np.where((est[:, 4] > 0) & ((delta + 1 > 1e-6) | (gap >= 0)))[0]
    print(
        "offer",
        tag,
        len(keys),
        len(raw),
        len(flag),
        int(sum(gap > 0)),
        float(delta.max()),
        round(monotonic() - t, 2),
        flush=True,
    )
    ids = np.unique(np.r_[raw, flag])
    if not len(ids):
        return {}
    ids = sorted(
        ids,
        key=lambda i: (
            -(int(gap[i]) + int(est[i, 4]) > 0),
            -delta[i] - int(est[i, 4]),
            i,
        ),
    )[:cap]
    selected = [keys[i] for i in ids]
    got = query(s.original / "network", s.raw, selected, 4_000_000)
    actual = got[:, 2] - base[ids]
    lifts = actual - rhs[ids]
    print(
        "measure",
        tag,
        len(ids),
        Counter(lifts),
        Counter(got[:, 4]),
        round(monotonic() - t, 2),
        flush=True,
    )
    hit = (gap[ids] + lifts > 0) | (delta[ids] + lifts > 1e-6)
    print(
        "paid",
        tag,
        sum(hit),
        sum(gap[ids] + lifts > 0),
        np.max(delta[ids] + lifts),
        round(monotonic() - t, 2),
        flush=True,
    )
    return {selected[j]: int(actual[j]) for j in np.flatnonzero(hit)}


def dump(s, rows, tag):
    (s.q / (tag + ".json")).write_text(json.dumps(list(rows.items())))


def moves(s, x, pt, paid, tag):
    known = set(s.keys.values())
    collected = {}
    for k in range(0, len(paid), 28):
        keys = [
            r
            for r in dict.fromkeys(trials(s.codes, paid[k : k + 28], pt, True))
            if r not in known
        ]
        if keys:
            collected.update(check(s, keys, x, pt, (tag, k), cap=1800))
            known.update(keys)
            dump(s, collected, tag)
    return collected


if __name__ == "__main__":
    cli = ap.args(__doc__)
    a = cli.parse_args()
    s = start(a)
    paid = [s.keys[i] for i in s.act[s.y > 1e-9] if i in s.keys]
    moves(s, s.x, s.pt, paid, "moves")
