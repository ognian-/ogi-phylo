"""Generate and independently price d1, d3, d4 mixed-bank proposals."""

import argparse
import json
from collections import Counter
from itertools import combinations
from math import ceil
from pathlib import Path
from random import Random

import geo_residue_archive as ar
import geo_residue_witness as witness
import hybrid
import hybrid_refine as hr
import hybrid_search as hs

HERE = hybrid.HERE
ROOT = hybrid.ARCHIVE


def load(name, out, pool=None):
    if name == "d4":
        x = ar.alternate(ROOT, ar.WIDTH, out)
        path = HERE / "d4-width.json"
        inputs = sorted((ROOT / ar.WIDTH).parent.glob("passes/*.json"))
        rows = x.rows.copy()
    else:
        x = hybrid.Ledger(name)
        path = HERE / "hybrid.json"
        inputs = [HERE / "hybrid-control.json"] if name == "d3" else []
        rows = hs.seed(x)
    prior = json.loads(path.read_text())[name]
    chosen = x.decode(prior["terms"])
    z, prices, slacks, cols, b = hybrid.exact(x.base, chosen)
    assert str(z) == prior["total"]
    tag = "width" if name == "d4" else "mixed"
    file = ROOT / "atg-geometry.ymScrxGV/residue/witness" / f"{name}-{tag}.json"
    record = json.loads(file.read_text())
    witness.verify(slacks + [(v, prices[k]) for k, v in cols.items()], b, record)
    keys = list(cols)
    owner = {s: i for i, sites in x.owners.items() for s in sites}
    exposed = Counter()
    for j, v in record["solution"]:
        if v < 0 and j >= len(slacks):
            t = keys[j - len(slacks)]
            exposed[owner[t] if type(t) is int else t[0]] += 1

    def merge(term):
        for k, (r, h, _) in x.decode([term]).items():
            if k[0] == "m" and (k not in rows or rows[k][1] < h):
                rows[k] = r, h
            if k[0] == "g":
                p, ingredients = term[1]
                terms = tuple(
                    (merge([kind, key, 1, 1]), m) for kind, key, m in ingredients
                )
                k = "g", (p, terms)
                rows[k] = hr.cg(rows, p, terms)
            return k

    if pool:
        for p in pool if isinstance(pool, list) else [pool]:
            inputs += sorted(p.glob(f"{name}.*.json"))
    for extra in inputs:
        saved = json.loads(extra.read_text())[name]
        for term in saved["terms"] + [
            ["m", idx, 1, 1] for idx in saved.get("unused", [])
        ]:
            merge(term)
    for term in prior["terms"]:
        merge(term)
    return x, rows, exposed


def cuts(rows, prices, seed):
    active = sorted((v for v in prices if prices[v] > 1e-8), key=lambda v: -prices[v])
    ix = {v: i for i, v in enumerate(active)}
    cost = [prices[v] for v in active]
    items = []
    costs = {}
    rng = Random(seed)
    for k, (r, h) in rows.items():
        if k[0] == "g":
            continue
        d = hr.scaled(r, h)
        a = {ix[v]: int(c * d) for v, c in r.items() if v in ix}
        slack = sum(cost[i] * c for i, c in a.items()) - int(h * d)
        if slack > 0.999999:
            continue
        costs[k] = slack
        items.append((round(slack, 6), len(a), len(r), k, a, int(h * d)))
    n = 0
    for p in (2, 3, 5, 7):
        piv = {}
        candidates = {}
        for slack, _, _, k, a, z in sorted(
            items, key=lambda t: (t[0], t[1], t[2], rng.random())
        ):
            v = {i: x % p for i, x in a.items() if x % p}
            group = {k: 1}
            while len(group) <= 48:
                if z % p:
                    inv = pow(z, -1, p)
                    loss = sum(cost[i] * ((-inv * x) % p) for i, x in v.items())
                    if loss < p - 1 - 1e-5:
                        terms = tuple((key, (m * inv) % p) for key, m in group.items())
                        loss += sum(costs[k] * m for k, m in terms)
                        if loss < p - 1 - 1e-5 and terms not in candidates:
                            r, h = hr.cg(rows, p, terms)
                            gap = h - sum(c * prices[v] for v, c in r.items())
                            if gap > 1e-5:
                                candidates[terms] = (gap, r, h)
                if not v:
                    break
                j = min(v)
                if j not in piv:
                    piv[j] = v, z, group
                    break
                b, t, w = piv[j]
                coef = -(v[j] * pow(b[j], -1, p)) % p
                hr.axpy(v, b, coef, p)
                z = (z + coef * t) % p
                hr.axpy(group, w, coef, p)
        for terms, (gap, r, h) in sorted(candidates.items(), key=lambda t: -t[1][0])[
            :50
        ]:
            rows["g", (p, terms)] = r, h
            n += 1
    return n


