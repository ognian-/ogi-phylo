"""Price recombinations of an entire SPR shell using exact exterior-response classes."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, nodes, proper, table, tags
from a18_condition_contacts import Scanner, read_cases
from a18_conditioned import literal


def support(profile, ones):
    # For each possible mask, store the coordinates where it occurs.
    result = {}
    for value in (1, 2, 4, 8):
        bits = (profile >> (value.bit_length()-1)) & ones
        if bits:
            result[value] = bits
    check(sum(v.bit_count() for v in result.values()) == ones.bit_count(), "ambiguous leaf")
    return result


def update(target, a, b):
    for x, u in a.items():
        for y, v in b.items():
            w = u & v
            if w:
                z = x & y or x | y
                target[z] = target.get(z, 0) | w


def compress(f, profile, exterior):
    # At coordinates with no possible intersection charge a fixed unit.
    # Else keep the exact set of exterior masks penalized.
    lost, bits = [], f.ones
    for q, allowed in exterior:
        miss = f.empty(profile & q)
        lost.append(miss & allowed)
        bits &= miss
    return tuple(b & ~bits for b in lost), bits.bit_count()


def price(e, menu, cap=150000, limit=2000000):
    f = e.fitch
    rules = defaultdict(list)
    for m, a, b in sorted(menu):
        rules[m].append((a, b))
    count = {m: 1 for m in e.tips}
    inner = defaultdict(dict)
    for m in e.tips:
        inner[m] = support(f.leaves[m], f.ones)
    for m, choices in rules.items():
        count[m] = sum(count[a]*count[b] for a, b in choices)
        for a, b in choices:
            update(inner[m], inner[a], inner[b])
    outer = defaultdict(dict)
    outer[e.full] = support(f.leaves[0], f.ones)
    for m in reversed(rules):
        for a, b in rules[m]:
            if a in rules:
                update(outer[a], outer[m], inner[b])
            if b in rules:
                update(outer[b], outer[m], inner[a])
    del inner
    print("menu", len(menu), len(rules), len(str(count[e.full])), flush=True)
    # [cost, representative profile, count, clade, left, right]
    states = {m: [[0, f.leaves[m], 1, m, None, None]] for m in e.tips}
    pairs = size = peak = raw = 0
    for m, choices in rules.items():
        outside = [(q*(f.ones & b), b) for q, b in outer.pop(m).items()]
        data, cache = {}, {}
        for a, b in choices:
            for x in states[a]:
                for y in states[b]:
                    pairs += 1
                    if pairs > limit:
                        return count[e.full], size, peak, raw, pairs, None, None
                    p, delta = f.join(x[1], y[1])
                    if p not in cache:
                        cache[p] = compress(f, p, outside)
                    sig, forced = cache[p]
                    cost = x[0]+y[0]+delta
                    old = data.get(sig)
                    if old is None or cost+forced < old[0]:
                        data[sig] = (cost+forced, [cost, p, x[2]*y[2], m, x, y])
                    elif cost+forced == old[0]:
                        old[1][2] += x[2]*y[2]
                    if size+len(data) > cap:
                        return count[e.full], size, peak, raw, pairs, None, None
        raw += len(cache)
        size += len(data)
        peak = max(peak, len(data))
        states[m] = [v for _, v in data.values()]
    winner, = states[e.full]

    def build(v):
        return e.join(build(v[4]), build(v[5])) if v[4] else e.tips[v[3]]

    tree = build(winner)
    check(tree.cost == winner[0] and tree.profile == winner[1], "reconstruction")
    return count[e.full], size, peak, raw, pairs, tree, winner[2]


def run(root, out, rise):
    e = Experiment(root)
    scan = Scanner(out/"contacts.so", e)
    _, row, req, ban, trees = next(it for it in read_cases(e, out) if it[0] == 1)
    origin = trees[0]
    start = e.score(origin)
    check((row["box"], row["piece"], start) == ("42", "1", 630), "unmatched start")
    first, _, _ = scan.scan(origin, req, ban, start+rise)
    menu, panel, witnesses = literal(origin), [], []
    original = set(nodes(origin))

    def changes(t):
        if t not in original:
            menu.add(t.rule)
            changes(t.left)
            changes(t.right)

    for threshold in range(start, start+rise+1):
        for act in first:
            if act[0] == threshold:
                t = e.move(origin, act[1:])
                check(e.score(t) == threshold, "contact price mismatch")
                changes(t)
        count, size, peak, raw, pairs, tree, ties = price(e, menu)
        score = "-"
        if tree:
            score = e.score(tree)
            rights = proper(tree)
            check(req <= rights and not rights & ban and score <= start, "invalid optimum")
            witnesses.append((threshold, score, tree.key.hex(), tags(rights)))
        panel.append((threshold, sum(a[0] <= threshold for a in first), len(menu), count,
                      size, peak, raw, pairs, score, ties or "-"))
        print(*panel[-1], flush=True)
        table(out/"d10-conditioned-hull.tsv", "ceiling contacts rules count classes peak profiles pairs minimum ties", panel)
        table(out/"hull-trees.tsv", "ceiling score key clades", witnesses)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--rise", type=int, default=5)
    args = cli.parse_args()
    run(args.source, args.out, args.rise)
