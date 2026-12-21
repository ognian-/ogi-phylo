"""Measure common-witness cycles on archived d10 trajectories, then test missing
endpoint triples on the small seven-tree grammar. No steering outcomes are fit.

python3 -B tests/topology_family/strassen_windows.py RESULTS_ROOT OUT_DIR
"""

import argparse
import json
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from a13_response_junction import Fitch
from campaign import table
from independent import dataset
from optimal import check
from signals import measurements
from strassen_founders import SIGNAL_PIN, chart, productions


def paths(source):
    archive = source / "atg-horizons.MyeWrJQf/signal"
    raw = (archive / "anchors.json").read_bytes()
    entries = json.loads(raw)
    logs = [(archive / "refined" / rec["name"] / "paid.json").read_bytes() for rec in entries]
    check(sha256(raw + b"".join(logs)).hexdigest() == SIGNAL_PIN, "foreign histories")
    plan = source / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
    founder = source / "larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"
    names, columns, _, _, identity = dataset(founder, plan)
    ranks = {name.encode(): i for i, name in enumerate(names)}

    def observe(path, pin, price):
        check(sha256(path.read_bytes()).hexdigest() == pin, "foreign tree")
        score, _, tree, _ = measurements(path, ranks, identity, columns)
        check(score == price, "bad fixed tree score")
        return frozenset(m for m in tree if 1 < m.bit_count() < len(ranks))

    journeys, winners = [], []
    for entry, log in zip(entries, logs, strict=True):
        name = entry["name"]
        rows = json.loads(log)
        tree = observe(archive / (name + ".pb"), rows[0]["input"], rows[0]["before"])
        passed = [(0, tree)]
        for i, step in enumerate(rows):
            check(step["step"] == i and step["name"] == name and
                  (not i or step["input"] == rows[i-1]["witness"]), "mislinked trajectory")
            tree = observe(archive / "refined" / name / f"{i:02d}" / "witness.pb", step["witness"], step["best"])
            check(step["work"] > 0, "missing work")
            passed.append((passed[-1][0] + step["work"], tree))
        journeys.append(passed)
        if rows[-1]["best"] == 629:
            winners.append(tree)
    check(len(journeys) == 10 and len(set(winners)) == len(winners) == 7, "unexpected paths")
    return journeys, winners, columns, len(names)


def labels(trees, keep):
    counts = Counter(x for tree in trees for x in tree)
    return sorted((c for c in counts if keep(counts[c])), key=lambda x: (x.bit_count(), x))


def supports(vertices, trees):
    return [sum(1 << i for i, t in enumerate(trees) if c in t) for c in vertices]


def put(basis, value):
    while value:
        high = value.bit_length()
        if high not in basis:
            basis[high] = value
            return
        value ^= basis[high]


