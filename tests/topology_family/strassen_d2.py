"""Finite continuation experiment on the A13 d2 candidate family.

python3 -B tests/topology_family/strassen_d2.py R21_ARCHIVE A13_RUN OUTPUT_DIR
Uses the pinned candidate ledger and its previous proof audit as premises.
"""
import argparse
from collections import Counter, defaultdict
from functools import reduce
from itertools import product
from math import prod
from operator import or_
from pathlib import Path

from a13_cross import resolve
from campaign import table
from grammar import PUBLICATION
from implications import family
from independent import dataset, hierarchy
from optimal import check, clades
from pair_residual import count
from profiles import classify
from projections import Panel, records
from resumed import checked_digest, terminals
from signals import measurements


def inside(mask, keys):
    return frozenset(x for x in keys if x & mask == x)


def join(left, right):
    a, x = left
    b, y = right
    return (a + b + sum(not p & q for p, q in zip(x, y, strict=True)),
            tuple((p & q) or (p | q) for p, q in zip(x, y, strict=True)))


def chart(n, cols, cut, need, ban):
    """Count all named shapes by inside score and joint response.

    Save one representative and the intersection of mandatory clades over
    every shape in the class. The larger child bit mask orients each split.
    """
    full = (1 << n) - 1
    cells = {1 << i: {(0, tuple(c[i + 1] for c in cols)): (1, i, frozenset())}
             for i in range(n) if cut >> i & 1}
    for node, children in hierarchy(n, sorted(need | {full})).items():
        if node & cut != node:
            continue
        masks = {0: 0}
        for i, child in enumerate(children):
            masks.update({s | 1 << i: x | child for s, x in masks.items()})
        for s, x in masks.items():
            if not s or x in cells:
                continue
            rows = cells[x] = {}
            if x in ban:
                continue
            t = (s - 1) & s
            while t > (s ^ t):
                for a, (na, ta, ca) in cells[masks[t]].items():
                    for b, (nb, tb, cb) in cells[masks[s ^ t]].items():
                        key = join(a, b)
                        common = ca | cb | {x}
                        ways, tree, old = rows.get(key, (0, (ta, tb), common))
                        rows[key] = ways + na * nb, tree, old & common
                t = (t - 1) & s
    return cells[cut]


def possible(children):
    """Exact unordered binary-character root masks. Relax wider alphabets."""
    both = reduce(or_, (x for row in children for x in row))
    if both.bit_count() != 2:
        return tuple(x for x in range(1, 16) if x & both == x)
    left = both & -both
    right = both ^ left
    counts = {(0, 0)}
    for dom in children:
        counts = {(min(a + (x == left), 2), min(b + (x == right), 2))
                  for a, b in counts for x in dom}
    result = set()
    for a, b in counts:
        # Mixed singleton letters can always give a tie. A sole copy
        # cannot beat an opposing singleton. Two copies can flank it.
        if bool(a) == bool(b):
            result.add(both)
        if a == 2 or (a and not b):
            result.add(left)
        if b == 2 or (b and not a):
            result.add(right)
    return tuple(sorted(result))


def exterior(cut, parts, col):
    """Reroot on the stem of cut, retaining the reference as an exterior tip."""
    seen = {1 << i: (c,) for i, c in enumerate(col[1:]) if not (cut >> i & 1)}
    for parent, children in parts.items():
        if not parent & cut:
            seen[parent] = possible([seen[x] for x in children])
    node, incoming = max(parts), (col[0],)
    while node != cut:
        child, = [x for x in parts[node] if x & cut]
        incoming = possible([incoming] + [seen[x] for x in parts[node] if x != child])
        node = child
    return incoming


def classes(rows, domains):
    """Canonical response functions on a product of permitted stem masks."""
    groups = defaultdict(list)
    for cost, masks in rows:
        base, effects = cost, []
        for x, allowed in zip(masks, domains, strict=True):
            penalty = tuple(int(not x & y) for y in allowed)
            base += min(penalty)
            effects.append(tuple(v - min(penalty) for v in penalty))
        groups[tuple(effects)].append((base, (cost, masks)))
    best = {k: min(p for p, _ in v) for k, v in groups.items()}
    minima = {r for k, v in groups.items() for p, r in v if p == best[k]}
    winners, retained = set(), 0
    for target, ties in groups.items():
        # A nonminimal target penalty can be improved by one while
        # improving any rival by at most one. Equal vectors share a trial.
        choices = [{tuple(k[j][i] for k in groups) for i, d in enumerate(target[j]) if d == 0}
                   for j in range(len(domains)) if len({k[j] for k in groups}) > 1]
        for ctx in product(*choices):
            values = {k: p + sum(t[i] for t in ctx) for i, (k, p) in enumerate(best.items())}
            if values[target] == min(values.values()):
                winners.update(r for p, r in ties if p == best[target])
                retained += 1
                break
    return len(groups), retained, minima, winners


