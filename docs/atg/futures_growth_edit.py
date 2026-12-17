"""Reconstruct fresh one-step supports and test conditional prices before refitting."""

import argparse
import ctypes
import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from futures_growth import audit, collect, prices
from futures_growth_integer import check, recover
from futures_growth_select import margins
from repairs_growth_edit import plan
from stitches_growth_cuts import edges, parts, words
from stitches_growth_grade import chunks


def census(lib, raw, keys):
    require(
        raw.shape == (667, 298) and raw.flags.c_contiguous and raw.dtype == np.uint8,
        "raw shape",
    )
    packed = np.zeros((len(keys), 65), np.int32)
    for i, k in enumerate(keys):
        packed[i, : 1 + len(k)] = [len(k), *k]
    out = np.zeros((len(keys), 3), np.int32)
    fn = ctypes.CDLL(str(lib.resolve())).census
    I, P = ctypes.c_int, ctypes.c_void_p
    fn.argtypes = [P, P, I, P]
    fn.restype = I
    require(
        fn(raw.ctypes.data, packed.ctypes.data, len(keys), out.ctypes.data), "census"
    )
    return packed, out.T


def variations(parents, choices, mandatory):
    for k in parents:
        core = [k, *[k[:j] + k[j + 1 :] for j in range(len(k))]]
        for x in core:
            if len(x) >= 2 and (not mandatory or mandatory.intersection(x)):
                yield x
            if len(x) >= 32:
                continue
            for site in choices:
                if site not in x and (
                    not mandatory or site in mandatory or mandatory.intersection(x)
                ):
                    yield tuple(sorted((*x, site)))


def run(a):
    t = monotonic()
    prior = np.load(a.data)
    raw = np.ascontiguousarray(prior["raw"], dtype=np.uint8)
    x = np.load(a.lp)["x"][:667]
    singles, choices = plan(raw, x)
    panel = np.vstack([chunks(p) for p in a.points])[:, :667]
    require((panel.sum(axis=1) == 253).all(), "witness score")
    cost = np.ascontiguousarray(panel + singles, np.int32)
    pivots = [tuple(s) for f in a.source for s, _, _, _ in json.loads(f.read_bytes())]
    if a.parents:
        owner = np.loadtxt(a.owner, dtype=np.int64)
        mandatory = set(np.flatnonzero((panel < owner).any(axis=0)))
        q = prior["packed"]
        idx = (np.isin(q[:, 1:33], list(mandatory))).sum(axis=1)
        rng = np.random.default_rng(a.seed)
        rank = idx + np.maximum(0, 1.0 - prior["slack"]) + rng.random(len(idx))
        pivots += [
            tuple(map(int, q[i, 1 : q[i, 0] + 1]))
            for i in np.argsort(-rank)[: a.parents]
        ]
    else:
        mandatory = set()
    pivots = list(dict.fromkeys(pivots))
    print("start", len(pivots), len(choices), len(mandatory), len(panel), flush=True)
    stats = np.zeros(8, int)
    allrows = []
    standalone = {}
    used = set()
    for r in range(0, len(pivots), 8):
        batch = sorted(
            set(variations(pivots[r : r + 8], choices, mandatory)).difference(used)
        )
        used.update(batch)
        if not batch:
            continue
        M, measure = census(a.lib, raw, batch)
        n, _k, h = measure
        inc = incidence(batch, 667)
        bound = n - 1 + h
        debit = bound - inc @ singles
        sl = inc @ x - debit
        eligible = (h <= 1) & (debit > 0)
        live = np.flatnonzero(eligible & (sl >= -1.0e-7) & (sl < a.threshold))
        answer = []
        if len(live):
            quotes, _info = prices(
                a.lib,
                raw,
                M[live],
                debit[live],
                singles,
                x[None, :],
                np.zeros((len(live), 1), np.int32),
                a.iter,
                2,
            )
            answer += collect(M[live], debit[live], quotes)
        integer = inc @ panel.T - debit[:, None]
        touch = integer.min(axis=1)
        for i in np.flatnonzero((h <= 1) & ((sl < -1.0e-6) | (touch < 0))):
            standalone[batch[i]] = int(debit[i])
        probes = 0
        for level in (0, 1):
            ids = np.flatnonzero(eligible & (touch == 0) & (h == level))
            if not len(ids):
                continue
            f = check(a.lib, raw, M[ids], bound[ids], cost, level)
            rows, _ = recover(raw, singles, cost, M[ids], debit[ids], f)
            probes += len(rows)
            answer += rows
        stats += [
            len(batch),
            int((h == 0).sum()),
            int((h == 1).sum()),
            len(live),
            int((eligible & (touch == 0)).sum()),
            len(answer) - probes,
            probes,
            len(answer),
        ]
        allrows += answer
        if not r % 40:
            print(
                "step",
                r,
                stats.tolist(),
                len(standalone),
                round(monotonic() - t, 1),
                flush=True,
            )
    rows = list(
        {
            (tuple(s), tuple(terms)): (s, b, terms, w) for s, b, terms, w in allrows
        }.values()
    )
    audit(rows, raw, singles, x[None, :])
    for s, b in standalone.items():
        obs = words(raw, s)
        require(
            len(obs) - 1 + int(len(parts(obs, edges(obs))) > 1) - sum(singles[list(s)])
            == b,
            "debit",
        )
    print(
        "final",
        stats.tolist(),
        len(standalone),
        len(rows),
        round(monotonic() - t, 2),
        flush=True,
    )
    if rows:
        _, net = margins(rows, panel)
        print("coverage", int((net > 0).any(axis=0).sum()), flush=True)
    a.out.with_suffix(".single").write_text(json.dumps(list(standalone.items())))
    a.out.with_suffix(".cuts").write_text(json.dumps(rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["data", "lp", "lib", "owner", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    cli.add_argument("--source", nargs="+", type=Path, required=True)
    cli.add_argument("--parents", type=int, default=0)
    cli.add_argument("--seed", type=int, default=5)
    cli.add_argument("--iter", type=int, default=10)
    cli.add_argument("--threshold", type=float, default=0.4)
    run(cli.parse_args())
