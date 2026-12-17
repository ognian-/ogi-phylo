"""Price projection ingredients jointly on the full d10 628 repair family."""

import argparse
import json
from collections import Counter
from pathlib import Path

import active_parity as ap
import numpy as np
import reach_records as rr
from construct_records import require
from construct_records_bank import decode
from scipy import sparse


def panel(d):
    rows = np.vstack(
        [
            decode(
                (
                    d / "branch" / ("next.points" if not i else f"next.{i}.points")
                ).read_bytes(),
                b"POINTS2",
            )
            for i in range(20)
        ]
    )
    require(
        rows.shape == (1226, 1441)
        and np.all(rows[:, :667].sum(axis=1) == 253)
        and len({p.tobytes() for p in rows[:, :667]}) == len(rows),
        "d10 628 repairs",
    )
    return rows


def ingredients(all_rows):
    ids = {}
    costs = []
    adj = {}
    triples = {}

    def get(a, b):
        i = ids.setdefault(tuple(a), len(ids))
        if i == len(costs):
            costs.append(b)
        require(costs[i] == b, "ambiguous debit")
        return i

    for z in all_rows:
        if len(z) == 7:
            _, _, r, l, m, a, b = z
            i, j = get(a, l), get(b, m)
            adj[tuple(sorted((i, j)))] = r
        elif len(z) == 3:
            sets, ds, r = z
            key = tuple(sorted(get(a, b) for a, b in zip(sets, ds, strict=True)))
            (triples if len(key) == 3 else adj)[key] = r
        else:
            raise RuntimeError("unsupported payload")
    return (
        list(ids),
        np.asarray(costs),
        np.asarray([(*k, v) for k, v in adj.items()]),
        np.asarray([(*k, v) for k, v in triples.items()]),
    )


def profiles(raw, sites):
    require(raw.max() < 4 and raw.shape == (667, 298), "alphabet")
    labels = np.empty((len(sites), 298), dtype=np.uint16)
    groups = {}
    group_id = np.empty(len(sites), dtype=np.int32)
    for i, ss in enumerate(sites):
        ss = list(ss)
        require(
            0 < len(ss) <= 32
            and sorted(set(ss)) == ss
            and 0 <= min(ss) <= max(ss) < 667,
            "support",
        )
        names = np.arange(len(ss), dtype=np.uint64) * 2
        codes = (raw[ss] << names[:, None]).sum(0)
        _, first, inverse = np.unique(codes, return_index=True, return_inverse=True)
        labels[i] = first[inverse]
        group_id[i] = groups.setdefault(labels[i].tobytes(), len(groups))
    return labels, group_id


def extract(args):
    d = args.origin
    bank = args.bank or d / "branch/pass6"
    p = (
        np.vstack([decode(f.read_bytes(), b"POINTS2") for f in args.points])
        if args.points
        else panel(d)
    )
    x = np.load(bank.with_suffix(".npz"))["x"][:667]
    rows = json.loads(bank.with_suffix(".extra").read_text())
    for name in args.plus:
        rows.extend(json.loads(name.read_text()))
    sites, b, edges, triples = ingredients(rows)
    print("sites", len(sites), "edges", len(edges), "triples", len(triples), flush=True)
    raw = np.array(
        rr.columns(*rr.data(ap.inputs(d.resolve().parent) / "source.pb")),
        dtype=np.uint64,
    )
    labels, groups = profiles(raw, sites)
    col = np.array([v for s in sites for v in s], dtype=np.int32)
    A = sparse.csr_matrix(
        (np.ones(len(col), np.int32), col, np.cumsum([0] + list(map(len, sites)))),
        shape=(len(sites), 667),
    )
    q = A @ p[:, :667].T.astype(np.int32) - b[:, None]
    slack = A @ x - b
    print(
        "partitions",
        groups.max() + 1,
        "residual profiles",
        len({a.tobytes() for a in q}),
        "min",
        Counter(q.min(axis=1)),
        flush=True,
    )
    require(q.min() >= 0 and q.max() < 128, "residual")
    np.savez(
        args.out.with_suffix(".npz"),
        q=q.astype(np.int8),
        b=b,
        edges=edges,
        triples=triples,
        labels=labels,
        groups=groups,
        slack=slack,
    )
    args.out.with_suffix(".sites").write_text(json.dumps(sites))


class Bank:
    def __init__(self, prefix):
        self.prefix = prefix
        d = np.load(prefix.with_suffix(".npz"))
        self.sites = json.loads(prefix.with_suffix(".sites").read_text())
        for key in d.files:
            setattr(self, key, d[key])

    def offer(self, ids, r):
        return [[self.sites[i] for i in ids], [int(self.b[i]) for i in ids], int(r)]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("origin", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--bank", type=Path)
    cli.add_argument("--points", nargs="*", type=Path)
    cli.add_argument("--plus", nargs="*", type=Path, default=[])
    extract(cli.parse_args())
