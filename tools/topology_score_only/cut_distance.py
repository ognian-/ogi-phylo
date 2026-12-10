"""Charge disjoint connections between cells separated by required splits."""

from functools import lru_cache


@lru_cache(maxsize=256)
def cell_tree(required, universe):
    """Return the components after cutting the required edges, including empty ones."""
    covers = (*sorted(required, key=lambda cover: (cover.bit_count(), cover)), universe)
    children = [[] for _ in covers]
    cells = list(covers)
    for child, cover in enumerate(covers[:-1]):
        parent = next(index for index in range(child + 1, len(covers)) if cover & covers[index] == cover)
        if cells[parent] & cover != cover:
            raise ValueError('incompatible required splits')
        cells[parent] ^= cover
        children[parent].append(child)
    return tuple(cells), tuple(tuple(parts) for parts in children)


def cut_distance_floor(projected, width, required, universe, *, cell_floor=None):
    """Bound the block score for every tree displaying all the required splits."""
    cells, children = cell_tree(tuple(sorted(required)), universe)
    state_bit = ((1 << (2 * width)) - 1) // 3
    observed = [frozenset(row for row, tips in projected.items() if tips & cell) for cell in cells]
    distinct = [max(0, len(rows) - 1) for rows in observed]
    intrinsic = distinct if cell_floor is None else [
        max(base, cell_floor(rows, width)) if rows else 0 for rows, base in zip(observed, distinct)
    ]

    def weight(parent, child):
        outside, inside = observed[parent], observed[child]
        if not outside or not inside or outside & inside:
            return 0
        already_paid = intrinsic[parent] + intrinsic[child] - distinct[parent] - distinct[child]
        distance = width
        for left in outside:
            for right in inside:
                changed = left ^ right
                distance = min(distance, ((changed | (changed >> 1)) & state_bit).bit_count())
                if distance <= max(1, already_paid):
                    return max(0, distance - already_paid)
        return max(0, distance - already_paid)

    # Each chosen edge uses the interiors of its two incident components.
    # A maximum-weight matching therefore charges disjoint pieces of the tree.
    free = []
    used = []
    for parent, parts in enumerate(children):
        subtotal = sum(free[child] for child in parts)
        gain = max((weight(parent, child) + used[child] - free[child] for child in parts), default=0)
        used.append(subtotal)
        free.append(subtotal + max(0, gain))
    return sum(intrinsic) + free[-1]
