"""Fractional prices on d2 credit slices. All optimization and replay use integers."""
from functools import cache
from itertools import product

from optimal import check


def penalty(i, size):
    return size*max(0, i-2)


def price(d, h, loss):
    return min(d, max(0, h-loss))


def known(i, j, height, width4):
    return (i <= height and j <= 3) or (i <= width4 and j == 4)


@cache
def tariffs(d, h, height, m, n, width4=0):
    """Cover the unknown cells by nonnegative integer row and column prices."""
    edges = [[0 if known(i, j, height, width4) else price(d, h, penalty(i, m)+penalty(j, n))
              for j in range(1, 6)] for i in range(1, 6)]
    # Rows 1 and 2 have identical demands. Given row prices, lower each
    # column to its largest shortfall and then do the same for each row.
    # This preserves feasibility and weakly reduces every nonnegative cost.
    check(edges[0] == edges[1], "different score-one and score-two demands")
    result = set()
    for r in product(*(range(1+max(e)) for e in edges[1:])):
        initial = (r[0], *r)
        col = tuple(max(0, max(e[j]-p for p, e in zip(initial, edges))) for j in range(5))
        row = tuple(max(0, max(w-p for p, w in zip(col, e))) for e in edges)
        result.add((row, col))
    return sorted(result)


def bill(weights, prices):
    return sum(v*p for v, p in zip(weights, prices))


def check_cover(slack, sizes, d, h, height, row, col, width4=0):
    """Check all eligible joint profiles separately from the price optimization."""
    for x in product(range(1, 6), repeat=len(sizes)):
        losses = [penalty(i, m) for i, m in zip(x, sizes)]
        if sum(losses) > slack:
            continue
        paid = 0
        if height:
            if known(x[0], x[1], height, width4):
                paid = min(d, max(0, h[0]-losses[0]-losses[1]))
            else:
                paid = row[x[0]-1]+col[x[1]-1]
            losses = losses[2:]
        targets = h[1:] if height else h
        paid += sum(min(d, max(0, target-v)) for target, v in zip(targets, losses))
        check(paid >= d, "insufficient fractional price")


def quote(rows, cells, slack, sizes, height, width4=0):
    """Return a checked integer upper and a compact description of its prices."""
    check(len(rows) == len(sizes) == 5 and all(len(r) == 5 for r in rows) and
          height in (0, 3, 4) and slack >= 0 and min(sizes) > 0, "unexpected profile")
    check(width4 == 0 or (width4 == 2 and height == 4), "unsupported fourth column")
    check(all(min(r) >= 0 and sum(r) == sum(rows[0]) for r in rows), "invalid capacities")
    r, s = list(rows[0]), list(rows[1])
    for (i, j), v in cells.items():
        check(i >= 1 and j >= 1 and known(i, j, height, width4) and v >= 0, "invalid priced pair")
        r[i-1] -= v
        s[j-1] -= v
    check(min(r+s) >= 0, "negative residual capacity")
    best = None
    for d in (1, 2, 3, 4):
        # For a qualifying tuple sum(h_g - penalty_g) >= d. Clipping
        # each summand into [0,d] still leaves the sum at least d.
        budget = slack+d
        states = {0: (0, (), (), ())}
        if height:
            for h in range(budget+1):
                direct = sum(v*price(d, h, penalty(i, sizes[0])+penalty(j, sizes[1]))
                             for (i, j), v in cells.items())
                extra, a, b = min((bill(r, u)+bill(s, v), u, v)
                                  for u, v in tariffs(d, h, height, *sizes[:2], width4))
                states[h] = (direct+extra, (h,), a, b)
        for g in range(2 if height else 0, len(rows)):
            costs = [sum(v*price(d, h, penalty(i, sizes[g])) for i, v in enumerate(rows[g], 1))
                     for h in range(budget+1)]
            old, states = states, {}
            for k, (v, path, a, b) in old.items():
                for h in range(budget-k+1):
                    item = v+costs[h], (*path, h), a, b
                    if k+h not in states or item < states[k+h]:
                        states[k+h] = item
        charge, h, a, b = states[budget]
        candidate = charge//d, d, h, a, b
        if best is None or candidate < best:
            best = candidate
    upper, d, h, a, b = best
    check_cover(slack, sizes, d, h, height, a, b, width4)

    def digits(values):
        return ",".join(map(str, values)) or "-"

    return upper, f"d={d} h={digits(h)} rows={digits(a)} cols={digits(b)}"
