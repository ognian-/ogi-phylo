"""Shared prefix-only prices, contexts and packet predictions for T18."""

from collections import Counter, defaultdict
from math import log2
from random import Random

from a15_founder import check, parse
from a15_founder_grammar import literal
from t17_memory import archived_tree
from t17_retention import solve
from t18_walk import CLOCK

BUDGETS = (16, 32)
SAMPLES = 48
CAP = 50000
ARMS = ("uniform", "live", "support", "witness", "packets", "direct", "history",
        "exterior", "diffusion", "shuffle")


def viable(e, menu):
    """Filter partial archives to complete productions with a route to the root."""
    good = set(e.tips)
    candidates = []
    for m, (a, b) in sorted(menu):
        if a in good and b in good:
            good.add(m)
            candidates.append((m, (a, b)))
    check(e.full in good, "lost active tree")
    good = {e.full}
    keep = set()
    for m, children in reversed(candidates):
        if m in good:
            good.update(children)
            keep.add((m, children))
    return frozenset(keep)


def price(e, menu):
    """Compact inside-only response DP for the common candidate screen."""
    dp = {m: {x.profile: (0, 1)} for m, x in e.tips.items()}
    work = 0
    for m, (a, b) in sorted(menu):
        if a not in dp or b not in dp:
            continue
        dest = dp.setdefault(m, {})
        work += len(dp[a])*len(dp[b])
        check(work <= CAP, "repricing work cap")
        for p, (cx, x) in dp[a].items():
            for q, (cy, y) in dp[b].items():
                r, d = e.fitch.join(p, q)
                value = cx+cy+d
                old = dest.get(r)
                if old is None or value < old[0]:
                    dest[r] = (value, x*y)
                elif value == old[0]:
                    dest[r] = (value, old[1]+x*y)
    roots = [(c+e.fitch.join(p, e.fitch.leaves[0])[1], n) for p, (c, n) in dp[e.full].items()]
    best = min(c for c, n in roots)
    return best, sum(n for c, n in roots if c == best), work


def usage(pool):
    """Exact counts for every live named split and every state exterior."""
    inside, outside = {}, Counter()
    root = max(k[0] for k in pool.rules)
    for k in sorted(pool.rules):
        links = pool.rules[k]
        inside[k] = sum(inside[l]*inside[r] for l, r in links) if links else 1
        outside[k] = int(k[0] == root)
    check(pool.count == sum(inside[k] for k in inside if k[0] == root), "root count")
    visits = Counter()
    exterior = Counter()
    for k in sorted(pool.rules, reverse=True):
        exterior[k[0]] += outside[k]
        for a, b in pool.rules[k]:
            visits[k[0], (a[0], b[0])] += outside[k]*inside[a]*inside[b]
            outside[a] += outside[k]*inside[b]
            outside[b] += outside[k]*inside[a]
    check(sum(visits.values()) == pool.count*(root.bit_count()-1), "usage normalization")
    return visits, exterior


def read_group(e, records):
    trees = {}
    for r in records:
        idx = int(r["step"]), int(r["donor"])
        tree = e.read(parse(r["clades"]))
        check(idx not in trees and tree.key.hex() == r["key"] and e.score(tree) == int(r["score"]),
              "prefix mismatch")
        trees[idx] = frozenset(literal(tree).items())
    check(len(trees) == 6*(CLOCK+1), "incomplete prefix")
    return [[trees[t, i] for i in range(6)] for t in range(CLOCK+1)]


def packets(tree, active, present):
    """An old split plus exactly the missing descendants in its literal tree."""
    needed = {}
    for m, (a, b) in sorted(tree):
        packet = {(m, (a, b))}
        for c in (a, b):
            if c not in present:
                packet.update(needed[c])
        if m in present and (m, (a, b)) not in active:
            yield frozenset(packet), m
        needed[m] = packet


def propagate(addresses, values):
    """Lazy normalized diffusion on the observed packet/boundary incidence graph."""
    by_span = defaultdict(list)
    for i, boundary in enumerate(addresses):
        for m in sorted(boundary):
            by_span[m].append(i)
    for _ in range(3):
        means = {m: sum(values[i] for i in ids)/len(ids) for m, ids in by_span.items()}
        values = [(v+sum(means[m] for m in sorted(row))/len(row))/2
                  for v, row in zip(values, addresses, strict=True)]
    return values


def encode(e, selection):
    width = (e.n+7)//8
    return b"".join(v.to_bytes(width, "big") for _, ab in sorted(selection) for v in ab)


