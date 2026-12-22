"""Finite integer tariffs on partially observed, possibly overlapping mark pairs."""
from collections import Counter
from itertools import product
from a21_joint_profiles import BITS, STATES, colors, counts, join
from optimal import check


def pay(a, b, i, j):
    return a*max(0, i-2) + b*max(0, j-2)


def free(n, marks, weights, hi, hj, budget, clipped):
    """Unconditional histogram with the original exterior, before all credit grants."""
    labels = colors(n, marks)
    code = sum(BITS[k] for k in labels[:-1])
    out = Counter()
    for i, j in product(range(hi+1), range(hj+1)):
        if pay(*weights, i, j) > budget:
            continue
        for k, mass in counts(code, i, j):
            _, x, y = join(STATES[k], STATES[labels[-1]])
            a, b = i+x, j+y
            p = pay(*weights, a, b)
            if a <= hi and b <= hj and p <= budget:
                out[min(a, 2) if clipped else a, min(b, 2) if clipped else b, p] += mass
    return out


def labels(pair):
    return sum(1 << int(i) for i in pair)


def verify(tables, slack, receipt):
    # A paid tuple is covered because sum(h-p) >= d. Clipping each
    # positive part to d cannot bring a sum of at least d below d.
    bound, d, terms = receipt
    check(d > 0 and slack >= 0, 'bad denominator')
    cost = threshold = used = 0
    for pair, h in terms:
        check(not used & labels(pair), 'repeated mark')
        used |= labels(pair)
        ledger = tables[pair]
        check(1 <= h <= len(ledger), 'unobserved score')
        threshold += h
        cost += sum(min(d, max(0, h-p))*v for p, v in enumerate(ledger))
    check(threshold >= slack+d, 'insufficient threshold')
    check(cost//d == bound, 'bad tariff objective')
    return bound


def price(tables, slack, max_d=3):
    """Find the cheapest mix of disjoint charts and check its integer cover."""
    best = None
    for d in range(1, max_d+1):
        need = slack+d
        states = {(0, 0): (0, ())}
        for pair, values in sorted(tables.items()):
            flag = labels(pair)
            total = running = 0
            previous = [(u, s, v, t) for (u, s), (v, t) in states.items()
                        if not u & flag and s < need]
            for h, amount in enumerate(values[:need], 1):
                running += amount
                if h > d:
                    running -= values[h-d-1]
                total += running
                for used, old, cost, terms in previous:
                    if old+h <= need:
                        key = used | flag, old+h
                        if key not in states or cost+total < states[key][0]:
                            states[key] = cost+total, terms+((pair, h),)
        for (_, s), (v, terms) in states.items():
            if s == need:
                value = v//d, d, terms
                if best is None or value < best:
                    best = value
    if best is not None:
        verify(tables, slack, best)
    return best


def compact(receipt):
    if receipt is None:
        return '-'
    value, d, terms = receipt
    return str(d)+'/' + ','.join(k+'@'+str(h) for k, h in terms)


def splice(old, refined):
    """Split by new slack, charging the high tail to the original slack ledger."""
    limits = []
    cost = 0
    for k in range(len(old)+1):
        limits.append((cost+sum(old[k:]), k))
        if k == len(old) or k not in refined:
            break
        cost += refined[k]
    return min(limits)


def recover(original, shifted, limit, cap):
    """Split by one newly credited binary event via coefficient differences."""
    fail, hit = Counter(), Counter()
    for p in range(cap+1):
        previous = 0
        for c in range(limit+1):
            fail[c, p] = shifted[c, p]-previous
            previous = hit[c, p] = original[c, p]-fail[c, p]
            check(min(fail[c, p], previous) >= 0, 'negative shifted component')
        check(not previous, 'uncancelled shift')
    return fail, hit


def transport(source, c, missing):
    """Upper bound by the source counts in all possible predecessor buckets."""
    out = {}
    for pair, (n, mass, *_) in source.items():
        out[pair] = [sum(mass[t, p] for t in range(max(0, c-missing), c+1))
                     for p in range(n+1)]
    return out


def tighten(old, additional):
    for pair, row in additional.items():
        previous = old.setdefault(pair, [])
        for p, count in enumerate(row):
            if p < len(previous):
                previous[p] = min(previous[p], count)
            else:
                previous.append(count)
