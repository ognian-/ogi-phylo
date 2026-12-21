"""Verify compact optima, nested counts, exact swaps and rank witnesses.

python3 -B tests/topology_family/a15_exchange.py LARCH3 NEW_WORK_DIR [--archive RESULTS_ROOT --a14 A14_REPLAY]
"""

import argparse
import csv
import json
import random
from collections import Counter, defaultdict
from functools import cache
from hashlib import sha256
from itertools import product
from math import prod
from pathlib import Path

from a14_exchange import records, run
from independent import sankoff
from optimal import DNA, check, clades, trees
from refinements import Panel
from strassen_founders import productions
from strassen_windows import paths


def compare(out, baseline):
    report = json.loads((out / "RESULT.json").read_text())
    target = json.loads((baseline / "RESULT.json").read_text())
    for k in target.keys() - {"schema", "exterior_pairs"}:
        check(report[k] == target[k], f"changed {k}")
    check(report["exterior_pairs"] == 0 and not report["global_coverage"], "wrong scope")
    for name in (["states", "rules", "locality"] if report["locality"] else ["states", "rules"]):
        check((out / f"{name}.tsv").read_bytes() == (baseline / f"{name}.tsv").read_bytes(),
              f"changed {name}")
    return report


def nested(out, baseline):
    table = {int(r["clade"], 16): r for r in records(baseline / "exchange.tsv")}
    states = records(out / "states.tsv")
    masks = [int(s["clade"], 16) for s in states]
    rules = defaultdict(list)
    for r in records(out / "rules.tsv"):
        rules[int(r["state"])].append((int(r["left"]), int(r["right"])))

    # Recreate the local polynomial at each boundary independently of
    # inside counts, terminating the recursion at all lower common cuts.
    @cache
    def terms(i):
        if masks[i].bit_count() == 1:
            return Counter({(): 1})
        result = Counter()
        for a, b in rules[i]:
            for (p, x), (q, y) in product(branch(a).items(), branch(b).items()):
                result[tuple(sorted(p + q))] += x * y
        return result

    def branch(i):
        return {(i,): 1} if masks[i] in table else terms(i)

    actual = defaultdict(Counter)
    weights, components = Counter(), Counter()
    for r in records(out / "messages.tsv"):
        state = int(r["state"])
        check(masks[state] == int(r["clade"], 16), "unknown destination")
        ids = tuple(map(int, r["child_states"].split(","))) if r["child_states"] else ()
        coeff = int(r["local_choices"])
        check(ids not in actual[state] and all(i < state for i in ids), "redundant or unordered message")
        actual[state][ids] = coeff
        weight = coeff * prod(weights[i] for i in ids)
        part = coeff * prod(components[i] for i in ids if table[masks[i]]["exchangeable"] == "0")
        check(weight == int(r["weighted_trees"]) and part == int(r["component_choices"]), "wrong weights")
        weights[state] += weight
        components[state] += part
    expected = {i: terms(i) for i, mask in enumerate(masks) if mask in table}
    check(expected == actual, "conditional coefficients differ")
    for i, body in expected.items():
        check(weights[i] == int(states[i]["trees"]), "wrong nested count")
        m = masks[i]
        if table[m]["exchangeable"] == "1":
            check(components[i] == int(table[m]["local_optima"]), "wrong exchange product")
    return weights[len(states) - 1]


def rank_decoder(founders, n):
    rules = productions(founders, n)
    counts = {1 << i: 1 for i in range(n)}
    for parent in sorted(rules):
        counts[parent] = sum(counts[x] * counts[y] for x, y in rules[parent])

    def decode(m, rank):
        check(0 <= rank < counts[m], "invalid witness rank")
        if m not in rules:
            return ()
        for x, y in sorted(rules[m]):
            size = counts[x] * counts[y]
            if rank < size:
                i, j = divmod(rank, counts[y])
                return decode(x, i) + decode(y, j) + (m,)
            rank -= size
        raise AssertionError("no split covers rank")

    root = (1 << n) - 1
    return counts[root], lambda r: tuple(sorted(decode(root, r)))


def normalized(rows, field):
    # Aggregate exterior columns with identical prices against every live
    # raw profile, regardless of context IDs or raw outside Fitch masks.
    signatures = defaultdict(dict)
    sizes, weights = {}, {}
    for r in rows:
        mask = int(r["clade"], 16)
        i, j = int(r["inside"]), int(r[field])
        check(i not in signatures[mask, j], "duplicated swap")
        signatures[mask, j][i] = int(r["excess"])
        check(sizes.setdefault((mask, i), int(r["inside_count"])) == int(r["inside_count"]) and
              weights.setdefault((mask, j), int(r["outside_count"])) == int(r["outside_count"]),
              "inconsistent swap multiplicities")
    grouped = Counter()
    for (m, j), entries in signatures.items():
        grouped[m, tuple(sorted(entries.items()))] += weights[m, j]
    return sizes, grouped


