#!/usr/bin/env python3
"""Explore cross-box substitution on A13 d6, after the independent response audit.

Run python3 -B tests/topology_family/a13_cross.py R21_ARCHIVE A12_RUN A13_RUN/all OUT_DIR.
The native verifier remains authoritative. See publication/A13-cross.md for assumptions.
"""

import argparse
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product
from pathlib import Path

from a6_report import ratio
from a13_response import bound_proofs, grammar_proofs
from a13_response_junction import Fitch, nondominated
from boxes import constraints
from campaign import table
from conditional_local import audit
from independent import dataset, hierarchy
from optimal import check, trees
from resumed import terminals


def inputs(archive, prior, current):
    """Use only the complete, optimum-certified all-box run for the same observations."""
    witness = archive / "candidate/panels/validation/cold/d6/solution/witness.pb"
    names, columns, *_ = dataset(witness, prior)
    check(dataset(witness, current)[:2] == (names, columns), "different ranks or observations")
    fitch = Fitch(columns)
    roots = terminals(prior)
    check(len(roots) == 216 and len(names) == 135, "expected the d6 A12 residual")
    check(len(list(audit(archive, prior, current, "d6", a13=True))) == len(roots), "missing charts")
    entries, charts, _ = grammar_proofs(current, columns, roots, fitch, False)
    mass = {}
    totals, diagnostics = bound_proofs(current, roots, fitch, columns, entries, charts, False,
                                       weighted_by_box=mass)
    check(mass.keys() == roots.keys() and len(diagnostics) == len(roots), "partial input")
    cuts = {int(row[2], 16) for row in diagnostics}
    check(len(cuts) == 1, "foreign boundary")
    cut = cuts.pop()
    projections, ways = {}, {}
    for box, _, _, native, _ in totals[:-2]:
        need, ban = constraints(roots[box], len(names))
        check(cut in need and cut.bit_count() == 95, "missing common cut")
        # A ban crossing any required clade cannot affect the set of possible cut trees.
        inside = frozenset(m for m in need if m & cut == m)
        bans = frozenset(m for m in ban if m & cut == m and all(m & r in (0, m, r) for r in inside))
        projections[box] = inside, bans
        ways[box], extra = divmod(native, sum(mass[box].values()))
        check(not extra and ways[box] > 0, "inconsistent cut multiplicity")
    return columns, cut, mass, ways, projections, totals[-1][1], totals[-1][3]


@cache
def resolve(children):
    """Reachable Fitch masks over all binary refinements of child mask domains.

    Equal child domains are interchangeable for existence. Try one instance of
    each multiset split with a designated child in the first half. Bans inside
    the large cut are relaxed here and retained in the original cardinalities.
    """
    if len(children) == 1:
        return children[0]
    counts = Counter(children)
    if len(counts) == 1 and len(children[0]) == 1:
        return children[0]
    options = set()
    for take in product(*(range(1 if i == 0 else 0, n + 1) for i, n in enumerate(counts.values()))):
        if sum(take) == len(children):
            continue
        left = tuple(k for k, n in zip(counts, take) for _ in range(n))
        right = tuple(k for k, n in zip(counts, take) for _ in range(counts[k] - n))
        for a in resolve(left):
            for b in resolve(right):
                options.add((a & b) or (a | b))
    return tuple(sorted(options))


def literal_checks():
    """Compare multiset splitting with every insertion tree on small named children."""
    def value(tree, leaves):
        if isinstance(tree, int):
            return leaves[tree]
        a, b = (value(child, leaves) for child in tree)
        return (a & b) or (a | b)

    for children in (((1,), (1,), (2,)), ((1, 3), (2, 4), (2, 4), (3,)),
                     ((1,), (1,), (1,), (2,), (4,), (1, 6))):
        reachable = {value(t, assignment) for assignment in product(*children) for t in trees(len(children))}
        check(reachable == set(resolve(tuple(sorted(children)))), "incomplete root domain")
    # Every missing allele pair must also constrain the two root masks,
    # including the ambiguous value. Test all four orientations.
    for left, right in product((1, 2), repeat=2):
        a = (left, 3 - left, 3 - left, 3 - left)
        b = (3 - right, right, 3 - right, 3 - right)
        accepted = relations((a, b))[0, 1]
        roots = {(value(t, a), value(t, b)) for t in trees(len(a))}
        check(roots <= set(accepted) and (left, right) not in accepted, "invalid signed relation")
    check(matching(((0, 1, 3), (0, 2, 2), (1, 3, 2))) == 4, "overlapping or incomplete pair losses")


