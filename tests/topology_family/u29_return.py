"""d10 physical residuals propose conditional quartet inequalities.

Search is heuristic. The independent recheck enumerates incoming states and
prices the four incident directions without using any physical tree.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path

from a15_founder import parse
from a19_repack_rows import terms
from a27_lift_follow import soft
from a27_modes_base import current
from a28_tight import install
from campaign import table
from independent import hierarchy
from optimal import check
from u29_exchange import points, rows


@lru_cache(maxsize=16384)
def palette(masks):
    """Minimum connected set at a soft node. Edge costs are unit Potts."""
    ans, best = 0, 5
    for z in range(1, 16):
        n = z.bit_count()
        if n <= best and all(z & a for a in masks):
            if n < best:
                ans, best = 0, n
            ans |= z
    return ans, best-1


def response(msgs):
    palette_set = frozenset(a for a, _ in msgs)
    m, cost = palette(palette_set)
    return m, sum(k for _, k in msgs)+cost


def forced(parts, col):
    """At each center root the whole undirected tree there. Group identical
    singleton branches only if the singleton colors hit every incident set.
    Skipping the incident branch to the reference would be unsound.
    """
    full = (1 << (len(col)-1))-1
    down = {1 << j: (v, 0) for j, v in enumerate(col[1:])}
    for v, kids in parts.items():
        down[v] = response([down[k] for k in kids])
    up = {full: (col[0], 0)}
    score = response([down[full], up[full]])[1]
    result = {}
    for v, kids in reversed(parts.items()):
        group = [up[v], *(down[k] for k in kids)]
        for j, k in enumerate(kids, 1):
            if k in parts:
                up[k] = response(group[:j]+group[j+1:])
        if len(kids) < 3:
            continue
        singles = defaultdict(int)
        for j, (m, _) in enumerate(group):
            if m.bit_count() == 1:
                singles[m] |= 1 << j
        if not singles or not all(sum(singles) & m for m, _ in group):
            continue
        check(score == len(singles)-1+sum(d for _, d in group), "bad exterior")
        pairs = [(a, b) for a, b in combinations(singles.values(), 2)
                 if min(a.bit_count(), b.bit_count()) >= 2]
        if pairs:
            result[v] = pairs
    return score, result


def conflict(a, b):
    for v in sorted(a.keys() & b.keys()):
        for x, y in a[v]:
            for p, q in b[v]:
                four = (x & p, x & q, y & p, y & q)
                if all(four):
                    return v, tuple((m & -m).bit_length()-1 for m in four)
    return None


def audit(parts, col, center, quartet, expected, axis):
    """Rebuild the claimed center by ordinary conditional cost tables.

    Enumerating the occupied state subsets includes placements across a
    charged stem. A singleton direction can deviate only at cost >= 1.
    """
    children = {}
    for v, kids in parts.items():
        for k in kids:
            children.setdefault(k, []).append(v)
            children.setdefault(v, []).append(k)
    full = (1 << (len(col)-1))-1
    children[full].append(0)
    children[0] = [full]
    bases = sorted(set(col))
    options = [z for r in range(1, len(bases)+1) for z in combinations(range(len(bases)), r)]

    def price(v, previous):
        if len(children[v]) == 1:
            return tuple(int(k != col[v.bit_length()]) for k in bases)
        tips = [price(u, v) for u in children[v] if u != previous]
        answer = [10**6]*len(bases)
        for z in options:
            bill = len(z)-1+sum(min(row[s] for s in z) for row in tips)
            for s in z:
                answer[s] = min(answer[s], bill)
        return tuple(answer)

    ext, = set(children[center])-set(parts[center])
    vals = [price(d, center) for d in [ext, *parts[center]]]
    mins = [min(d) for d in vals]
    opts = [tuple(j for j, k in enumerate(row) if k == m) for row, m in zip(vals, mins, strict=True)]
    pins = {k[0] for k in opts if len(k) == 1}
    check(all(set(k) & pins for k in opts), "uncovered palette")
    check(len(pins)-1+sum(mins) == expected == soft(parts, col), "conditional score disagreement")
    four = [opts[i] for i in quartet]
    check(all(len(x) == 1 for x in four) and len(set(four)) == 2, "unforced quartet")
    for a, b in combinations(range(4), 2):
        check((four[a] == four[b]) == ((a >> axis & 1) == (b >> axis & 1)), "wrong quartet")


def inspect(g, need):
    p = g.b.proof
    parts = hierarchy(p.n, sorted(need | {(1 << p.n)-1}))
    visits = {i: forced(parts, p.cols[i-1]) for i in g.sites}
    prices = {i: a-p.floor[i] for i, (a, _) in visits.items()}
    rights = {}
    for i, j in combinations(g.sites, 2):
        witness = conflict(visits[i][1], visits[j][1])
        if witness:
            rights[i, j] = witness
    return prices, rights, parts


def signed(row):
    return {} if not row else {int(k): int(v) for k, v in (s.split("=") for s in row.split(","))}


def run(w, data, source):
    w.mkdir()
    s = current(w, data)
    install(s.b)
    trees = {(int(r["rank"]), r["bank"], r["arm"]): r for r in rows(source/"witnesses.tsv")}
    log, cuts, trials = [], [], []
    for n, label, old, target, g, ids in points(data, s):
        force = g.closure(ids)
        need = g.fixed | frozenset(x for x in g.a.decode(force) if x.bit_count() > 1)
        check(need == parse(trees[n, label, "common"]["need"]), "changed signed support")
        prices, rights, parts = inspect(g, need)
        check(g.floors(force) == tuple(max(prices[i], g.c.paid.get(i, 0)) for i in g.sites),
              "wrong propagated unary")
        chosen = set()
        unary = sum(prices[i] > target[i] for i in g.sites)
        eligible = {i for i in g.sites if prices[i] == target[i]}
        hits = {(i, j) for i, j in rights if i in eligible and j in eligible}
        for arm in ("order", "signed", "common", "choice"):
            d = {} if arm == "order" else signed(trees[n, label, arm]["residual"])
            order = sorted(eligible, key=lambda i: (-d.get(i, 0)*g.b.copies[i], i))
            rank = {i: j for j, i in enumerate(order)}
            ranked = sorted(combinations(sorted(eligible), 2),
                            key=lambda p: (min(rank[i] for i in p), max(rank[i] for i in p)))
            found = [k+1 for k, q in enumerate(ranked) if q in hits]
            chosen.update(q for q in ranked[:64] if q in hits)
            trials.append((n, label, old, arm, len(ranked), len(found), min(found, default=0),
                           sum(i <= 16 for i in found), sum(i <= 64 for i in found)))
        # Every retained separation is valid on the signed parent. If any
        # premise fails, its integer slack pays the full missing amount.
        for i, j in sorted(hits):
            v, four = rights[i, j]
            rhs = prices[i]+prices[j]+1
            base = sum(g.base[g.index[z]] for z in (i, j))
            if base >= rhs:
                continue
            for site, axis in ((i, 1), (j, 0)):
                audit(parts, g.b.proof.cols[site-1], v, four, prices[site]+g.b.proof.floor[site], axis)
            body = Counter((i, j))
            fee = rhs-base
            for ident in ids:
                a, b = g.a.event(ident)
                rhs += b*fee
                for site, weight in a:
                    body[site] += weight*fee
            check(sum(target[k]*w for k, w in body.items()) == rhs-1, "nonseparating cut")
            cuts.append((n, label, i, j, f"{v:x}", ",".join(map(str, four)), fee, ",".join(map(str, ids)),
                         terms(body), rhs))
        log.append((n, label, old, unary, len(eligible), len(rights), len(hits), len(chosen)))
        print(*log[-1], flush=True)
    table(w/"u29-returns.tsv", "rank bank old_violations unary exact quartets violated found64", log)
    table(w/"u29-predictions.tsv", "rank bank old_violations arm pairs hits first top16 top64", trials)
    table(w/"cuts.tsv", "rank bank i j center quartet fee tight body rhs", cuts)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("source", type=Path)
    a = p.parse_args()
    run(a.out, a.data, a.source)