def decode(e, binary):
    width = (e.n+7)//8
    menu = set()
    for j in range(0, len(binary), 2*width):
        a = int.from_bytes(binary[j:j+width], "big")
        b = int.from_bytes(binary[j+width:j+2*width], "big")
        check(0 < a < b <= e.full and not a & b, "corrupt archive")
        menu.add((a | b, (a, b)))
    check(encode(e, menu) == binary, "noncanonical archive")
    return frozenset(menu)


def nominate(e, frames, tag, bids):
    current = [frozenset.union(*f[:3]) for f in frames]
    active = current[-1]
    present = {m for m, _ in active} | e.tips.keys()
    base = [solve(e, a) for a in current]
    pooled = [solve(e, frozenset.union(*f)) for f in frames]
    heads = [usage(p)[1] for p in base]
    work = sum(x.joins for x in base+pooled)
    available = frozenset.union(*(tree for f in frames for tree in f))-active
    live = frozenset.union(*(p.splits for p in pooled))-active
    support = Counter()
    for p in pooled:
        for split, multiplicity in usage(p)[0].items():
            if split in available:
                support[split] += multiplicity/p.count

    def random_order(values, label):
        order = sorted(values)
        Random(f"{tag}:{label}").shuffle(order)
        return order

    backup = random_order(available, "uniform")
    ranked = {"uniform": backup, "live": random_order(live, "live"),
              "support": sorted(backup, key=lambda x: -round(support[x], 11))}
    # Trace the best complementary witness on each paid chart. Its connected
    # packets receive priority for the one-witness arm.
    winners = [archived_tree(e, p, active, True) for p in pooled]
    best = min(range(len(winners)), key=lambda t: (tuple(-x for x in winners[t][0]), pooled[t].price, -t))
    witness = winners[best][1]
    offers = {}
    for tree in [x for f in frames for x in f] + [w for _, w in winners]:
        for parts, m in packets(tree, active, present):
            if len(parts) <= max(BUDGETS):
                offers[tuple(sorted(parts))] = m
    # Exactly the same observations and price probes for every prediction.
    proposed = random_order(offers, "panel")[:SAMPLES]
    boundaries, signals, temporal, robust = [], [], [], []
    for i, parts in enumerate(proposed):
        m = offers[parts]
        package = frozenset(parts)
        boundary = {m} | {c for _, ab in parts for c in ab if c in present and c not in e.tips}
        boundaries.append(boundary)
        gains = []
        for t, (a, p) in enumerate(zip(current, base, strict=True)):
            value, count, joins = price(e, a | package)
            check(value <= p.price and (value < p.price or count >= p.count), "incumbent regression")
            work += joins
            gain = 1024*(p.price-value)+log2(count)-log2(p.count)
            gains.append(gain)
            bids.append([i, t, len(parts), hex(m), p.price, p.count, value, count, joins, heads[t][m]])
        # Unique accepting contexts at the anchor measure the risk of losing
        # its exterior. Use its geometric survival frequency across the prefix.
        signals.append(gains[-1]/len(parts))
        temporal.append(sum(gains)/len(gains)/len(parts))
        coverage = sum(h[m] > 0 for h in heads)/len(heads)
        breadth = sum(log2(1+h[m])/log2(1+p.count) for h, p in zip(heads, base, strict=True))/len(heads)
        robust.append(temporal[-1]*coverage*(1+breadth))
    shuffled = temporal.copy()
    Random(f"{tag}:shuffle").shuffle(shuffled)
    scores = {"packets": [0]*len(proposed), "direct": signals, "history": temporal,
              "exterior": robust, "diffusion": propagate(boundaries, temporal),
              "shuffle": propagate(boundaries, shuffled)}
    order = {k: sorted(range(len(v)), key=lambda i: -round(v[i], 11)) for k, v in scores.items()}
    for k in BUDGETS:
        check(len(backup) >= k, "insufficient archive candidates")
        for arm in ARMS:
            chosen = set()
            if arm == "witness":
                candidates = [p for p, _ in packets(witness, active, present)]
                candidates.sort(key=lambda p: (len(p), sorted(p)))
            elif arm in order:
                candidates = [proposed[i] for i in order[arm]]
            else:
                candidates = []
            for packet in candidates:
                if len(chosen.union(packet)) <= k:
                    chosen.update(packet)
            for x in ranked.get(arm, [])+backup:
                if len(chosen) == k:
                    break
                chosen.add(x)
            check(chosen <= available and len(chosen) == k, "storage violation")
            binary = encode(e, chosen)
            example = price(e, active | chosen)
            yield [arm, k, len(binary), len(available), len(live), len(offers), len(proposed),
                   work, example[0], example[1], example[2], binary.hex()]
