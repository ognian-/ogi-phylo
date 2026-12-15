"""Finite mixed-row proposals from local shape disagreements, see flow_shape.md."""

import argparse
import csv
import json
import warnings
from functools import cache
from itertools import combinations
from pathlib import Path

import geo_shape as g
import numpy as np
from scipy.optimize import OptimizeWarning, linprog
from scipy.sparse import coo_matrix

D = 10**6
OLD = g.ROOT.parent / "ogi-phylo-results/atg-geometry.ymScrxGV/shapes/results.tsv"


def key(t):
    if isinstance(t, int):
        return 1 << t, 0
    a, x = key(t[0])
    b, y = key(t[1])
    return a | b, x | y | (1 << (a | b))


@cache
def layout(names, wide):
    quads = list(combinations(names, 4))
    panels = quads + (list(combinations(names, 5)) if wide else [])
    edges = []
    for part in combinations(names, 3):
        q = [i for i, f in enumerate(quads) if set(part) <= set(f)]
        edges.extend((q[0], j) for j in q[1:])
    if wide:
        edges.extend(
            (i, j)
            for i, a in enumerate(quads)
            for j, b in enumerate(panels)
            if len(b) == 5 and set(a) <= set(b)
        )
    links = []
    for i, j in edges:
        common = tuple(sorted(set(panels[i]) & set(panels[j])))
        codes = [key(t)[1] for t in g.trees(common)]
        permutation = [sorted(codes).index(z) for z in codes]

        def orient(k, permutation=permutation, common=common):
            return [permutation[s] for s in g.projection(panels[k], common)]

        links.append((i, j, orient(i), orient(j), len(codes)))
    return panels, links


def partition(values):
    """Integral partition into arbitrary independently priced groups."""
    k = len(values[0])
    scores = np.zeros(1 << k, dtype=np.int64)
    slots = np.zeros((1 << k, values[0].shape[1]), dtype=np.int64)
    for v in values:
        for i, col in enumerate(v):
            slots[1 << i : 2 << i] = slots[: 1 << i] + col
        scores = np.maximum(scores, slots.min(axis=1))
    for mask in range(1, len(scores)):
        x = (mask - 1) & mask
        while x and x > mask ^ x:
            scores[mask] = max(scores[mask], scores[x] + scores[mask ^ x])
            x = (x - 1) & mask
    return int(scores[-1])


