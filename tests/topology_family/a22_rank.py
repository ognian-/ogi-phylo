"""Historical violation templates steer alternative disjunctions. No template is a proof."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from math import log10, sqrt
from pathlib import Path
from random import Random

import numpy as np

from a19_repack import ARCHIVES, check, count, crosses, parse, pin, records, table
from a19_repack_rows import Bank, Conditions, parse_terms
from a20_allpairs import key
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_inputs import parents
from a22_inputs import A21, predecessor
from a22_wave import INPUTS

RANK = 8
ORDERS = ("marginal", "direct", "modes", "shuffle")
HEADER = "box piece path rank " + " ".join(ORDERS)


def archive(data):
    old = data/A21
    for name, digest in (
        ("proof/d10-paid", "367b3111d90dd0877d9a8c4fc41c6da76e6ed941ae617eade40ac8f6048f9781"),
        ("forecast/paid", "7e3975018c5e72969d9af68de3eda9a7fea437f00da473c01ea87a1a46412643"),
        ("proof/parents", "9f97de8a6ee4e76bbcea2d107a276d9f754c2145c9a994d94c4ca3a91444ac4a"),
        ("forecast/control", "6b559d8213ab132baaaa2cffab596105f35d11eae4ab489ab72a6428a42813d7")):
        pin(old/(name+".tsv"), digest)
    templates = set()
    for r in records(old/"proof/d10-paid.tsv"):
        d = int(r["debit"])
        ids = [int(r["hub"])]*d+list(map(int, r["neighbors"].split(",")))
        templates.add((d, tuple(sorted(ids))))
    for r in records(old/"forecast/paid.tsv"):
        for t in r["support"].split(";"):
            if t != "-":
                templates.add((1, tuple(sorted(map(int, t.split(","))))))
    oldpoints = [parse_terms(r["witness"]) for name in ("proof/parents", "forecast/control")
                 for r in records(old/(name+".tsv")) if r["witness"] != "-"]
    check(len(oldpoints) == 176, "wrong historical points")
    return sorted(templates), oldpoints


def pressure(atlas, templates, ids, point):
    slack = {}
    for j in ids:
        body, rhs = atlas.event(j)
        slack[j] = sum(point.get(i, 0)*c for i, c in body)-UNIT*rhs
        check(slack[j] >= 0, "negative base slack")
    return [max(0, d*UNIT-sum(slack[j] for j in row)) for d, row in templates]


def embedding(V):
    u, s, _ = np.linalg.svd(V, full_matrices=False)
    check(s[RANK-1] > s[RANK]+1e-8, "tied singular space")
    return u[:, :RANK], s


def weights(g, v, chosen):
    """Reward high deficit with little exposure to the first disjunction."""
    overlap = np.zeros(len(g))
    if chosen:
        seen = g[chosen].sum(axis=0)
        denom = np.maximum(1e-14, np.linalg.norm(g, axis=1)*np.linalg.norm(seen))
        overlap = np.clip(g@seen/denom, 0, 1)
    raw = np.maximum(0, g@v)*(1-overlap)
    return raw/max(1e-12, max(raw, default=0))


def main(root, data):
    pin(root/"parents.tsv", INPUTS)
    pin(root/"trials-12.tsv", "318f85be0e80cd59869099edbcd2c70c374c32231cc653bb1bdcb14c9c2262a8")
    positions = defaultdict(set)
    for r in records(root/"trials-12.tsv"):
        if r["question"] == "first":
            positions[key(r)].update(parse(r["present"]))
    p = predecessor(data)
    b = Bank(data)
    a = Atlas(b)
    rows, old = archive(data)
    ids = sorted({j for _, terms in rows for j in terms})
    M = np.array([pressure(a, rows, ids, x) for x in old], dtype=float).T/UNIT
    U, spectrum = embedding(M)
    perm = list(range(len(rows)))
    Random(22801).shuffle(perm)
    null = U[perm]
    table(root/"d10-spectrum.tsv", "rank singular cumulative_energy",
          ((i+1, f"{x:.12g}", f"{e:.12g}") for i, (x, e) in
           enumerate(zip(spectrum, np.cumsum(spectrum**2)/(spectrum@spectrum)))))
    table(root/"d10-templates.tsv", "index debit events nonzero",
          ((i, d, ",".join(map(str, js)), np.count_nonzero(M[i])) for i, (d, js) in enumerate(rows)))
    targets = sorted({x for s in b.copies for g in b.proof.single[s] for x in g})
    points = {key(r): parse_terms(r["witness"]) for r in records(root/"parents.tsv")}
    result, report = [], []
    for k in parents(p):
        need, ban, mass, _ = p[k]
        pool = {}
        for x in targets:
            if x in ban or x in need or any(crosses(x, t) for t in need):
                continue
            marginal = count(b.proof.n, need | {x}, ban)
            if 0 < marginal < mass:
                pool[x] = marginal
        masks = list(pool)
        index = {x: i for i, x in enumerate(masks)}
        chosen = [index[x] for x in sorted(positions[k])]
        cond = Conditions(b, need, ban)
        impact = {}
        for j in ids:
            live = [o for o in a.groups[j] if not o & cond.drop]
            hits = Counter(index[x] for o in live for x in a.decode(o) if x in index)
            impact[j] = [(i, n/len(live)) for i, n in hits.items()]
        g = np.zeros((len(pool), len(rows)))
        for r, (_, js) in enumerate(rows):
            for j in js:
                for i, val in impact[j]:
                    g[i, r] += val
        v = np.array(pressure(a, rows, ids, points[k]), dtype=float)/UNIT
        candidates = [i for i in range(len(masks)) if i not in chosen]
        orders = []
        for basis in (None, None, U, null):
            if not orders:
                order = sorted(candidates, key=lambda i: (pool[masks[i]], masks[i]))
            else:
                w = weights(g, v, chosen) if basis is None else weights(g@basis, basis.T@v, chosen)
                order = sorted(candidates, key=lambda i: (
                    round(log10(pool[masks[i]]/mass)-3*sqrt(w[i]), 10), pool[masks[i]], masks[i]))
            orders.append([masks[i] for i in order])
        for pos, items in enumerate(zip(*orders)):
            result.append((*k, pos, *(format(x, "x") for x in items)))
        report.append((*k, len(masks), len(chosen), np.count_nonzero(v), np.count_nonzero(g),
                       *(len(set(z[:8])-set(orders[0][:8])) for z in orders[1:])))
    table(root/"orders.tsv", HEADER, result)
    table(root/"d10-order-work.tsv", "box piece path targets held_out violations incidences "
          "direct_changed8 modes_changed8 shuffle_changed8", report)
    print(M.shape, np.count_nonzero(M), len(result), flush=True)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    args = p.parse_args()
    main(args.work, args.data)
