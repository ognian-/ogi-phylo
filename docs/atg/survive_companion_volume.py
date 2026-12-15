"""Refine a donor plan under a donor ceiling using the physical product volume."""

from dataclasses import dataclass
from math import prod

from survive_companion import check, solve, verify


def volume(active):
    """Count complete assignments separately for every physical parent."""
    return sum(prod(map(len, cells)) for cells in active)


def posted(p, donors):
    result = [[set(slot) for slot in row] for row in p.installed]
    for h, *values in donors:
        for i, k in enumerate(values):
            result[h][i].add(k)
    return result


@dataclass(frozen=True)
class Plan:
    status: str
    donors: tuple
    volume: int
    nodes: int


def thin(p, ceiling, *, incumbent=None, node_limit=100000):
    """Minimize sum of per-label products at a fixed donor ceiling.

    Require a feasible incumbent to make cutoff safe. The ceiling applies to
    this one partition. The secondary objective is a proxy for chart work.
    """
    if incumbent is None:
        trial = solve(p, node_limit=node_limit)
        check(trial.upper is not None, "no feasible plan")
        incumbent = trial.donors
    verify(p, incumbent)
    check(len(incumbent) <= ceiling and node_limit >= 0, "incumbent outside ceiling")
    best = tuple(tuple(d) for d in incumbent)
    score = (volume(posted(p, best)), len(best))
    labels = range(len(p.installed))
    demands = [(tuple(enumerate(t)), hs or labels) for t, hs in p.targets] + [
        (((i, k),), hs or labels) for i, k, hs in p.requests
    ]
    demands.sort(key=lambda t: (-len(t[0]), len(t[1])))
    seed = posted(p, ())
    stack = [(0, seed)]
    visited = 0
    while stack and visited < node_limit:
        depth, active = stack.pop()
        visited += 1
        widths = [
            max(
                len(col) - len(old)
                for col, old in zip(row, p.installed[h], strict=True)
            )
            for h, row in enumerate(active)
        ]
        needed = sum(widths)
        if needed > ceiling:
            continue
        obj = (volume(active), needed)
        if obj >= score:
            continue
        if depth == len(demands):
            placements = []
            for h, width in enumerate(widths):
                added = [
                    sorted(col - set(old))
                    for col, old in zip(active[h], p.installed[h], strict=True)
                ]
                for k in range(width):
                    placements.append(
                        (
                            h,
                            *(
                                extra[k] if k < len(extra) else p.installed[h][i][0]
                                for i, extra in enumerate(added)
                            ),
                        )
                    )
            best = tuple(placements)
            score = obj
            continue
        items, aliases = demands[depth]
        if any(all(v in active[h][i] for i, v in items) for h in aliases):
            stack.append((depth + 1, active))
            continue
        for h in reversed(aliases):
            row = active[h].copy()
            if p.writable and any(
                v not in row[i] and v not in p.writable[h][i] for i, v in items
            ):
                continue
            for i, v in items:
                row[i] = row[i] | {v}
            child = active.copy()
            child[h] = row
            stack.append((depth + 1, child))
    verify(p, best)
    check(score == (volume(posted(p, best)), len(best)), "volume mismatch")
    return Plan("bounded" if stack else "exact", best, score[0], visited)