def dominates(rival, target, domains):
    """One cheaper substitution works for every exterior, retaining equality."""
    a, x = rival
    b, y = target
    return a + sum(max(int(not u & z) - int(not v & z) for z in allowed)
                   for u, v, allowed in zip(x, y, domains, strict=True)) < b


def quantity(rows, keys):
    return sum(rows[k][0] for k in keys)


def distinguish(panel, row, names, cut, cols, rows, out):
    """Demonstrate two failed quotients on full 195-tip trees in box 107."""
    a, b, _ = family(panel.n, row)
    profile = panel.profile(a, b)
    parts = profile.parts
    tips = [t for t in panel.tips if t & cut]
    check(len(parts[cut]) == 10 and contract(tips, inside(cut, a), inside(cut, b)) == quantity(rows, rows),
          "some common local alternatives are illegal in box 107")
    wide = max(parts, key=lambda x: len(parts[x]))
    units = parts[wide]
    _, _, _, local, variable, sig = classify(parts, panel.columns)
    raw = Counter(tuple(sig[x]) for x in units)
    check((wide.bit_count(), len(units), local[wide], len(variable[wide]),
           len(profile.excluded[wide]), profile.types) == (169, 88, 78, 11, 23, 76), "different junction")
    check(int(row["max_cells"]) == profile.max_cells and sig[units[40]] == sig[units[43]], "wrong profile")
    print("cells", profile.max_cells, "no bans", panel.profile(a, set()).max_cells,
          "lower masks only", prod(v + 1 for v in raw.values()))
    print("separating ban", names[units[40].bit_length()-1], names[units[43].bit_length()-1],
          hex(units[42] | units[43]))

    def assemble(prefix, subtree):
        order = [units[i] for i in prefix] + [x for i, x in enumerate(units) if i not in prefix]

        def expand(x):
            if x == cut:
                return subtree
            if x.bit_count() == 1:
                return x.bit_length() - 1
            return reduce(lambda l, r: (l, r), map(expand, order if x == wide else parts[x]))

        tree = expand(panel.full)
        root, keys = clades(tree)
        check(root == panel.full and a <= set(keys) and len(keys) == panel.n - 1, "wrong named tree")
        return tree, b.intersection(keys)

    sample = next(iter(rows.values()))[1]
    check(not assemble((40, 42), sample)[1] and
          assemble((43, 42), sample)[1] == {units[43] | units[42]}, "missing constraint witness")

    def score(tree):
        if isinstance(tree, int):
            return 0, tuple(col[tree + 1] for col in panel.columns)
        return join(*map(score, tree))

    def show(tree, pair):
        whole, bad = assemble((units.index(cut), *pair), tree)
        check(not bad, "invalid placement")
        return join(score(whole), (0, tuple(col[0] for col in panel.columns)))[0]

    records = []
    observed = [tuple(sorted({col[0]} | {x for i, x in enumerate(col[1:]) if not cut >> i & 1}))
                for col in cols]
    for label, domain in (("parent", [(1, 2, 4, 8)] * len(cols)), ("observed", observed),
                          ("box107", [exterior(cut, parts, c) for c in cols])):
        groups, retained, low, winners = classes(rows, domain)
        records.append([label, groups, quantity(rows, low), retained, len(winners), quantity(rows, winners)])
    table(out / "d2-responses.tsv",
          "scope functions cheapest_shapes winning_functions winning_vectors winning_shapes", records)
    placements = {(r[0], r[0] + sum(not c[0] & x for c, x in zip(cols, r[1], strict=True)),
                   *(show(rows[r][1], p) for p in ((0, 1), (26, 64), (33, 39)))) for r in winners}
    check(placements == {(17, 19, 791, 791, 804), (17, 19, 791, 792, 803),
                         (17, 19, 791, 792, 804)}, "missing placement reversal")
    print("three full-tree score patterns", sorted(placements))


