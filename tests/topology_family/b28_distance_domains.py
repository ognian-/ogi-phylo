"""Minimum contractions to each root mask, independently of the pricing quotient.

Use every product of the original exterior. Refinements enumerate root
partitions. A state retains the cheapest occurrence of each entire multiset,
including open stems for use by a later parent.
"""
from functools import cache
from random import Random

from b20_distance_report import check
from b21_distance_literal import clades, trees


@cache
def resolutions(terms):
    if len(terms) == 1:
        return frozenset(terms)
    masks = set()
    for cut in range(1, (1 << len(terms))-1, 2):
        a = tuple(x for j, x in enumerate(terms) if cut >> j & 1)
        b = tuple(x for j, x in enumerate(terms) if not cut >> j & 1)
        for x in resolutions(a):
            for y in resolutions(b):
                masks.add(x & y or x | y)
    return frozenset(masks)


def tip(mask):
    return (((mask,), 0),)


def merge(pairs):
    costs = {}
    for pair in pairs:
        for ports, d in pair:
            costs[ports] = min(costs.get(ports, 4), d)
    return tuple(sorted(costs.items()))


@cache
def combine(a, b):
    prices = {}
    for left, dl in a:
        for right, dr in b:
            d = dl + dr
            if d > 3:
                continue
            terms = tuple(sorted(left+right))
            for m in resolutions(terms):
                prices[m,] = min(d, prices.get((m,), 4))
            if d < 3:
                prices[terms] = min(d+1, prices.get(terms, 4))
    return tuple(sorted(prices.items()))


def exterior(path, target):
    spans, arcs = [], []
    with path.open() as stream:
        next(stream)
        for line in stream:
            i, span, _, pairs = line.strip().split('\t')
            check(int(i) == len(spans), 'unsorted exterior')
            span = int(span, 16)
            spans.append(span)
            if span & target == span or pairs == '-':
                arcs.append([])
            else:
                arcs.append([tuple(map(int, x.split('/'))) for x in pairs.split(',')])
    check(spans.count(target) == 1 and spans[-1].bit_count() == 297, 'bad exterior cut')
    return spans, arcs


def root_costs(spans, arcs, target, tips, column):
    # Sides off the path to the reference are computed forward. The
    # complementary states on that path are computed in reverse.
    side = {}
    for i, span in enumerate(spans):
        if not span & target:
            side[i] = (tip(tips[span.bit_length()][column]) if not arcs[i] else
                       merge({combine(side[x], side[y]) for x, y in arcs[i]}))
    incoming = {len(spans)-1: {tip(tips[0][column])}}
    for i in reversed(range(len(spans))):
        if spans[i] & target != target:
            continue
        up = merge(incoming.pop(i))
        if spans[i] == target:
            check(not incoming, 'bypass in compulsory exterior')
            return {key[0]: d for key, d in up if len(key) == 1}
        for x, y in arcs[i]:
            if y not in side:
                x, y = y, x
            check(x not in side and y in side, 'bad rerooted path')
            incoming.setdefault(x, set()).add(combine(up, side[y]))
    raise ValueError('missing cut')


def domains(panel, path, target, tips, rows):
    seen = {int(x.split('=')[0]): int(x.split('=')[1]) for row in rows
            if row['domains'] != '-' for x in row['domains'].split(',')}
    if not seen:
        return []
    spans, arcs = exterior(path, target)
    results = []
    for t, expected in sorted(seen.items()):
        costs = root_costs(spans, arcs, target, tips, t)
        actual = sum(1 << m for m in costs)
        check(actual == expected, 'disputed mask projection failed')
        results.append(dict(panel=panel, column=t, uncollapsed_products=sum(map(len, arcs)),
                            masks=','.join(str(m) for m in sorted(costs)), bitset=actual))
    return results


def tiny_domains():
    # Exhaust all 105 source trees and all 105 possible refinements per
    # pattern. Count missing *original* clades directly for each target.
    pool = trees(range(5))
    sets = [clades(t)[1] for t in pool]
    check(len(pool) == 105, 'five-tip controls')
    distances = [[len(a-b) for b in sets] for a in sets]
    rng = Random(2803)
    counts = [0]*4
    for _ in range(64):
        v = [rng.randrange(1, 16) for _ in range(5)]

        def literal(t):
            if isinstance(t, int):
                return v[t]
            a, b = map(literal, t)
            return a & b or a | b

        def terms(t):
            return tip(v[t]) if isinstance(t, int) else combine(terms(t[0]), terms(t[1]))

        answers = list(map(literal, pool))
        for t, lengths in zip(pool, distances):
            reference = {}
            for m, d in zip(answers, lengths):
                reference[m] = min(d, reference.get(m, 4))
            check({s[0]: d for s, d in terms(t) if len(s) == 1} == reference,
                  'wrong minimum projection distance')
            for d in reference.values():
                counts[d] += 1
    check(all(counts), 'unexercised projection budget')
    return [dict(patterns=64, sources=105, targets=105, d0=counts[0], d1=counts[1],
                 d2=counts[2], d3=counts[3])]
