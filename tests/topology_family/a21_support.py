"""Common-option inequalities for d10, independent of signed-domain discovery order."""
from collections import Counter
from functools import lru_cache
from itertools import combinations

from a19_repack import check
from a19_repack_rows import canonical
from a20_separate import UNIT


def debit(masks, full):
    """Minimum number of incompatible neighbors over the central choices."""
    levels = [full]
    for m in masks:
        levels.append(0)
        for k in range(len(levels)-1, 0, -1):
            levels[k] |= levels[k-1] & m
    return len(masks) - max(k for k, s in enumerate(levels) if s)


def proposal(neighbors, cost, full):
    """Small multi-covers by compressing equal supports, then covering missing choices."""
    cheapest = {}
    for mask, gap, j in neighbors:
        cheapest[mask] = min((gap, j), cheapest.get(mask, (UNIT, j)))
    pool = sorted((gap, j, mask) for mask, (gap, j) in cheapest.items())
    # Greedy and prefix candidates only. An unsuccessful search has no authority.
    pool = pool[:32]
    if len(pool) < 3:
        return
    best = {}
    for start in range(min(5, len(pool))):
        current = [pool[start]]
        remaining = pool[:start]+pool[start+1:]
        counts = [full]
        while len(current) <= 8:
            gap, j, mask = current[-1]
            counts.append(0)
            for k in range(len(counts)-1, 0, -1):
                counts[k] |= counts[k-1] & mask
            k = max(i for i, v in enumerate(counts) if v)
            d = len(current)-k
            loss = d*(UNIT-cost)-sum(x[0] for x in current)
            if loss > 0 and len(current) >= 3:
                ids = tuple(sorted(x[1] for x in current))
                best[ids] = (d, loss)
            if not remaining or len(current) == 8:
                break
            tight = counts[k]
            # An inexpensive event rejecting all current worst options first.
            pick = min(range(len(remaining)), key=lambda i: (
                (remaining[i][2] & tight).bit_count(), remaining[i][0], remaining[i][1]))
            current.append(remaining.pop(pick))
    for ids in sorted(best, key=lambda x: (-best[x][1], len(x), x))[:4]:
        yield best[ids][0], ids


class Supports:
    def __init__(self, atlas):
        self.atlas = atlas
        self.live = {}
        self.visits = 0

    def options(self, j, drop):
        # The bit positions are permanent indices of the global option list.
        mask = sum(1 << k for k, x in enumerate(self.atlas.groups[j]) if not x & drop)
        tag = j, mask
        if tag not in self.live:
            self.live[tag] = tuple(x for k, x in enumerate(self.atlas.groups[j]) if mask >> k & 1)
        return tag

    @lru_cache(maxsize=16384)
    def denied(self, tag):
        bad = tuple(self.atlas.kills(x) for x in self.live[tag])
        union = 0
        for z in bad:
            union |= z
        return bad, union

    @lru_cache(maxsize=524288)
    def support(self, hub, other):
        """Return a mask on the locally surviving options of the center."""
        bad, union = self.denied(hub)
        choices = self.live[other]
        if not (choices[0] & union) or any(not (x & union) for x in choices):
            return (1 << len(bad))-1
        return sum(1 << k for k, y in enumerate(bad) if any(not x & y for x in choices))

    def search(self, cond, point, mode):
        """Return violated pairs and compact hub constraints at an exact point."""
        active = []
        for j in self.atlas.groups:
            body, rhs = self.atlas.event(j)
            gap = sum(point.get(i, 0)*c for i, c in body)-UNIT*rhs
            check(gap >= 0, "negative event excess")
            if gap < UNIT:
                tag = self.options(j, cond.drop)
                check(self.live[tag], "unpaid event")
                active.append((gap, j, tag))
        active.sort()
        pairs, forks, wide = set(), {}, set()
        for cost, h, tag in active:
            full = (1 << len(self.live[tag]))-1
            if (mode == "pairs" or full == 1) and 2*cost >= UNIT:
                continue
            choices = []
            for g, j, t in active:
                if cost+g >= UNIT:
                    break
                if h == j or ((mode == "pairs" or full == 1) and (cost, h) > (g, j)):
                    continue
                self.visits += 1
                mask = self.support(tag, t)
                if mask == 0:
                    pairs.add((min(h, j), 1, (max(h, j),)))
                elif mode != "pairs" and mask != full:
                    choices.append((mask, g, j))
            if mode != "pairs":
                for (a, ga, i), (b, gb, j) in combinations(choices, 2):
                    if a & b or ga+gb+cost >= UNIT:
                        continue
                    key = tuple(sorted((h, i, j)))
                    forks.setdefault(key, (h, 1, tuple(sorted((i, j)))))
            if mode == "wide" and len(choices) >= 3:
                wide.update((h, d, ids) for d, ids in proposal(choices, cost, full))
        # Never charge a triple as a new obstruction when a pair already fails.
        unique = {spec for spec in forks.values() if
                  (spec[2][0], 1, (spec[2][1],)) not in pairs}
        return sorted(pairs)+sorted(unique)+sorted(wide)


def inequality(atlas, spec):
    h, d, ids = spec
    check(h in atlas.groups and tuple(sorted(set(ids))) == ids and h not in ids
          and 1 <= d <= len(ids) <= 8 and all(i in atlas.groups for i in ids), "unknown support row")
    body = Counter()
    bound = d
    for j in (h, *ids):
        a, b = atlas.event(j)
        factor = d if j == h else 1
        body.update({i: c*factor for i, c in a})
        bound += b*factor
    return canonical(body), bound


def prove(atlas, cond, spec):
    """Independently verify using named clades, without option masks or a fitted point."""
    h, d, ids = spec

    def possible(j):
        return [atlas.decode(x) for x in atlas.groups[j]
                if all(z not in cond.ban and atlas._compatible(z, cond.need) for z in atlas.decode(x))]

    center = possible(h)
    outer = list(map(possible, ids))
    check(center and all(outer), "missing individual option")
    for option in center:
        forced = sum(not any(all(atlas._compatible(x, p) for x in option) for p in variants)
                     for variants in outer)
        check(forced >= d, "support debit too large")