def complexes(tags):
    # Labels and edge coordinates stay fixed over the full history.
    def edge(a, b):
        return 1 << (b * (b-1) // 2 + a)

    n = len(tags)
    graph, simultaneous, flag = {}, {}, {}
    pairs = triangles = missing = 0
    for i, j in combinations(range(n), 2):
        together = tags[i] & tags[j]
        if not together:
            continue
        put(graph, (1 << i) | (1 << j))
        pairs += 1
        for k in range(j+1, n):
            if tags[i] & tags[k] and tags[j] & tags[k]:
                boundary = edge(i, j) | edge(i, k) | edge(j, k)
                put(flag, boundary)
                triangles += 1
                if together & tags[k]:
                    put(simultaneous, boundary)
                else:
                    missing += 1
    cycles = pairs - len(graph)
    return [pairs, triangles, missing, cycles - len(simultaneous), cycles - len(flag),
            len(flag) - len(simultaneous)], simultaneous, flag


def survives(source_flag, target_common):
    combined = target_common.copy()
    for b in source_flag.values():
        put(combined, b)
    return len(combined) - len(target_common)


def windows(journeys):
    before, common, flag = complexes([3, 5, 6])
    check(before[-1] == survives(flag, common) == 1 and
          survives(flag, complexes([11, 13, 14])[1]) == 0, "missing or filled triangle check")
    starts = [path[0][1] for path in journeys]
    for support in (2, 3):
        vertices = labels(starts, lambda x: x == support)
        first = previous = None
        for budget in (0, 2, 4, 6, 8, 11):
            trees = [tree for path in journeys for paid, tree in path if paid <= budget * 10**6]
            row, w, r = complexes(supports(vertices, trees))
            if first is None:
                first = previous = r
            early, prior = survives(first, w), survives(previous, w)
            check(early <= prior <= row[-1], "invalid kernel map")
            yield [support, budget, len(trees), len(vertices), *row, early, prior]
            previous = r


def endpoint_test(trees, columns, n, out):
    # One bit per requested *named* triple. A split is compatible if no
    # requirement strictly below its parent crosses both children.
    vertices = labels(trees, lambda x: 2 <= x < len(trees))
    tags = dict(zip(vertices, supports(vertices, trees), strict=True))
    triples = [(x, y, z) for x, y, z in combinations(vertices, 3)
               if tags[x] & tags[y] and tags[x] & tags[z] and tags[y] & tags[z]
               and not tags[x] & tags[y] & tags[z]]
    count = len(triples)
    full = (1 << count) - 1
    membership = dict.fromkeys(vertices, 0)
    signatures = set()
    for i, t in enumerate(triples):
        signatures.add(tuple(sorted(tags[x] for x in t)))
        for x in t:
            membership[x] |= 1 << i
    check(len(signatures) == 6090, "unexpected signature triples")

    rules = productions(trees, n)
    f = Fitch(columns)
    dp = {m: {(v, 0): full} for m, v in f.leaves.items() if m}
    for parent in sorted(rules):
        dest = dp[parent] = {}
        for a, b in rules[parent]:
            allowed = full
            for m, bits in membership.items():
                if m != parent and m & parent == m and m & a and m & b:
                    allowed &= ~bits
            for (p, left), lset in dp[a].items():
                for (q, right), rset in dp[b].items():
                    queries = allowed & lset & rset
                    if queries:
                        root, extra = f.join(p, q)
                        key = root, left + right + extra
                        dest[key] = dest.get(key, 0) | queries
    prices = {}
    for (state, cost), hits in dp[(1 << n) - 1].items():
        price = cost + f.join(state, f.leaves[0])[1]
        prices[price] = prices.get(price, 0) | hits

    # Check every exception and one regular case against scalar query DP
    # with independent Sankoff scoring of its witnesses.
    def key(t):
        return tuple(sorted(tags[x] for x in t))

    def labels_of(t):
        return ",".join(hex(x) for x in sorted(t, key=tags.get))

    examples = {}
    exceptions = []
    counts = defaultdict(Counter)
    seen = 0
    for price in [*sorted(prices), None]:
        hits = prices.get(price, full) & ~seen
        if not hits:
            continue
        sample = triples[(hits & -hits).bit_length() - 1]
        label = "absent" if price is None else str(price)
        if price == 629:
            for i, t in enumerate(triples):
                if hits >> i & 1:
                    examples.setdefault(key(t), t)
                    counts[key(t)][label] += 1
            test = [sample]
        else:
            test = [t for i, t in enumerate(triples) if hits >> i & 1]
            for t in test:
                counts[key(t)][label] += 1
                exceptions.append([",".join(map(str, key(t))), label, labels_of(t),
                                   labels_of(examples[key(t)]) if key(t) in examples else "-"])
        for t in test:
            scores, _ = chart(rules, columns, n, set(t))
            check(min(scores, default=None) == price, "query check failed")
        yield [len(vertices), len(signatures), count, label, hits.bit_count(), labels_of(sample)]
        seen |= hits
    check(seen == full, "lost a triple")
    table(out / "d10-collisions.tsv", "support grammar_best query same_support_at629", exceptions)
    check(sum(sum(v.values()) for v in counts.values()) == count, "lost a support class")
    print(len(exceptions), "exceptions in", sum(len(v) > 1 for v in counts.values()),
          "mixed classes,", len(counts) - len(examples), "classes with no 629 witness")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    journeys, trees, columns, n = paths(args.source)
    table(args.out / "d10-windows.tsv",
          "initial_support millions observations vertices edges triangles missing common_b1 flag_b1 "
          "kernel from_start from_previous", windows(journeys))
    table(args.out / "d10-closures.tsv",
          "vertices support_triples named_triples grammar_best targets example",
          endpoint_test(trees, columns, n, args.out))


if __name__ == "__main__":
    main()