def solve(name, out, rounds, helper, beam=None, width=6, all_blocks=False):
    out.mkdir(exist_ok=True, parents=True)
    x, rows, exposed = load(name, out, beam)
    degree = Counter()
    for (i, j), v in x.pairs.items():
        degree[i] += v
        degree[j] += v
    pool = sorted(range(len(x.cols)), key=lambda i: (-degree[i], -len(x.cols[i][1]), i))
    print(name, len(exposed), "exposed", exposed.most_common(10), flush=True)
    seen = set()
    for it in range(rounds + 1):
        z, masses, prices = hs.propose(x, rows)
        record = hs.encode(x, rows, masses, z)
        print(
            name,
            it,
            len(rows),
            len(masses),
            sum(k[0] == "g" for k in masses),
            z,
            float(z),
            ceil(z),
            round(hs.cpu(), 2),
            flush=True,
        )
        (out / f"{name}.{it}.json").write_text(
            json.dumps({name: record}, separators=(",", ":")) + "\n"
        )
        if it == rounds:
            break
        old = len(rows)
        if width <= 6 or it == rounds - 1:
            print("cuts", cuts(rows, prices, it), round(hs.cpu(), 2), flush=True)
        if helper and (beam or it % 2 == 0):
            exposed_pool = sorted(exposed, key=lambda i: (-exposed[i], -degree[i], i))
            f = list(dict.fromkeys(pool[:40] + exposed_pool[:15] + pool))
            groups = list(x.pairs)
            groups += list(combinations(sorted(f[: 55 + min(it * 4, 25)]), 3))
            groups += list(combinations(sorted(f[: 24 + min(it, 10)]), 4))
            if beam:
                # Extend paid circuits and their rounded ingredients, or glue two
                # projections sharing a block. All resulting row prices are new.
                supports = set()

                def active(k, supports=supports):
                    if k[0] == "m":
                        supports.add(tuple(sorted({s for s, g in k[1]})))
                    elif k[0] == "g":
                        for child, _ in k[1][1]:
                            active(child)

                for key in masses:
                    active(key)
                chosen = set()
                for s in supports:
                    if len(s) < width:
                        for i in f[
                            : len(f) if all_blocks else 190 if width <= 6 else 240
                        ]:
                            if i not in s:
                                chosen.add(tuple(sorted((*s, i))))
                    for t in supports:
                        if all_blocks or not set(s).isdisjoint(t):
                            u = tuple(sorted(set(s) | set(t)))
                            if 3 <= len(u) <= width:
                                chosen.add(u)
                # Search one more combination of two cheap partners on kernels already used.
                for s in supports:
                    if 3 <= len(s) <= width - 2:
                        for i, j in combinations(f[: 50 if all_blocks else 25], 2):
                            if i not in s and j not in s:
                                chosen.add(tuple(sorted((*s, i, j))))
                groups = list(x.pairs) + sorted(chosen - seen)
                seen.update(chosen)
            for support, n in hs.fast(x, groups, prices, helper):
                k = "m", support
                if k not in rows or rows[k][1] < n:
                    rows[k] = dict.fromkeys(support, 1), n
            print(
                "groups", len(groups), len(rows) - old, round(hs.cpu(), 2), flush=True
            )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("name")
    parser.add_argument("--helper", type=Path)
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--beam", type=Path)
    parser.add_argument("--width", type=int, default=6)
    parser.add_argument("--all-blocks", action="store_true")
    args = parser.parse_args()
    solve(
        args.name,
        args.out,
        args.rounds,
        args.helper,
        args.beam,
        args.width,
        args.all_blocks,
    )
