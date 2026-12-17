"""Audit path cuts independently with bit sets of equal observed words."""

from collections import Counter, defaultdict
from itertools import combinations

from construct_records import require


def closure(groups, start):
    """Grow a connected set to a fixed point under overlapping sets of tips."""
    while True:
        previous = start
        for group in groups:
            if group & start:
                start |= group
        if start == previous:
            return start


def separates(groups, letters, a, b):
    # A constant path at a distinct letter cannot meet the first path.
    # Connecting several such paths keeps their union disjoint from it.
    avoid = []
    for site, components in groups.items():
        colors = letters[site]
        if colors[a[0]] != colors[a[1]]:
            continue
        if not (closure(components, 1 << a[0]) & (1 << a[1])):
            continue
        avoid.extend(
            m for m in components if colors[m.bit_length() - 1] != colors[a[0]]
        )
    return bool(closure(avoid, 1 << b[0]) & (1 << b[1]))


def projection_paths(obs, ref, weights, rows, terms, target):
    require(1 <= target <= len(ref) and bool(terms), "target")
    pairs = [i for i, t in enumerate(terms) if t[0] >= 2]
    require(bool(pairs) and pairs[0] > 0, "missing paths or supports")
    first, end = pairs[0], pairs[-1] + 1
    require(len(pairs) == end - first, "interleaved paths")
    supports = terms[:first]
    require(supports == sorted(set(supports)), "support order")
    paths = [(a - 2, b) for a, b in terms[first:end]]
    d = len(paths)
    if end == len(terms):
        masks = [(1 << d) - 1] * first
    else:
        require(d <= 64 and len(terms) - end == first, "mask count")
        masks = []
        for tag, mask in terms[end:]:
            require(tag == 0 and 0 < mask < (1 << d), "mask range")
            masks.append(mask)

    def column(site):
        value = ref[site - 1]
        return [value, *(row.get(site, value) for row in obs)]

    letters = {target: column(target)}
    used = {u for p in paths for u in p}
    require(
        len(used) == 2 * d and min(used) >= 0 and max(used) <= len(obs),
        "repeated or invalid terminal",
    )
    require(
        all(letters[target][a] != letters[target][b] for a, b in paths),
        "constant path",
    )
    bonus = d + 1 - len(set(letters[target]))
    require(bonus > 0, "unproductive cut")
    rhs = bonus
    coeff = Counter({target: 1})
    rules = []
    for (tag, key), mask in zip(supports, masks, strict=True):
        if tag == 0:
            require(0 <= key < len(rows) and rows[key]["kind"] == 0, "weight row")
            cells, price = weights[key]
            require(
                2 <= len(cells) <= 32
                and list(cells) == sorted(cells)
                and all(v == 1 for v in cells.values())
                and rows[key]["denominator"] == 1
                and price >= 0,
                "unit premise",
            )
            sites, cost = tuple(cells), int(price)
        else:
            require(tag == 1, "unknown premise")
            sites, cost = (key,), 0
        multiplier = min(mask.bit_count(), bonus)
        rhs += multiplier * cost
        for s in sites:
            require(1 <= s <= len(ref), "site")
            coeff[s] += multiplier
            if s not in letters:
                letters[s] = column(s)
        equal = defaultdict(int)
        for t, word in enumerate(zip(*(letters[s] for s in sites), strict=True)):
            equal[word] |= 1 << t
        groups = [m for m in equal.values() if m.bit_count() > 1]
        rules.append((mask, sites, groups))

    for i, j in combinations(range(d), 2):
        groups = defaultdict(list)
        for mask, sites, components in rules:
            if mask & ((1 << i) | (1 << j)):
                for s in sites:
                    groups[s].extend(components)
        require(
            separates(groups, letters, paths[i], paths[j])
            or separates(groups, letters, paths[j], paths[i]),
            f"unsupported path pair {i},{j}",
        )
    require(rhs < 2**64 and max(coeff.values()) < 2**63, "cut overflow")
    return dict(coeff), rhs
