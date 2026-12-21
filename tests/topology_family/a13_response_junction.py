"""Independent exact enumeration of the small d6 exterior for A13.

Keep a required local region and the largest disjoint clade as symbolic
leaves. Resolve everything else on named tips, respecting bans. Reroot at
the large clade and recompute each whole Fitch vector, including the UA.
Only the large clade receives a site-independent palette relaxation.
"""

from collections import Counter
from functools import lru_cache, reduce
from itertools import combinations, product
from operator import or_

from conditional_local import palette_vector
from independent import hierarchy
from optimal import check
from pair_residual import count


JUNCTION = "box source cut profile trees exterior outside lower lower_hits undominated".split()


class Fitch:
    """One integer with four bits per input site, first site at the high end."""

    def __init__(self, columns):
        self.ones = ((1 << (4 * len(columns))) - 1) // 15
        self.leaves = {0 if j == 0 else 1 << (j - 1):
                       int("".join(format(b, "x") for b in seq), 16)
                       for j, seq in enumerate(zip(*columns, strict=True))}

    def empty(self, sets):
        occupied = (sets | (sets >> 1) | (sets >> 2) | (sets >> 3)) & self.ones
        return occupied ^ self.ones

    def join(self, x, y):
        common = x & y
        change = self.empty(common)
        return common | ((x | y) & (15 * change)), change.bit_count()


def recount(region, need, ban):
    """Count legal internal refinements of a required clade on dense local ranks."""
    bits = [1 << i for i in range(region.bit_length()) if region >> i & 1]

    def project(values):
        return {sum(1 << i for i, bit in enumerate(bits) if m & bit) for m in values
                if m != region and m & region == m}

    return count(len(bits), project(need), project(ban))


def skeletons(parts, ban, full, root, cut):
    """Enumerate all unordered legal binary trees with two contracted leaves."""

    @lru_cache(None)
    def visit(children):
        mask = sum(children)
        if mask in ban:
            return []
        if len(children) == 1:
            if mask in (root, cut) or mask.bit_count() == 1:
                return [mask]
            return visit(tuple(parts[mask]))
        out = []
        # The first child always goes on the left.
        for size in range(1, len(children)):
            for right in combinations(children[1:], size):
                left = tuple(x for x in children if x not in right)
                out.extend(product(visit(left), visit(right)))
        return out

    trees = visit((full,))
    check(len(trees) == len(set(trees)) > 0, "repeated or missing exterior tree")

    def move(tree, above):
        # Remove the large-clade edge. Convert its end facing toward the
        # UA into the root, retaining the UA as a fixed terminal.
        if isinstance(tree, int):
            return above if tree == cut else None
        a, b = tree
        return move(a, (b, above)) or move(b, (a, above))

    return [move(tree, 0) for tree in trees]


def relaxed(columns, parts, cut):
    """Rebuild the palette relaxation within the large clade only."""
    states = {1 << j: bytes(bases) for j, bases in enumerate(zip(*[c[1:] for c in columns], strict=True))
              if (1 << j) & cut}
    base = 0
    for mask, kids in parts.items():
        if mask & cut == mask:
            extra, states[mask] = palette_vector(tuple(states[m] for m in kids))
            base += extra
    return base, int("".join(format(x, "x") for x in states[cut]), 16)


def nondominated(keys, fitch):
    """A different spanning topology may beat this one for every parent.

    Each key assumes a per-site concrete state in the observed palette.
    Outside the preferred set the penalty is exactly one. Count every
    site where the cheaper rival could lose the advantage of matching
    the target's preferred state. Equality must preserve the target.
    """
    retained = set()
    for cost, target in sorted(keys):
        if not any(other < cost and cost - other > fitch.ones.bit_count() -
                   fitch.empty(target & ~rival).bit_count() for other, rival in retained):
            retained.add((cost, target))
    return retained