def audit(out, baseline, founders, n, columns):
    report = compare(out, baseline)
    check(int(report["optimal_trees"]) == nested(out, baseline), "wrong root count")
    legal, decode = rank_decoder(founders, n)
    check(legal == int(report["trees"]), "wrong number of ranks")
    failed = {int(r["clade"], 16) for r in records(baseline / "exchange.tsv") if r["exchangeable"] == "0"}
    rows = records(out / "swaps.tsv")
    coupled = [r for r in rows if int(r["clade"], 16) in failed]
    check(normalized(coupled, "context") == normalized(records(baseline / "interfaces.tsv"), "outside"),
          "A14 full costs and compact swaps differ")
    def key(r):
        return int(r["clade"], 16), int(r["inside"]), int(r["context"])

    cases = {key(r): int(r["excess"]) for r in coupled}
    expected = defaultdict(Counter)
    for r in rows:
        m, _, _ = key(r)
        check(int(r["trees"]) == int(r["inside_count"]) * int(r["outside_count"]), "wrong cell count")
        expected[m][int(r["excess"])] += int(r["trees"])
    common = frozenset.intersection(*founders) | {(1 << n) - 1}
    check(set(expected) == common and all(v[0] == int(report["optimal_trees"]) for v in expected.values()),
          "wrong swap count")
    # Verify that witness ranks actually assemble one common exterior per
    # column and one common inside subtree per row. Price the full named
    # trees by four-state Sankoff, including all score-raising exchanges.
    by_score, inside, outside = defaultdict(set), {}, {}
    for r in records(out / "witnesses.tsv"):
        m, i, j = key(r)
        excess = int(r["excess"])
        check(cases.pop((m, i, j)) == excess, "witness price mismatch")
        t = decode(int(r["tree_rank"]))
        local = frozenset(x for x in t if x & m == x)
        rest = frozenset(t) - local
        check(m in local and inside.setdefault((m, i), local) == local and
              outside.setdefault((m, j), rest) == rest, "incoherent swap witnesses")
        by_score[report["score"] + excess].add(t)
    check(not cases, "missing swap example")
    for score, keys in by_score.items():
        sankoff(n, columns, common, sorted(keys), score)
    return report, expected, decode


