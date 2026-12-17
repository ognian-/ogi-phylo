"""Price earlier projection operands jointly on locked 628 replacement points."""

import argparse
import json
from collections import Counter
from pathlib import Path

import active_parity as ap
import numpy as np
import reach_records as rr
from construct_records import require
from construct_records_bank import decode
from repairs_branch import parse
from repairs_triple_data import ingredients, profiles
from scipy import sparse


def extract(a):
    rows = json.loads(a.bank.with_suffix(".extra").read_text())
    print(
        "bank",
        len(rows),
        Counter((len(parse(row)[0]), len(row)) for row in rows),
        flush=True,
    )
    sites, b, edges, triples = ingredients(
        parse(z) for z in rows if len(parse(z)[0]) in [2, 3]
    )
    print(
        "operands", len(sites), "edges", len(edges), "triples", len(triples), flush=True
    )
    raw = np.array(
        rr.columns(*rr.data(ap.inputs(a.bank.resolve().parents[2]) / "source.pb")),
        dtype=np.uint64,
    )
    labels, groups = profiles(raw, sites)
    col = np.array([v for s in sites for v in s], dtype=np.int32)
    A = sparse.csr_matrix(
        (np.ones(len(col), np.int32), col, np.cumsum([0] + list(map(len, sites)))),
        shape=(len(sites), 667),
    )
    x = np.load(a.bank.with_suffix(".npz"))["x"][:667]
    p = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])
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
        a.out.with_suffix(".npz"),
        q=q.astype(np.int8),
        b=b,
        edges=edges,
        triples=triples,
        labels=labels,
        groups=groups,
        slack=slack,
    )
    a.out.with_suffix(".sites").write_text(json.dumps(sites))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("bank", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    extract(cli.parse_args())
