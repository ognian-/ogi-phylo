"""Exact named recombination inside a finite pool of d10 productions.

A parent response is the full Fitch mask vector. Keep the cheapest
internal cost for that response, summing all tied named multiplicities.
This reduction applies only at the same named clade. Enumerating all
actions does not mean enumerating all possible topologies.
"""

from argparse import ArgumentParser
from collections import defaultdict
from itertools import product
from pathlib import Path

from a15_founder import Experiment, check, nodes, parse, table, tags
from a15_founder_native import read


def literal(tree):
    return {x.mask: (x.left.mask, x.right.mask) for x in nodes(tree) if x.left}


def add(rules, parent, x, y):
    check(x and y and x & y == 0 and parent == x | y, "invalid named split")
    rules[parent].add((min(x, y), max(x, y)))


def chart(e, rules, limit=500000):
    """Min, named optimal count and one witness. Keep structural totals too."""
    work = peak = 0
    all_count = {m: 1 for m in e.tips}
    states = {m: {x.profile: (0, 1, ())} for m, x in e.tips.items()}
    for c in sorted(rules):
        rows = {}
        all_count[c] = 0
        for a, b in sorted(rules[c]):
            check(0 < a < b < c and a & b == 0 and a | b == c, "cyclic or malformed split")
            all_count[c] += all_count[a] * all_count[b]
            width = len(states[a]) * len(states[b])
            if work + width > limit:
                return None, None, None, None, work, peak
            work += width
            for (p, (x, u, tu)), (q, (y, v, tv)) in product(states[a].items(), states[b].items()):
                r, delta = e.fitch.join(p, q)
                price = x + y + delta
                if r not in rows or rows[r][0] > price:
                    rows[r] = (price, u * v, tu + tv + (c,))
                elif rows[r][0] == price:
                    old = rows[r]
                    rows[r] = (price, old[1] + u * v, old[2])
        peak = max(peak, len(rows))
        states[c] = rows
    best, count, tree = float("inf"), 0, None
    for p, (x, u, tu) in states[e.full].items():
        score = x + e.fitch.join(p, e.fitch.leaves[0])[1]
        if score < best:
            best, count, tree = score, u, tu
        elif score == best:
            count += u
    check(count <= all_count[e.full], "winner overcount")
    return best, count, frozenset(tree[:-1]), all_count[e.full], work, peak


def expand(base, proposals):
    rules = defaultdict(set)
    for c, (a, b) in base.items():
        add(rules, c, a, b)
    for row in proposals:
        # Each original NNI contributes only the new pair and its
        # replacement parent. Everything else already belongs to base.
        a, b, p = (int(row[k], 16) for k in ("cut", "graft", "parent"))
        add(rules, a | b, a, b)
        add(rules, p, a | b, p ^ (a | b))
    return rules


def main(source, out):
    e = Experiment(source)
    rows = read(out / "starts.tsv")
    verify = defaultdict(set)
    ledger = []
    samples = []

    def pool(name, groups, limit=500000):
        rules = defaultdict(set)
        for group in groups:
            for c, splits in group.items():
                rules[c].update(splits)
        best, count, tree, total, work, peak = chart(e, rules, limit)
        ledger.append([name, len(rules), sum(map(len, rules.values())), work, peak, best, count, total])
        if tree is not None:
            verify[best].add(tree)
            samples.append([name, tags(tree)])
        print(name, best, work, flush=True)
        return best

    local = []
    for r in rows:
        t = e.read(parse(r["clades"]))
        s = r["start"]
        options = read(out / "menus" / (s + ".tsv"))
        check(len(options) == 590, "missing NNI")
        base = literal(t)
        local.append((r, base, options))
    for label, selector in (("original", lambda x: False),
                            ("neutral", lambda x: x["score"] == "629"),
                            ("all", lambda x: True)):
        best = pool("seven-" + label, [expand(base, [x for x in options if selector(x)])
                                       for r, base, options in local if r["radius"] == "anchor"])
        check(best == 629, "unexpected optimum for anchor grammar")
    check(ledger[0][-2] == 2756148702220415328583680000, "seven founder regression")
    pool("all-starts", [expand(base, []) for r, base, _ in local])
    pool("all-starts-NNI", [expand(base, options) for r, base, options in local], 2000000)
    for r, base, options in local:
        # Keep compositional probes even on a plateau. Never prune the all arm.
        for mode, choices in (("nonimproving", [x for x in options if x["score"] >= r["score"]]),
                              ("full", options)):
            pool(r["start"] + "-" + mode, [expand(base, choices)])
    e.verify(verify)
    table(out / "grammar.tsv", "panel parents splits joins peak best optimum trees", ledger)
    table(out / "grammar-witness.tsv", "panel clades", samples)
    table(out / "grammar-cost.tsv", "type count", sorted(e.work.items()))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("out", type=Path)
    args = p.parse_args()
    main(args.source, args.out)
