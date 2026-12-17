"""Grow d10 metric projections against several compatible challenge vectors."""

import json
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import query, trials
from bundles_connect import calc
from bundles_connect_fit import close, publish, refit
from bundles_connect_follow import resume, truncate
from foundry_parity import combine


def load(a):
    parent = a.results / "atg-bundles.I7Sm4FPE/connect"
    path = parent if a.source in ("q1", "cap-r0") else a.work
    s = resume(SimpleNamespace(work=path, results=a.results, binary=a.binary), a.source)
    s.a = a
    s.q = a.work
    s.parent = parent
    wire.require(
        s.bank.columns == 1441
        and s.bank.base == 375
        and (s.A @ s.x - s.B).min() >= -1.0e-6,
        "foreign or infeasible LP",
    )
    return s


def panel(s, paths):
    full = banks.Bank(s.bank.sites, s.bank.base, s.A, s.B, s.bank.labels)
    vectors = []
    for path in paths:
        pts = banks.decode(path.read_bytes(), b"POINTS2")
        wire.require(
            np.all(np.isin(full.objective(pts), [624, 625])),
            "expected score 624 or 625",
        )
        misses = (full.evaluate(pts) < 0).sum(axis=0)
        print("history", path.name, len(pts), list(map(int, misses)), flush=True)
        for p in pts:
            if not any((old == p).all() for old in vectors):
                vectors.append(p)
    wire.require(len(vectors) <= 64, "point budget")
    return np.array(vectors, dtype=np.int64).reshape(-1, s.bank.columns)


def terms(s, keys, x, pts):
    est, A, base, rhs = calc(s, keys)
    trial = np.column_stack([x, *pts])[: s.bank.sites]
    gap = rhs[:, None] - A @ trial
    return est, base, rhs, gap


def select(s, keys, x, pts, limit=2500):
    if not keys:
        return {}
    t = monotonic()
    est, base, rhs, gap = terms(s, keys, x, pts)
    flags = est[:, 4]
    fast = np.sum(gap > 1e-6, axis=1)
    ids = np.flatnonzero((fast > 0) | ((flags > 0) & (np.max(gap, axis=1) > -1 + 1e-6)))
    print(
        "survey",
        len(keys),
        len(ids),
        list(map(int, (gap > 1e-6).sum(axis=0))),
        list(np.round(gap.max(axis=0), 5)),
        round(monotonic() - t, 2),
        flush=True,
    )
    if not len(ids):
        return {}
    ids = sorted(ids, key=lambda i: (-fast[i], -gap[i, 0] - flags[i], i))[:limit]
    got = query(s.original / "network", s.raw, [keys[i] for i in ids], work=5_000_000)
    actual = got[:, 2] - base[ids]
    gains = gap[ids] + (actual - rhs[ids])[:, None]
    rows = {
        keys[i]: int(actual[j]) for j, i in enumerate(ids) if np.max(gains[j]) > 1e-6
    }
    print(
        "retain",
        len(rows),
        int(sum(got[:, 4] > 0)),
        list(map(int, (gains > 1e-6).sum(axis=0))),
        round(monotonic() - t, 2),
        flush=True,
    )
    return rows


def add(s, tag, offers, pts):
    old = s.extent
    (s.q / f"{tag}-offers.json").write_text(json.dumps(list(offers.items())))
    if not offers:
        return
    truncate(s)
    combine(s, offers)
    val = refit(s, tag, old)
    misses = np.sum(s.A @ pts.T < s.B[:, None] - 1.0e-6, axis=0)
    print("scan", tag, val, len(s.B), list(map(int, misses)), flush=True)
    return val


def finalize(s, a):
    for k in range(a.parity):
        close(s, a.name + "-r" + str(k))
    value = s.bank.base + s.x[: s.bank.sites].sum()
    print("endpoint", value, len(s.B), flush=True)
    if value > 624.00001 or a.publish:
        publish(s, s.act, s.y, s.extent, s.cuts, a.name + "-" + str(int(value) + 1))


def base_cli(description):
    cli = ap.args(description)
    cli.add_argument("source")
    cli.add_argument("name")
    cli.add_argument("points", nargs="*", type=Path)
    cli.add_argument("--parity", type=int, default=0)
    cli.add_argument("--publish", action="store_true")
    return cli


def edits(a):
    s = load(a)
    pts = panel(s, a.points)
    paid = [s.keys[i] for i in s.act[s.y > 1.0e-9] if i in s.keys]
    seen = set(s.keys.values())
    rows = {}
    for k in range(0, len(paid), 24):
        keys = [
            r
            for r in dict.fromkeys(trials(s.codes, paid[k : k + 24], s.x, True))
            if r not in seen
        ]
        rows.update(select(s, keys, s.x, pts))
        seen.update(keys)
    add(s, a.name, rows, pts)
    finalize(s, a)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument(
        "--check-panel",
        type=int,
        choices=(624, 625),
        help="verify the supplied complete assignments on this source and exit without growing",
    )
    args = cli.parse_args()
    if args.check_panel:
        state = load(args)
        pts = panel(state, args.points)
        full = banks.Bank(
            state.bank.sites, state.bank.base, state.A, state.B, state.bank.labels
        )
        scores = full.verify(pts)
        wire.require(
            np.all(scores == args.check_panel), "unexpected complete assignment cost"
        )
        print("checked", len(state.B), full.columns, len(pts), list(map(int, scores)))
    else:
        edits(args)
