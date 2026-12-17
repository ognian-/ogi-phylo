"""Find short odd-right-side dependencies and replay their signed cuts.

A basis direction is a row of primitive coefficients modulo two restricted
to positive point coordinates. Retain the unrestricted row throughout.
"""

import json
import random
from time import monotonic

import active_parity as ap
import construct_records_bank as banks
import memory_parity_exchange as p
import memory_parity_merge as wire
import numpy as np
import reach_records as rr
from active_parity_project import incidence
from active_parity_survivor import strengthen
from foundry_parity import load
from scipy.sparse import vstack


def parity(s, x, mass, nold, norig, npr, passes=10, limit=250):
    A = s.A[:norig]
    B = s.B[:norig]
    slack = A @ x - B
    ids = np.flatnonzero(slack < 0.501)
    ids = [int(i) for i in ids if i < npr or i >= nold]
    sup = {int(j): i + 1 for i, j in enumerate(np.flatnonzero(x > 1e-8))}
    keys = {}
    for j in ids:
        lo, hi = A.indptr[j : j + 2]
        key = int(B[j]) % 2
        for c, v in zip(A.indices[lo:hi], A.data[lo:hi], strict=True):
            if v % 2 and c in sup:
                key |= 1 << sup[c]
        keys[j] = key
    rng = random.Random(631)
    out = {}
    for r in range(passes):
        basis = {}
        found = 0
        if r == 0:
            order = sorted(ids, key=lambda i: (-mass[i], slack[i]))
        elif r % 2 == 1:
            order = sorted(
                ids,
                key=lambda i: (
                    round(slack[i], 6),
                    -mass[i] * rng.random() * rng.random() + 0.0001 * rng.random(),
                ),
            )
        else:
            order = sorted(
                ids,
                key=lambda i: (max(0.0, slack[i]) + 0.08 * rng.random() ** 3, -mass[i]),
            )
        for j in order:
            key = keys[j]
            terms = 0
            while key > 1:
                c = key.bit_length()
                if c not in basis:
                    terms |= 1 << len(basis)
                    basis[c] = key, terms, j
                    break
                k, t, _ = basis[c]
                key ^= k
                terms ^= t
            if key == 1:
                entries = tuple(
                    sorted(
                        [j]
                        + [
                            v
                            for i, (_, _, v) in enumerate(basis.values())
                            if (terms >> i) & 1
                        ]
                    )
                )
                loss = slack[list(entries)].sum()
                if loss >= 0.999999:
                    continue
                out[entries] = 1.0 - loss
                found += 1
                if found >= max(limit // passes, 5):
                    break
    print(
        "parity", len(ids), len(out), round(max(out.values(), default=0), 7), flush=True
    )
    return sorted(out, key=out.get, reverse=True)[:limit]


def publish(s, active, y, norig, recipes, tag):
    selected = {int(i): float(z) for i, z in zip(active, y, strict=True) if z > 1e-10}
    h, P, C = wire.parse(s.path)
    npr = len(P)
    nold = npr + len(C)
    mandatory = {i for i in selected if i < npr or nold <= i < norig}
    deriv = {}
    for i in sorted(selected):
        if i in mandatory:
            continue
        if i < nold:
            recipe = C[i - npr][1]
        else:
            items = recipes[i - norig]
            recipe = f"K 2 {len(items)} ".encode() + b" ".join(
                f"{j} 1".encode() for j in items
            )
        ids = list(map(int, recipe.split()[3::2]))
        mandatory.update(ids)
        deriv[i] = recipe
    order = {i: j for j, i in enumerate(sorted(mandatory))}
    selected_rows = []
    cuts = []
    for i in order:
        if i < npr:
            selected_rows.append(P[i])
        else:
            row = s.keys[i]
            rhs = int(s.B[i])
            rec = rr.record(dict.fromkeys(row, 1), rhs).encode()
            selected_rows.append((rec, f"P 5 {rhs}".encode()))
    for i, r in deriv.items():
        row = s.A[i]
        coeff = dict(zip(map(int, row.indices), map(int, row.data), strict=True))
        rec = rr.record(coeff, int(s.B[i])).encode()
        cuts.append((rec, wire.remap(r, order)))
    ids = [*order, *deriv]
    path = s.q / (tag + "-minimal.bank")
    path.write_bytes(p.encode(h, selected_rows, cuts))
    v = np.array([selected.get(i, 0.0) for i in ids])
    ap.publish(s.a, tag, path, s.B[ids], np.arange(len(ids)), v)


def run(a):
    s, d = load(a, "merge")
    q = s.q
    b = s.bank
    _, pr, cut = wire.parse(s.path)
    npr = len(pr)
    nold = npr + len(cut)
    norig = len(s.B)
    active = d["active"]
    x = d["x"]
    y = d["y"]
    mass = np.zeros(len(s.B))
    mass[active] = y
    t = monotonic()
    offers = parity(s, x, mass, nold, norig, npr)
    if not offers:
        return
    W = incidence(offers, norig)
    mat, rhs = round_pairs(s.A[:norig], s.B[:norig], W)
    print(
        "offers",
        0,
        len(offers),
        min(rhs - mat @ x),
        max(rhs - mat @ x),
        round(monotonic() - t, 3),
        flush=True,
    )
    ids = np.arange(len(s.B), len(s.B) + len(offers))
    active = np.r_[active, ids]
    recipes = offers
    s.A = vstack([s.A, mat], format="csr")
    s.B = np.r_[s.B, rhs]
    v, x, y, active = ap.restore(b, s.A, s.B, active)
    print("cg", 0, v, len(active), sum(y[active >= norig] > 1e-9), flush=True)
    np.savez(q / "plus.npz", x=x, y=y, active=active, B=s.B)
    (q / "plus.json").write_text(json.dumps(recipes))
    if v > 621.00001:
        publish(s, active, y, norig, recipes, "plus-622")


def round_pairs(A, B, W):
    """Round upward coordinate by coordinate, with the bank's integer scaling."""
    wire.require(
        W.shape[1] == A.shape[0] == len(B)
        and all(m.dtype == np.int64 for m in (W, A, B))
        and (B >= 0).all()
        and (W.data == 1).all()
        and W.has_canonical_format,
        "repeated or scaled parity ingredient",
    )
    bound = max(
        -int(A.data.min(initial=0)), int(A.data.max(initial=0)), int(B.max(initial=0))
    )
    wire.require(bound * int(np.diff(W.indptr).max(initial=0)) < 2**63, "sum extent")
    mat = W @ A
    mat.data = -((-mat.data) // 2)
    mat.eliminate_zeros()
    terms = W @ B
    wire.require(np.all(terms % 2 == 1), "even parity row")
    return mat, -(-terms // 2)


def check(a):
    s, _ = load(a, "merge")
    b = s.bank
    point = banks.decode((s.q / "merge-622.point").read_bytes(), b"POINTS2")
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    wire.require(
        full.verify(point).tolist() == [622], "survivor for original inequalities"
    )
    strengthen(s)
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    wire.require(
        full.verify(point).tolist() == [622], "survivor for strengthened inequalities"
    )
    _, pr, cuts = wire.parse(s.path)
    recipes = json.loads((s.q / "plus.json").read_text())
    for recipe in recipes:
        wire.require(
            recipe
            and sorted(set(recipe)) == recipe
            and all(
                0 <= i < len(s.B) and not len(pr) <= i < len(pr) + len(cuts)
                for i in recipe
            ),
            "invalid primitive index",
        )
    W = incidence(recipes, len(s.B))
    A, B = round_pairs(s.A, s.B, W)
    subset = banks.Bank(b.sites, b.base, A, B, b.labels)
    wire.require(subset.verify(point).tolist() == [622], "parity survivor")
    paid = banks.load(s.q / "plus-622/bank.txt")
    wire.require(paid.verify(point).tolist() == [622], "receipt survivor")
    print(
        "verified",
        len(s.B),
        len(B),
        len(paid.rhs),
        "site excess",
        point[0, : b.sites].sum(),
        "positive occurrences",
        np.flatnonzero(point[0, b.sites :]) + b.sites,
        flush=True,
    )


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("stage", choices=["separate", "check"])
    a = cli.parse_args()
    if a.stage == "separate":
        run(a)
    else:
        check(a)
