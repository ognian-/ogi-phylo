"""Find compulsory first-step splits by tracing every accepted A14 grammar rule.

python3 -B tests/topology_family/a15_temporal_rights.py RESULTS_ROOT OUT [--founders FOUNDER_DIR]
Run after a15_temporal_donors.py --native LARCH3.
"""
import argparse
import json
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path

from a13_response_junction import Fitch
from a15_temporal_witness import rows
from campaign import table
from independent import replay
from optimal import check
from strassen_founders import productions
from strassen_windows import paths


def frequencies(folder, n, expected):
    nodes = rows(folder / "states.tsv")
    clade = {int(r["state"]): int(r["clade"], 16) for r in nodes}
    count = {int(r["state"]): int(r["trees"]) for r in nodes}
    root, = [v for v in clade if clade[v] == (1 << n) - 1]
    check(count[root] == expected, "wrong sample size")
    rules = defaultdict(list)
    for r in rows(folder / "rules.tsv"):
        v, a, b = map(int, (r["state"], r["left"], r["right"]))
        check(a < v and b < v and clade[a] ^ clade[b] == clade[v] and not clade[a] & clade[b],
              "bad split")
        rules[v].append((a, b))
    outside = Counter({root: 1})
    hits = Counter()
    for v in sorted(clade, reverse=True):
        check(outside[v] > 0, "unreachable state")
        if clade[v].bit_count() == 1:
            check(count[v] == 1 and not rules[v] and outside[v] == expected, "wrong terminal count")
            continue
        check(count[v] == sum(count[a] * count[b] for a, b in rules[v]), "wrong state count")
        for a, b in rules[v]:
            hits[clade[a], clade[b]] += outside[v] * count[a] * count[b]
            outside[a] += outside[v] * count[b]
            outside[b] += outside[v] * count[a]
    check(sum(hits.values()) == (n - 1)*expected and max(hits.values()) <= expected, "lost split counts")
    return hits


def split_counts(journeys, n, columns, tested, price):
    """Count all optima in the full 20-source pool by joint split indicators."""
    f = Fitch(columns)
    rules = productions([t for j in journeys for _, t in j[:2]], n)
    dp = {m: {(state, 0, 0): 1} for m, state in f.leaves.items() if m}
    shapes = dict.fromkeys(dp, 1)
    for m in sorted(rules):
        dest = dp[m] = Counter()
        shapes[m] = 0
        for a, b in rules[m]:
            shapes[m] += shapes[a] * shapes[b]
            flag = tested.get((a, b), 0)
            for (p, x, u), left in dp[a].items():
                for (q, y, v), right in dp[b].items():
                    r, cost = f.join(p, q)
                    dest[r, x+y+cost, u | v | flag] += left * right
        check(sum(dest.values()) == shapes[m], "wrong structural tally")
    counts, floors = Counter(), {}
    for (profile, cost, bits), total in dp[(1 << n) - 1].items():
        value = cost + f.join(profile, f.leaves[0])[1]
        check(value >= price, "missed pooled tree")
        floors[bits] = min(floors.get(bits, value), value)
        if value == price:
            counts[bits] += total
    check(counts, "no pooled optimum")
    return [[mask, counts[mask], sum(counts.values()), shapes[(1 << n) - 1], floors.get(mask, "-")]
            for mask in range(1 << len(tested))]


def transfer(founders, n, candidates):
    first, second = [split for split, bit in candidates.items() if bit in (2, 4)]
    parent = sum(first)
    check(sum(second) == parent, "different parent contacts")

    def classify(cuts):
        table = productions([cuts], n)
        codes = sum(candidates.get(s, 0) for rules in table.values() for s in rules)
        return int(parent in table), codes

    old = {r["start"]: r for r in rows(founders / "starts.tsv")}
    direct = rows(founders / "direct.tsv")
    check(len(old) == len(direct) == 105, "lost starts")
    for r in direct:
        initial = old[r["start"]]
        t = frozenset(int(c, 16) for c in initial["clades"].split(","))
        path = founders / "direct" / r["start"] / "witness.pb"
        check(sha256(path.read_bytes()).hexdigest() == r["witness"], "changed witness")
        g = replay.native(path)
        obs, children, root, score, _ = replay.parse_tree(g, literal=True)
        check(score == int(r["after"]) and len(obs) == n, "wrong ledger score")
        ranks = {k: 1 << i for i, k in enumerate(sorted(obs))}
        order = [root]
        clades = {}
        for v in order:
            order.extend(children[v])
        for v in reversed(order[1:]):
            clades[v] = sum(clades[c] for c in children[v]) if children[v] else ranks[g.names[v]]
        u = frozenset(m for m in clades.values() if 1 < m.bit_count() < n)
        yield [r["start"], initial["radius"], r["before"], *classify(t), score, *classify(u)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--founders", type=Path)
    args = parser.parse_args()
    journeys, _, columns, n = paths(args.source)
    anchors = json.loads((args.source / "atg-horizons.MyeWrJQf/signal/anchors.json").read_bytes())
    original, paid = defaultdict(set), defaultdict(set)
    for row, steps in zip(anchors, journeys, strict=True):
        for i, index in enumerate((original, paid)):
            for rules in productions([steps[i][1]], n).values():
                split, = rules
                index[split].add(row["name"])
    lookup = defaultdict(dict)
    samples = rows(args.out / "temporal-supports.tsv")
    for row in samples:
        ident = int(row["id"])
        hits = frequencies(args.out / f"native-{ident:02d}", n, int(row["optima"]))
        for split, multiplicity in hits.items():
            src = original.get(split, set()) & set(row["starts"].split(","))
            dst = paid.get(split, set()) & set(row["first"].split(","))
            check(src or dst, "split absent from selected donors")
            if split not in original:
                lookup[split][ident] = multiplicity
    records, shared = [], {}
    for split, counts in sorted(lookup.items()):
        required = [r["id"] for r in samples if counts.get(int(r["id"])) == int(r["optima"])]
        if len(paid[split]) > 1:
            shared[split] = 1 << len(shared)
        records.append([shared.get(split, 0), *(hex(v) for v in split), ",".join(sorted(paid[split])), len(counts),
                        len(required), ",".join(required) or "-"])
    table(args.out / "temporal-rights.tsv",
          "bit left right first_donors present mandatory supports", records)
    check(len(shared) == 3, "new shared rights")
    if args.founders:
        table(args.out / "temporal-contact.tsv",
              "start radius before start_parent start_bits after end_parent end_bits",
              transfer(args.founders, n, shared))
    table(args.out / "temporal-faces.tsv", "mask count optimal total best",
          split_counts(journeys, n, columns, shared, int(samples[0]["price"])))


if __name__ == "__main__":
    main()