def grouped_contexts(n, need, ban, root, cut, entries, fitch, *, exhaustive):
    """Reroot the constraints, then count legal exterior responses on named subsets.

    Add UA as a named terminal. Each clade containing the cut becomes
    its complement, including UA. Internal and crossing bans at either
    contracted clade have already been handled or are impossible.
    """
    ua = 1 << n
    full = ua * 2 - 1
    boundary = full ^ cut

    def project(values):
        return {full ^ m if m & cut else m for m in values
                if m != root and m & cut in (0, cut) and m & root in (0, root)}

    banned = project(ban)
    remaining = set(fitch.leaves) - {0}
    remaining = {tip for tip in remaining if not tip & (root | cut)} | {ua, root}
    cells = {tip: () for tip in remaining}
    for mask in sorted(project(need), key=int.bit_count):
        kids = sorted(x for x in remaining if x & mask)
        check(sum(kids) == mask and 2 <= len(kids) <= 11, "invalid projected clade")
        # Index a cell by its actual tip mask. Splitting the children
        # cannot introduce a clade crossing a required clade.
        for size in range(2, len(kids) + 1):
            for subset in combinations(kids, size):
                whole = sum(subset)
                pairs = []
                if whole not in banned:
                    for count in range(1, size):
                        for half in combinations(subset[1:], count):
                            left = sum(half)
                            pairs.append((left, whole ^ left))
                cells[whole] = pairs
        remaining.difference_update(kids)
        remaining.add(mask)
    check(remaining == {boundary}, "incomplete rerooted hierarchy")

    @lru_cache(None)
    def solve(mask, profile):
        if mask == root:
            cost, _, p = entries[profile]
            return 1, {(cost, p): 1}
        if mask.bit_count() == 1:
            return 1, {(0, fitch.leaves[0 if mask == ua else mask]): 1}
        total = 0
        counts = Counter()
        for left, right in cells[mask]:
            a_size, xs = solve(left, profile if left & root else None)
            b_size, ys = solve(right, profile if right & root else None)
            total += a_size * b_size
            for (a, x), m in xs.items():
                for (b, y), k in ys.items():
                    p, delta = fitch.join(x, y)
                    counts[(a + b + delta, p)] += m * k
        if not exhaustive:
            best = {}
            for c, p in counts:
                best[p] = min(c, best.get(p, c))
            counts = {(c, p): counts[c, p] for p, c in best.items()}
        return total, counts

    responses = {i: solve(boundary, i) for i in entries}
    solve.cache_clear()
    return responses


def couple(columns, need, ban, root, entries, winners, fitch, *, exhaustive=False, shared=None):
    n = len(columns[0]) - 1
    full = (1 << n) - 1
    parts = hierarchy(n, sorted(need | {full}))
    cut = max((x for x in need if not x & root), key=int.bit_count)
    outside, states = relaxed(columns, parts, cut)
    if shared is None:
        shared = {}

    def relevant(values):
        return frozenset(m for m in values if m & cut in (cut, 0) and m & root in (root, 0))

    # Never cache the relaxation inside the cut on this key. It depends
    # on the very hierarchies deliberately omitted from the exterior.
    key = root, cut, id(entries), relevant(need), relevant(ban)
    if key not in shared:
        shared[key] = grouped_contexts(n, need, ban, root, cut, entries, fitch, exhaustive=exhaustive)
    exact = shared[key]
    totals = {size for size, _ in exact.values()}
    check(len(totals) == 1 and min(totals) > 0, "unequal exterior domains")
    contexts = totals.pop()
    trees = skeletons(parts, ban, full, root, cut) if exhaustive else []
    available = reduce(or_, (v for tip, v in fitch.leaves.items() if tip & cut))
    bounds = {}
    groups = {}
    for i, (inside, _, profile) in entries.items():
        # One small named exterior tree throughout all sites.
        @lru_cache(None)
        def solve(tree):
            if tree == root:
                return inside, profile
            if isinstance(tree, int):
                return 0, fitch.leaves[tree]
            left, right = tree
            a, x = solve(left)
            b, y = solve(right)
            mask, changes = fitch.join(x, y)
            return a + b + changes, mask

        if trees:
            check(Counter(map(solve, trees)) == exact[i][1], "joint chart differs from literal enumeration")
        charges, keys = Counter(), Counter()
        for (cost, sets), multiplicity in exact[i][1].items():
            charges[cost + outside + fitch.empty(sets & states).bit_count()] += multiplicity
            # A base absent from the entire cut cannot occur in its
            # root Fitch set. If none of our preferred bases occurs,
            # charge the inevitable change now and allow any base.
            hit = sets & available
            missed = fitch.empty(hit)
            keys[(cost + missed.bit_count(), hit | (15 * missed & available))] += multiplicity
        solve.cache_clear()
        best = min(charges)
        bounds[i] = best, charges[best]
        groups[i] = keys
    unique = set().union(*(set(g) for g in groups.values()))
    retained = nondominated(unique, fitch)
    rows = []
    for i, (_, ways, _) in entries.items():
        surviving = sum(value for key, value in groups[i].items() if key in retained) if i in winners else 0
        rows.append((f"{cut:x}", i, ways, contexts, outside, *bounds[i], surviving))
    mass = Counter()
    for i, (_, ways, _) in entries.items():
        if i in winners:
            for key, mult in groups[i].items():
                if key in retained:
                    mass[key] += ways * mult
    # Ignore costlier duplicates in this diagnostic too, so both modes
    # (exhaustive and grouped) report the same number of response masks.
    return cut, len({mask for _, mask in unique}), len(retained), rows, mass