def solve(names, prices, groups, k, base, linked=True, wide=False):
    """LP search only. Recompute the entire claim in fixed integer units."""
    panels, edges = layout(names, wide)
    if not linked:
        edges = []
    starts = np.cumsum([0] + [len(g.trees(q)) for q in panels])
    m = int(starts[-1])
    n = len(panels)
    # Rows 0..k-1 are block capacities. The remaining rows bound a floor
    # variable per factor by its price at each possible rooted shape.
    rr = []
    cc = []
    dd = []
    cols = []
    for i, q in enumerate(prices):
        for r, v in enumerate(q):
            nz = np.flatnonzero(v)
            if not len(nz):
                continue
            j = len(cols)
            cols.append((i, r))
            rr.extend(groups[r])
            cc.extend([j] * len(groups[r]))
            dd.extend([1] * len(groups[r]))
            rr.extend(k + starts[i] + nz)
            cc.extend([j] * len(nz))
            dd.extend(-v[nz])
    cursor = len(cols)
    for a, b, x, y, w in edges:
        for i, mp, sign in ((a, x, -1), (b, y, 1)):
            rr.extend(range(k + starts[i], k + starts[i + 1]))
            cc.extend(cursor + np.array(mp))
            dd.extend([sign] * len(mp))
        cursor += w
    rr.extend(range(k, k + m))
    cc.extend(np.repeat(np.arange(cursor, cursor + n), np.diff(starts)))
    dd.extend([1] * m)
    A = coo_matrix((dd, (rr, cc)), shape=(k + m, cursor + n)).tocsc()
    obj = np.r_[np.ones(k), np.zeros(m)]
    with warnings.catch_warnings():
        warnings.filterwarnings(
            "ignore", "Unrecognized options detected", OptimizeWarning
        )
        sol = linprog(
            obj,
            A_ub=-A[:, : len(cols)].T,
            b_ub=np.zeros(len(cols)),
            A_eq=A[:, len(cols) :].T,
            b_eq=np.r_[np.zeros(cursor - len(cols)), np.ones(n)],
            method="highs-ds",
            options={"threads": 1},
        )
    g.check(sol.success, sol.message)
    dual = np.r_[-sol.ineqlin.marginals, sol.eqlin.marginals]
    # Clip only the proposed payments to the exact remaining capacity.
    # No condition on the sign of a message is needed.
    charges = []
    messages = []
    left = [D] * k
    tables = [[0] * len(g.trees(q)) for q in panels]
    for j, (i, r) in enumerate(cols):
        paid = min([max(0, round(float(dual[j]) * D))] + [left[b] for b in groups[r]])
        if paid:
            charges.append([i, list(groups[r]), paid])
            for b in groups[r]:
                left[b] -= paid
            for s, z in enumerate(prices[i][r]):
                tables[i][s] += paid * int(z)
    p = len(cols)
    for a, b, x, y, w in edges:
        v = [round(float(t) * D) for t in dual[p : p + w]]
        p += w
        if not any(v):
            continue
        messages.append([a, b, v])
        for i, mp, sign in ((a, x, 1), (b, y, -1)):
            for s, z in enumerate(mp):
                tables[i][s] += sign * v[z]
    raw = D * base + sum(min(t) for t in tables)
    cert = {
        "D": D,
        "wide": wide,
        "pay": charges,
        "messages": messages,
        "raw": raw,
        "lower": -(-raw // D),
    }
    # This assertion measures solution quality, never establishes validity.
    g.check(abs(raw / D - (base + sol.fun)) < 0.003, (raw / D, base + sol.fun))
    marginal = sol.x
    mu = np.stack(
        [marginal[k + starts[i] : k + starts[i + 1]] for i in range(len(prices))]
    )
    return cert, marginal[:k], mu


def experiment(row, old):
    names, panel, rest, meta = g.read_panel(g.DATA, row)
    k = panel.shape[1]
    units = [(i,) for i in range(k)]
    pairs = list(combinations(range(k), 2))
    raw = panel - panel.min(axis=0)
    base = rest + int(panel.min(axis=0).sum())
    groups = units + pairs
    bundle = np.concatenate(
        (raw, np.stack([raw[:, b] + raw[:, c] for b, c in pairs], axis=1)), axis=1
    )
    prices = np.stack([g.cells(names, q, bundle) for q in combinations(names, 4)])
    singles = prices[:, :k]
    five = max(
        [int(old["quartet"])]
        + [
            base + int(g.cells(names, q, raw).sum(axis=0).min())
            for q in combinations(names, 5)
        ]
    )
    certs = {}

    def propose(tag, fs=singles, gs=units, **kwargs):
        c, pi, mu = solve(names, fs, gs, k, base, **kwargs)
        certs[tag] = c
        return pi, mu

    propose("separate", linked=False)
    pi, mu = propose("network")
    propose("hubs", wide=True)
    # A single paid union family may be used on any of the four-tip panels.
    # Compare against a stronger-than-random control with the same exact cells.
    mean = np.einsum("qbs,qs->qb", prices[:, k:], mu)
    reduced = mean.max(axis=0) - np.array([pi[b] + pi[c] for b, c in pairs])
    direct = prices[:, k:].min(axis=2).max(axis=0)
    affected = prices[:, k:] - np.stack(
        [singles[:, b] + singles[:, c] for b, c in pairs], axis=1
    )
    coarse = affected.sum(axis=(0, 2))
    proposals = {
        "plain": int(direct.argmax()),
        "uniform": int(coarse.argmax()),
        "pressure": int(np.round(reduced, 8).argmax()),
    }
    for tag, i in proposals.items():
        propose(tag, prices[:, [*range(k), k + i]], units + [pairs[i]])
    propose("mixed_loose", prices, groups, linked=False)
    propose("mixed", prices, groups)
    proposed = certs["mixed"]
    scores = {s: c["lower"] for s, c in certs.items()}
    quad = base + partition(singles)

    # A geometry-free packing on the very same merged price menu.
    @cache
    def matching(mask):
        if not mask:
            return 0
        b = (mask & -mask).bit_length() - 1
        return max(
            [matching(mask ^ (1 << b))]
            + [
                int(direct[j]) + matching(mask ^ (1 << b) ^ (1 << c))
                for j, (a, c) in enumerate(pairs)
                if a == b and (1 << c) & mask
            ]
        )

    simple = base + matching((1 << k) - 1)
    g.check(
        scores["separate"] >= quad
        and scores["network"] >= max(scores["separate"], int(old["pair"]))
    )
    g.check(
        scores["hubs"] >= scores["network"]
        and scores["mixed"] >= max(scores["mixed_loose"], scores["network"], simple)
    )
    g.check(max(*scores.values(), five) <= meta["optimum"])
    fields = {s: meta[s] for s in ("case", "native", "g4", "optimum")}
    fields.update(
        n=len(names),
        blocks=k,
        pair=int(old["pair"]),
        five=five,
        integral=quad,
        matching=simple,
        **scores,
    )
    fields.update({tag + "_row": str(pairs[i]) for tag, i in proposals.items()})
    fields.update(
        reduced=round(float(reduced.max()), 8),
        raw_single=certs["network"]["raw"],
        raw_pressure=certs["pressure"]["raw"],
        raw_mixed=proposed["raw"],
        fractional=sum(0 < v < D for _, _, v in proposed["pay"]),
    )
    return fields, {"input": meta, "certs": certs}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    with (
        OLD.open() as f,
        (g.DATA / "synthetic.tsv").open() as t,
        (args.out / "results.tsv").open("w") as stream,
        (args.out / "proofs.jsonl").open("w") as proof,
    ):
        for i, (r, old) in enumerate(
            zip(
                csv.DictReader(t, delimiter="\t"),
                csv.DictReader(f, delimiter="\t"),
                strict=True,
            )
        ):
            g.check(i == int(r["case"]) == int(old["case"]))
            result, certificate = experiment(r, old)
            if not i:
                writer = csv.DictWriter(
                    stream, fieldnames=result, delimiter="\t", lineterminator="\n"
                )
                writer.writeheader()
            writer.writerow(result)
            proof.write(json.dumps(certificate, separators=(",", ":")) + "\n")
            if i % 10 == 0:
                print(i, flush=True)
                stream.flush()
                proof.flush()


if __name__ == "__main__":
    main()