def tiny(binary, root):
    rng = random.Random(301415)
    stats = Counter()
    for i in range(60):
        # Four-way blocks provide independent subtrees and both adjacent
        # and nested boundaries. All terminals remain distinct even at ties.
        n = 2 + i if i < 5 else [6, 8, 10][i % 3]
        width = 1 if i % 2 else 4
        letters = DNA[:2] if i % 3 else DNA
        rows = ["".join(rng.choices(letters, k=width)) for _ in range(n)]
        panel = Panel("A" * width, ["A" * width] * min(n, 6) if i < 5 else rows[:6])
        panel.names = [f"tip_{j:02d}" for j in range(n)]
        if i >= 5:
            panel.rows = rows
        columns = [bytes(1 << DNA.index(x) for x in col) for col in zip(panel.ref, *panel.rows, strict=True)]

        def draw(start, count):
            def shift(t):
                return t + start if isinstance(t, int) else tuple(map(shift, t))
            return shift(rng.choice(trees(count)))

        def founder():
            if n == 10:
                return (draw(0, 3), draw(3, 3)), draw(6, 4)
            if n == 8:
                return draw(0, 4), draw(4, 4)
            return draw(0, n)

        shapes = [founder() for _ in range(8 if i >= 5 else 1 + i)]
        sources = []
        for j, t in enumerate(shapes):
            path = root / f"case-{i}-{j}.pb"
            path.write_bytes(panel.witness(tree=t, stem=bool(j % 2))[0])
            sources.append(path)
        baseline, out = root / f"raw-{i}", root / f"compact-{i}"
        run(binary, sources, baseline)
        run(binary, sources, out, extra=["--compact"])
        run(binary, sources, out, extra=["--compact"], verify=True)
        members = [frozenset(clades(t)[1][:-1]) for t in shapes]
        report, expected, decode = audit(out, baseline, members, n, columns)

        # Literal Cartesian products of *all* optimal interiors and
        # exteriors, priced on complete trees from independently decoded ranks.
        @cache
        def penalty(a, b):
            return tuple(min(x + y + int(state != base) for base, (x, y) in enumerate(zip(a, b)))
                         for state in range(4))

        def score(t):
            total = 0
            for col in columns:
                nodes = {1 << m: tuple(int(1 << b != col[m + 1]) for b in range(4)) for m in range(n)}
                for c in t:
                    a, b = [m for m in nodes if m & c]
                    nodes[c] = penalty(nodes.pop(a), nodes.pop(b))
                total += nodes[t[-1]][0]  # the small-case reference is all A
            return total

        keys = [decode(j) for j in range(int(report["trees"]))]
        prices = {frozenset(t): score(t) for t in keys}
        optimum = min(prices.values())
        winners = {k for k, v in prices.items() if v == optimum}
        check(optimum == report["score"] and len(winners) == int(report["optimal_trees"]) and
              len(prices) == len(keys), "wrong tiny optimum or rank collision")
        for m, hist in expected.items():
            left = {frozenset(x for x in key if x & m == x) for key in winners}
            right = {frozenset(x for x in key if x & m != x) for key in winners}
            actual = Counter(prices[x | y] - optimum for x, y in product(left, right))
            check(actual == hist, "literal swap prices differ")
            stats["swaps"] += sum(actual.values())
            stats["failures"] += len(actual) > 1
        stats.update(cases=1, trees=len(keys), mismatch_cells=report["mismatch_cells"])
        if i == 7:
            for name in ("messages", "swaps", "witnesses"):
                file = out / f"{name}.tsv"
                data = file.read_bytes()
                file.write_bytes(data + b"0\n")
                run(binary, sources, out, verify=True, extra=["--compact"], status=2)
                file.write_bytes(data)
            run(binary, sources, out, verify=True, status=2)
    check(stats["failures"] > 0, "tiny panel did not test a failed exchange")
    print(dict(stats))


def historical(binary, archive, baseline, root):
    folder = archive / "atg-horizons.MyeWrJQf"
    ledger = (folder / "signal/anchors.json").read_bytes()
    check(sha256(ledger).hexdigest() == "3b5403f8d5cdf3deb5952cd2f3f8f7cfae2c9ad31653a46e8cdade953749662e",
          "changed founder ledger")
    sources = [folder / r["witness"] for r in json.loads(ledger) if r["score"] == 629]
    _, members, columns, n = paths(archive)
    metrics = []
    for mode in ("grammar", "locality"):
        for compact in (False, True):
            out = root / (mode + ("-compact" if compact else "-full"))
            extra = ["--compact"] if compact else []
            for verify in (False, True):
                info = run(binary, sources, out, verify=verify, locality=mode == "locality", extra=extra)
                metrics.append([mode, "compact" if compact else "full", info["operation"], info["work"],
                                info["peak_bytes"], info["elapsed_ns"], sum(p.stat().st_size for p in out.iterdir())])
            original = baseline / "exchange" / mode
            if compact:
                report, hist, _ = audit(out, original, members, n, columns)
                print(mode, report["messages"], "messages,", report["mismatch_cells"], "mismatch cells")
                for m, h in sorted(hist.items()):
                    if len(h) > 1:
                        print("swap histogram", m.bit_count(), sorted(h.items()))
            else:
                for file in original.iterdir():
                    check((out / file.name).read_bytes() == file.read_bytes(), "changed A14 baseline")
    reverse = root / "reverse"
    run(binary, sources[::-1], reverse, extra=["--compact"])
    for file in reverse.glob("*.tsv"):
        check(file.read_bytes() == (root / "locality-compact" / file.name).read_bytes(),
              "input order changed the compact tables")
    for option, value in (("--work", metrics[-2][3] - 1), ("--memory-mib", 1), ("--max-limbs", 1)):
        run(binary, sources, root / "limited", extra=["--compact", option, str(value)], status=3)
    with (root / "benchmark.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["mode", "chart", "operation", "work", "peak_bytes", "elapsed_ns", "artifact_bytes"])
        writer.writerows(metrics)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--a14", type=Path)
    args = parser.parse_args()
    if bool(args.archive) != bool(args.a14):
        parser.error("supply --archive and --a14 together")
    args.out.mkdir()
    tiny(args.binary, args.out)
    if args.archive:
        historical(args.binary, args.archive, args.a14, args.out)


if __name__ == "__main__":
    main()