def contract(units, need, ban):
    """Recount after shrinking each disjoint cut to a single tip."""
    def masks(keys):
        for x in keys:
            k = sum(1 << i for i, u in enumerate(units) if u & x == u)
            if k.bit_count() > 1 and all(u & x in (0, u) for u in units):
                yield k
    return count(len(units), set(masks(need)), set(masks(ban)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "run", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    plan = args.run / "plan-d2"
    files = ("RESULT.json", "hierarchy.tsv", "disjoint.json", "boxes.tsv", "trials.tsv", "visits.tsv",
             "common.tsv")
    checked_digest(plan, files, PUBLICATION / "benchmark-a13-b13.sha256", Path(plan.name))
    witness = args.archive / "candidate/panels/validation/cold/d2/solution/witness.pb"
    names, columns, _, ceiling, identity = dataset(witness, plan)
    panel = Panel(columns)
    roots = terminals(plan)
    check(len(roots) == 101 and ceiling == 493, "unexpected d2 input")
    boxes = {i: family(panel.n, r) for i, r in roots.items()}
    common = set.intersection(*(a for a, _, _ in boxes.values()))
    parts = hierarchy(panel.n, sorted(common))
    cuts = [k for k in parts[panel.full] if k.bit_count() >= 4]
    check(len(cuts) == 10 and sum(cuts) == reduce(or_, cuts), "unexpected local decomposition")
    tags = {int(r["mask"], 16): r["site"] + "/" + r["states"] for r in records(plan / "common.tsv")}
    score, _, shown, _ = measurements(witness, {s.encode(): i for i, s in enumerate(names)}, identity, columns)
    check(score == ceiling, "different witness score")
    domains = [(1,), (2,), (3,), (1, 2), (1, 3), (2, 3), (1, 2, 3)]
    for children in product(domains, repeat=4):
        check(possible(children) == resolve(tuple(sorted(children))), "binary mask rule")

    state, required = {}, set()
    blocks = []
    for k in cuts:
        cols = [c for c in columns if len({x for i, x in enumerate(c[1:]) if k >> i & 1}) > 1]
        need = inside(k, common)
        rows = chart(panel.n, cols, k, need, set())
        ext = [exterior(k, parts, col) for col in cols]
        groups, retained, _, winners = classes(rows, ext)
        check({r for r in rows if not any(dominates(t, r, ext) for t in rows)} == winners,
              "an exploratory exclusion lacks a single strict rival")
        forced = set.intersection(*(set(rows[r][2]) for r in winners)) - need
        check(forced <= set(shown), "new requirement conflicts with optimal witness")
        required.update(forced)
        labels = ",".join(tags.get(x, hex(x)) for x in sorted(forced)) or "-"
        blocks.append([f"{k:x}", k.bit_count(), len(cols), len(rows), quantity(rows, rows),
                       groups, retained, len(winners), quantity(rows, winners), labels])
        if k.bit_count() == 12:
            distinguish(panel, roots[107], names, k, cols, rows, args.out)
        state[k] = (cols, winners, {(need, frozenset()): rows})
    table(args.out / "d2-blocks.tsv",
          "cut tips varying profiles shapes functions winning_functions winning_vectors winning_shapes "
          "extra_requirements", blocks)

    decisions = []
    for x in sorted(required):
        against = [i for i, (a, b, m) in boxes.items() if x not in a and count(panel.n, a | {x}, b) < m]
        check(against, "requirement already holds implicitly")
        decisions.append([f"{x:x}", tags.get(x, "-"), len(against), ",".join(map(str, against))])
    table(args.out / "d2-required.tsv", "mask question opposing_boxes ids", decisions)

    units = cuts + [t for t in panel.tips if not t & sum(cuts)]
    ledger = []
    for i, (a, b, mass) in boxes.items():
        outside = contract(units, a, b)
        before = after = outside
        for k, (cols, winners, cache) in state.items():
            need = inside(k, a)
            ban = frozenset(y for y in inside(k, b) if all(x & y in (0, x, y) for x in need))
            if (need, ban) not in cache:
                cache[need, ban] = chart(panel.n, cols, k, need, ban)
            rows = cache[need, ban]
            before *= quantity(rows, rows)
            after *= quantity(rows, rows.keys() & winners)
        check(before == mass and 0 <= after <= mass, "wrong independent contraction")
        cells = panel.profile(a | required, b).max_cells if after else 0
        ledger.append([i, before, after, cells])
    for k, (_, _, cache) in state.items():
        tips = [t for t in panel.tips if t & k]
        for (need, ban), rows in cache.items():
            check(quantity(rows, rows) == contract(tips, need, ban), "wrong local cardinality")
    ledger.append(["total", sum(r[1] for r in ledger), sum(r[2] for r in ledger), max(r[3] for r in ledger)])
    table(args.out / "d2-boxes.tsv", "box candidates upper cells_after_requirements", ledger)
    print("retained fraction", ledger[-1][2] / ledger[-1][1])


if __name__ == "__main__":
    main()
