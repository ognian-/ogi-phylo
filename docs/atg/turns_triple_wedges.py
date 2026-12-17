"""Look for new three-way premiums by joining two prior positive pairs on a center."""

import argparse
import ctypes
import json
from collections import Counter
from pathlib import Path

import active_parity as ap
import numpy as np
import reach_records as rr
from construct_records import require
from construct_records_bank import decode
from cursors_cover_triples import nullity


def extract(args):
    d = np.load(args.bank.with_suffix(".npz"))
    x = d["x"][:667]
    rows = json.loads(args.bank.with_suffix(".extra").read_text())
    ids = {}
    costs = []
    adj = []

    def get(a, b):
        i = ids.setdefault(tuple(a), len(ids))
        if i == len(costs):
            costs.append(b)
            adj.append({})
        require(costs[i] == b, "ambiguous debit")
        return i

    for z in rows:
        if len(z) != 7:
            continue
        _, _, r, l, m, a, b = z
        i, j = get(a, l), get(b, m)
        adj[i][j] = adj[j][i] = r
    sites = list(ids)
    raw = np.array(
        rr.columns(*rr.data(ap.inputs(args.out.resolve().parents[2]) / "source.pb")),
        dtype=np.uint64,
    )
    require(raw.max() < 4 and raw.shape == (667, 298), "alphabet")
    slack = np.empty(len(sites))
    labels = np.zeros((len(sites), 298), dtype=np.uint16)
    points = (
        decode(args.points.read_bytes(), b"POINTS2")
        if args.points
        else np.empty((0, 1441), dtype=np.int64)
    )
    residual = np.empty((len(sites), len(points)), dtype=np.int64)
    for i, ss in enumerate(sites):
        ss = list(ss)
        require(0 < len(ss) <= 32, "width")
        slack[i] = x[ss].sum() - costs[i]
        residual[i] = points[:, ss].sum(1) - costs[i]
        names = np.arange(len(ss), dtype=np.uint64) * 2
        codes = (raw[ss] << names[:, None]).sum(0)
        labels[i] = np.unique(codes, return_inverse=True)[1]
    require(slack.min() > -1e-6 and np.all(residual >= 0), "premises")
    print(
        "sites",
        len(sites),
        "edges",
        sum(map(len, adj)) // 2,
        "wedges",
        sum(len(v) * (len(v) - 1) // 2 for v in adj),
        flush=True,
    )
    lib = ctypes.CDLL(str(args.library.resolve()))
    lib.batch.argtypes = [
        ctypes.c_void_p,
        ctypes.c_uint,
        ctypes.c_void_p,
        ctypes.c_uint,
        ctypes.c_void_p,
    ]

    def rank(queries):
        queries = np.ascontiguousarray(queries, dtype=np.uint32)
        out = np.zeros(len(queries), dtype=np.uint16)
        require(
            queries.ndim == 2
            and queries.shape[1] == 3
            and lib.batch(
                labels.ctypes.data,
                len(labels),
                queries.ctypes.data,
                len(queries),
                out.ctypes.data,
            )
            == 0
            and out.max(initial=0) < 298,
            "rank computation",
        )
        return out.astype(np.int32)

    seq = []
    rng = np.random.default_rng(42)
    test = rng.integers(0, len(sites), size=(300, 3))
    for (a, b, c), r in zip(test, rank(test), strict=True):
        expected = nullity(
            (1 << u) | (1 << (300 + v)) | (1 << (600 + w))
            for u, v, w in zip(
                labels[a].tolist(), labels[b].tolist(), labels[c].tolist(), strict=True
            )
        )
        require(r == expected, "reference rank")
    counters = Counter()
    offers = {}
    checked = 0

    def flush(seq):
        nonlocal checked
        if not seq:
            return
        z = np.vstack(seq)
        seq.clear()
        if len(z) > args.budget - checked:
            z = z[: args.budget - checked]
        checked += len(z)
        r = rank(z)
        a, b, c = z.T
        loss = r - (slack[a] + slack[b] + slack[c])
        chosen = loss > 1e-6
        if len(points):
            hit = (residual[a] + residual[b] + residual[c] < r[:, None]).any(axis=1)
            counters["integer"] += int(hit.sum())
            chosen |= hit
        z1 = z[chosen]
        counters["positives"] += int(sum(r > 0))
        counters["raw"] += len(z1)
        if len(z1):
            rank_bc = rank(z1[:, [1, 2, 2]])
            for t, bonus, o, gap in zip(
                z1, r[chosen], rank_bc, loss[chosen], strict=True
            ):
                i, j, k = map(int, t)
                p, q = adj[i][j], adj[i][k]
                if bonus <= max(p, q, o) or 2 * bonus <= p + q + o:
                    continue
                counters["strict"] += int(bonus * 2 > p + q + o + 1)
                key = tuple(sorted((i, j, k)))
                offers[key] = (float(gap), int(bonus))
        print("checked", checked, counters, "unique", len(offers), flush=True)

    for i in sorted(range(len(sites)), key=lambda t: (-len(adj[t]), t)):
        a = adj[i]
        if args.tight:
            require(len(points) == 1, "one exact challenge for tight mode")
            a = {
                j: r
                for j, r in a.items()
                if residual[i, 0] == r and residual[j, 0] == 0
            }
        if len(a) < 2:
            continue
        neigh = np.array(list(a), np.int32)
        # Tight sides first. Prune expensive combinations as a heuristic.
        price = np.array(list(a.values())) - slack[neigh] - slack[i]
        order = np.argsort(-price, kind="stable")[: args.degree]
        j, k = np.triu_indices(len(order), 1)
        good = price[order][j] + price[order][k] + slack[i] > 1e-6
        j = neigh[order[j]]
        k = neigh[order[k]]
        if len(points):
            good |= (
                residual[j] + residual[k] + residual[i]
                < np.array([a[u] for u in j])[:, None]
                + np.array([a[u] for u in k])[:, None]
            ).any(axis=1)
        if good.any():
            seq.append(
                np.column_stack(
                    (np.full(good.sum(), i, dtype=np.int32), j[good], k[good])
                )
            )
        if sum(map(len, seq)) >= 100000:
            flush(seq)
        if checked >= args.budget:
            break
    flush(seq)
    chosen = sorted(offers, key=lambda k: (-offers[k][0], k))
    rows = [
        [[list(sites[i]) for i in k], [costs[i] for i in k], offers[k][1]]
        for k in chosen
    ]
    print("offers", len(rows), "best", [(k, offers[k]) for k in chosen[:4]], flush=True)
    args.out.write_text(json.dumps(rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("bank", type=Path)
    cli.add_argument("library", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--points", type=Path)
    cli.add_argument("--budget", type=int, default=2000000)
    cli.add_argument("--tight", action="store_true")
    cli.add_argument("--degree", type=int, default=96)
    extract(cli.parse_args())
