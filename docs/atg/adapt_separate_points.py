"""Obtain alternate price vectors on the original d1, d3 and d4 banks."""

import argparse
import json
from collections import Counter
from fractions import Fraction as F
from pathlib import Path

import adapt_face_bank as bank
import flow_shape_check as oracle
import numpy as np
from adapt_face_lp import Face
from flow_records import require
from response_records import encode, prior
from response_records_pool import upper
from scipy.optimize import linprog
from scipy.sparse import coo_matrix, hstack, vstack


def decode(raw):
    return {i if isinstance(i, int) else tuple(i): F(s) for i, s in raw}


def validate(x, rows, value, point):
    require(all(v >= 0 for v in point.values()), "negative dual entry")
    require(
        all(
            sum(c * point.get(k, 0) for k, c in a.items()) >= r
            for a, r in rows.values()
        ),
        "infeasible price vector",
    )
    gap = x.base + sum(v for k, v in point.items() if isinstance(k, int)) - value
    require(0 <= gap < F(1, 10**7), f"inexact price vector {gap=}")
    return gap


def informative(name, x):
    g = oracle.native(bank.ROOT / prior.COLD[name][0] / "source.pb")
    obs = oracle.parse_tree(g)[0]
    oracle.check_identity(x.header, obs, g.reference, g.reference_id)
    c = {}
    for changes in obs.values():
        for i, m in changes:
            c.setdefault(i, Counter())[m] += 1
    return sorted(
        i
        for i, d in c.items()
        if sum(v >= 2 for v in d.values()) + int(len(obs) > sum(d.values())) >= 2
    )


def sparse(face, seed):
    rng = np.random.default_rng(seed)
    q = rng.permutation(len(face.c))
    p = rng.permutation(len(face.b))
    r = linprog(face.c[q], face.a[p, :][:, q], face.b[p], method="highs-ds")
    require(r.success, r.message)
    return r.x[np.argsort(q)]


def spread(face, sites):
    # Maximize the sum of clipped prices over informative original sites.
    # x >= 0, 0 <= t_i <= 1, t_i <= x_i.
    n = len(sites)
    m = len(face.c)
    p = np.arange(n)
    link = coo_matrix((-np.ones(n), (p, [face.ids[i] for i in sites])), shape=(n, m))
    eye = coo_matrix((np.ones(n), (p, p)), shape=(n, n))
    a = vstack(
        [
            hstack([face.a, coo_matrix((len(face.b), n))]),
            hstack([link, eye]),
            np.r_[face.c, np.zeros(n)][None, :],
        ],
        format="csr",
    )
    b = np.r_[face.b, np.zeros(n), float(face.value)]
    r = linprog(
        np.r_[np.zeros(m), -np.ones(n)],
        a,
        b,
        bounds=[(0, None)] * m + [(0, 1)] * n,
        method="highs-ds",
    )
    require(r.success, r.message)
    return r.x[:m]


def run(name, folder):
    folder.mkdir()
    x, rows, old = bank.load(name, folder)
    value = F(old["total"])
    face = Face(rows, value - x.base)
    sites = informative(name, x)
    oldpoint = [[k, str(F(n, d))] for k, n, d in old["point"]]
    alt = json.loads((bank.PREVIOUS / "records-pool" / name / "dual.json").read_text())[
        "point"
    ]

    def write(label, raw):
        point = decode(raw)
        gap = validate(x, rows, value, point)
        paid = sum(point.get(i, 0) > 0 for i in sites)
        cap = sum(min(point.get(i, 0), 1) for i in sites)
        result = {
            "case": name,
            "label": label,
            "total": str(value),
            "gap": str(gap),
            "informative": len(sites),
            "positive": paid,
            "cover": str(cap),
            "point": raw,
        }
        (folder / f"{label}.json").write_bytes(encode(result))
        print(name, label, len(sites), paid, float(cap), float(gap), flush=True)

    write("old", oldpoint)
    write("post", alt)
    for label in ("spread", "hold1", "hold2", "hold3", "hold4"):
        point = (
            spread(face, sites)
            if label == "spread"
            else sparse(face, 90000 + int(label[-1]))
        )
        _, raw = upper(x, rows, dict(zip(face.ids, point, strict=True)))
        write(label, raw)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    for name in bank.CASES:
        run(name, args.out / name)