def patterns(columns, tips, keys):
    """A pattern on the cut has one root mask, even across relabelled copies."""
    groups = defaultdict(list)
    for site, column in enumerate(columns):
        shift = 4 * (len(columns) - 1 - site)
        masks = [(x >> shift) & 15 for _, x in keys]
        if len(set(masks)) == 1:
            continue
        labels = {}
        signature = []
        for tip in tips:
            base = column[tip.bit_length()]
            check(base in (1, 2, 4, 8), "requires concrete observations")
            signature.append(labels.setdefault(base, 1 << len(labels)))
        check(all(m and (m & sum(labels)) == m for m in masks), "response outside normalized palette")
        translated = tuple(sum(v for b, v in labels.items() if b & m) for m in masks)
        groups[tuple(signature)].append(translated)
    charges = []
    for signature, rows in groups.items():
        charges.append({mask: tuple(sum(not (row[i] & mask) for row in rows) for i in range(len(keys)))
                        for mask in range(1, 2 * max(signature))})
    return tuple(groups), charges, sum(map(len, groups.values()))


def feasible(n, cut, tips, need, signatures):
    """Independent root domains on the required hierarchy, one per pattern."""
    parts = hierarchy(n, sorted(need | {(1 << n) - 1}))
    answer = []
    for sig in signatures:
        domains = {tip: (x,) for tip, x in zip(tips, sig, strict=True)}
        for mask, children in parts.items():
            if mask & cut == mask:
                domains[mask] = resolve(tuple(sorted(domains[m] for m in children)))
        answer.append(domains[cut])
    return tuple(answer)


def survives(keys, charges, domains, i):
    """The cut cost cancels. Signed differences matter even for equal base costs."""
    for j in range(len(keys)):
        advantage = sum(max(p[m][j] - p[m][i] for m in states)
                        for states, p in zip(domains, charges, strict=True))
        if keys[i][0] - keys[j][0] > advantage:
            return False
    return True


def relations(signatures):
    """Necessary root-mask relations on two biallelic patterns.

    Orient each allele as a positive state in turn. A missing pair at every
    tip implies x <= -y there. The three-valued Fitch operation clamps x+y
    to [-1, 1], so this inequality persists on the whole shared topology.
    """
    sign = {1: -1, 3: 0, 2: 1}
    answers = {}
    for u, v in combinations(range(len(signatures)), 2):
        a, b = signatures[u], signatures[v]
        if max(a) > 2 or max(b) > 2:
            continue
        absent = set(product((1, 2), repeat=2)) - set(zip(a, b, strict=True))
        if absent:
            answers[u, v] = tuple((x, y) for x, y in product(sign, repeat=2)
                                  if all(sign[x]*sign[s] + sign[y]*sign[t] <= 0 for s, t in absent))
    return answers


@cache
def matching(edges):
    """Maximum total loss from vertex-disjoint pair tests on this small panel."""
    if not edges:
        return 0
    pivot = edges[0][0]
    rest = tuple(row for row in edges if pivot not in row[:2])
    best = matching(rest)
    for u, v, loss in edges:
        if u != pivot:
            break
        best = max(best, loss + matching(tuple(row for row in rest if v not in row[:2])))
    return best


def coupled(keys, charges, domains, pairs, i):
    for j in range(len(keys)):
        if j == i:
            continue
        gain = [{m: p[m][j] - p[m][i] for m in states}
                for p, states in zip(charges, domains, strict=True)]
        best = [max(row.values()) for row in gain]
        slack = sum(best) + keys[j][0] - keys[i][0]
        if slack < 0:
            return False
        edges = []
        for (u, v), allowed in pairs.items():
            joint = max((gain[u][a] + gain[v][b] for a, b in allowed if a in gain[u] and b in gain[v]),
                        default=None)
            if joint is None:
                return False
            lost = best[u] + best[v] - joint
            if lost:
                edges.append((u, v, lost))
        if matching(tuple(edges)) > slack:
            return False
    return True


def witness(keys, charges, domains, targets):
    """Try to tie every remaining key in one relaxation assignment.

    This positive check diagnoses the limits of independent-pattern exclusion.
    No pruning depends on the search. Verify the final costs directly.
    """
    pairs = [(i, j) for i in targets for j in range(len(keys)) if j != i]
    slack = [keys[j][0] - keys[i][0] for i, j in pairs]
    rows = []
    for states, p in zip(domains, charges, strict=True):
        vectors = {tuple(p[m][j] - p[m][i] for i, j in pairs): m for m in states}
        best = tuple(map(max, zip(*vectors)))
        slack = [a + b for a, b in zip(slack, best)]
        options = [(tuple(a - b for a, b in zip(best, v)), m) for v, m in vectors.items()]
        rows.append(sorted(options, key=lambda x: sum(x[0])))

    @cache
    def search(depth, remaining):
        if depth == len(rows):
            return ()
        for loss, mask in rows[depth]:
            if all(a >= b for a, b in zip(remaining, loss)):
                tail = search(depth + 1, tuple(a - b for a, b in zip(remaining, loss)))
                if tail is not None:
                    return (mask, *tail)
        return None

    values = search(0, tuple(slack))
    search.cache_clear()
    check(values is not None, "no simultaneous tie witness in the d6 relaxation")
    check(all(v in states for v, states in zip(values, domains, strict=True)), "infeasible root mask")
    scores = [key[0] + sum(p[v][i] for p, v in zip(charges, values, strict=True))
              for i, key in enumerate(keys)]
    check(all(scores[i] == min(scores) for i in targets), "tie witness failed")
    return "".join(format(m, "x") for m in values)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "prior", "current", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    literal_checks()
    columns, cut, mass, ways, projections, total, native = inputs(
        args.archive, args.prior / "plan-d6", args.current / "plan-d6")
    unique = set().union(*(set(d) for d in mass.values()))
    keys = sorted(nondominated(unique, Fitch(columns)))
    tips = [1 << i for i in range(cut.bit_length()) if cut >> i & 1]
    signatures, charges, sites = patterns(columns, tips, keys)
    n = len(columns[0]) - 1
    domains = {need: feasible(n, cut, tips, need, signatures) for need in {p[0] for p in projections.values()}}
    passed = {d: {i for i in range(len(keys)) if survives(keys, charges, d, i)} for d in set(domains.values())}
    groups = defaultdict(list)
    pairs = relations(signatures)
    free = tuple(tuple(p) for p in charges)
    unrestricted = {i for i in range(len(keys)) if coupled(keys, charges, free, pairs, i)}
    restricted = {d: {i for i in passed[d] & unrestricted if coupled(keys, charges, d, pairs, i)}
                  for d in passed}
    raw, pooled, refined, paired, combined = {}, {}, {}, {}, {}
    used = set()
    rows = []
    shifts = [s for s in reversed(range(0, 4 * len(columns), 4))
              if len({(mask >> s) & 15 for _, mask in keys}) > 1]
    check(len(shifts) == sites, "wrong discriminating coordinates")
    for box, weights in mass.items():
        groups[projections[box]].append(box)
        raw[box] = sum(weights.values()) * ways[box]
        pooled[box] = sum(weights[k] for k in keys) * ways[box]
        d = domains[projections[box][0]]
        retained = passed[d]
        refined[box] = sum(weights[keys[i]] for i in retained) * ways[box]
        paired[box] = sum(weights[keys[i]] for i in unrestricted) * ways[box]
        combined[box] = sum(weights[keys[i]] for i in restricted[d]) * ways[box]
        for i, key in enumerate(keys):
            if weights[key]:
                states = "".join(format((key[1] >> s) & 15, "x") for s in shifts)
                rows.append([box, i + 1, key[0], states, weights[key], ways[box],
                             int(i in retained), int(i in unrestricted), int(i in restricted[d])])
                if i in restricted[d]:
                    used.add(i)
        check(0 <= combined[box] <= refined[box] <= pooled[box] <= raw[box] and
              combined[box] <= paired[box] <= pooled[box], "nonmonotone counts")
    check(sum(raw.values()) == native and sum(combined.values()) > 0, "missing native mass or optimum")
    shared, ties = set(), []
    for (need, _), boxes in groups.items():
        check(len({ways[b] for b in boxes}) == 1, "same projection has different counts")
        states = domains[need]
        targets = sorted(i for i in passed[states] if any(mass[b][keys[i]] for b in boxes))
        shared.update(targets)
        proof = witness(keys, charges, states, targets) if targets else "-"
        ties.append([",".join(map(str, boxes)), ",".join(str(i + 1) for i in targets) or "-", proof])
    args.out.mkdir(parents=True, exist_ok=True)
    records = []
    for stage, classes, bounds in (("native", len(unique), raw), ("pooled", len(keys), pooled),
                                   ("hierarchy", len(shared), refined), ("paired", len(unrestricted), paired),
                                   ("combined", len(used), combined)):
        upper = sum(bounds.values())
        records.append([stage, classes, sum(v > 0 for v in bounds.values()), upper, ratio(upper, total)])
    table(args.out / "d6-cross.tsv", "stage classes boxes upper fraction", records)
    table(args.out / "d6-cross-boxes.tsv", "box native pooled hierarchy paired combined",
          ([b, raw[b], pooled[b], refined[b], paired[b], combined[b]] for b in sorted(mass)))
    table(args.out / "d6-cross-keys.tsv", "box class score states ways cut_trees hierarchy paired combined", rows)
    table(args.out / "d6-cross-sites.tsv", "site", ([len(columns) - s // 4] for s in shifts))
    table(args.out / "d6-cross-ties.tsv", "boxes classes masks", ties)
    print(f"{sites} sites, {len(signatures)} patterns, {len(domains)} required hierarchies, "
          f"{len(passed)} domain vectors, {len(groups)} cut projections")
    print(f"Exploratory upper fraction {records[-1][-1]}, compared with native {records[0][-1]}")


if __name__ == "__main__":
    main()
