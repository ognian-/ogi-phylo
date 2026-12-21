"""One bit per donor subset on the initial d10 and first paid TBR windows.

python3 -B tests/topology_family/a15_temporal_donors.py RESULTS_ROOT OUT [--native LARCH3]
"""
import argparse
import json
from collections import Counter, defaultdict
from pathlib import Path

from a13_response_junction import Fitch
from a14_exchange import run
from campaign import table
from optimal import check
from strassen_exchange import pair
from strassen_founders import chart, productions
from strassen_windows import paths


def prices(trees, f, n):
    """Minimum coherent score for every non-empty subset of the observations."""
    width = 1 << len(trees)
    full = (1 << width) - 1
    bits = [(full // (1 + (1 << (1 << j)))) << (1 << j) for j in range(len(trees))]
    owners = defaultdict(int)
    for i, t in enumerate(trees):
        for choices in productions([t], n).values():
            (split,) = choices
            owners[split] |= 1 << i
    offer = {}
    for mask in set(owners.values()):
        yes = 0
        for i, bit in enumerate(bits):
            if mask >> i & 1:
                yes |= bit
        offer[mask] = yes
    rules = productions(trees, n)
    pending = Counter(v for choices in rules.values() for ab in choices for v in ab)
    dp = {m: {(state, 0): full} for m, state in f.leaves.items() if m}
    joins = 0
    for m in sorted(rules):
        dest = dp[m] = defaultdict(int)
        for a, b in sorted(rules[m]):
            available = offer[owners[a, b]]
            for x, u in dp[a].items():
                permitted = available & u
                if permitted:
                    for y, v in dp[b].items():
                        joins += 1
                        if hit := permitted & v:
                            dest[pair(f, x, y)] |= hit
            for z in a, b:
                pending[z] -= 1
                if not pending[z]:
                    del dp[z]
    root, = dp.values()
    attainable = defaultdict(int)
    for x, seen in root.items():
        attainable[pair(f, x, (f.leaves[0], 0))[1]] |= seen
    result = {}
    seen = 0
    for value, hits in sorted(attainable.items()):
        winners = hits & ~seen
        if winners:
            result[value] = winners
        seen |= hits
    check(seen == full - 1, "wrong subset coverage")
    return result, joins


def experiments(source, out, native):
    journeys, _, columns, n = paths(source)
    raw = json.loads((source / "atg-horizons.MyeWrJQf/signal/anchors.json").read_bytes())
    names = [entry["name"] for entry in raw]
    f = Fitch(columns)
    count = len(journeys)
    common = (1 << count) - 1
    trees = [j[i][1] for i in range(2) for j in journeys]
    work = [j[1][0] for j in journeys]
    prices_by_bits, joins = prices(trees, f, n)
    values = [None] * (1 << len(trees))
    for best, hits in prices_by_bits.items():
        for i, b in enumerate(hits.to_bytes(len(values) // 8, "little")):
            while b:
                low = b & -b
                values[8*i + low.bit_length()-1] = best
                b ^= low
    check(values[0] is None and None not in values[1:], "subset bit mismatch")

    def labels(mask):
        return ",".join(names[i] for i in range(count) if mask >> i & 1) or "-"

    def bill(mask):
        return sum(work[i] for i in range(count) if mask >> (count + i) & 1)

    # Minimal winning support is a monotone disjunction. Every subset here
    # is priced separately, so check both implications over the entire cube.
    best = min(prices_by_bits)
    clauses = [s for s, value in enumerate(values) if value == best and
               all(values[s ^ (1 << i)] != best for i in range(len(trees)) if s >> i & 1)]
    check(all((value == best) == any(s & c == c for c in clauses)
              for s, value in enumerate(values)), "wrong support cover")
    signal = source / "atg-horizons.MyeWrJQf/signal"
    paths_by_bit = [signal / (x + ".pb") for x in names] + [
        signal / "refined" / x / "00/witness.pb" for x in names]
    audit = []
    for i, mask in enumerate(sorted(clauses, key=lambda s: (bill(s), s))):
        sample = [tree for j, tree in enumerate(trees) if mask >> j & 1]
        scores, ops = chart(productions(sample, n), columns, n, set())
        check(min(scores) == best, "Sankoff support check")
        meters = ["-"] * 4
        if native is not None:
            files = [path for j, path in enumerate(paths_by_bit) if mask >> j & 1]
            folder = out / f"native-{i:02d}"
            build = run(native, files, folder, locality=False)
            verify = run(native, files, folder, verify=True, locality=False)
            result = json.loads((folder / "RESULT.json").read_bytes())
            check(result["score"] == best and int(result["optimal_trees"]) == scores[best] and
                  result["inside_joins"] == ops and not result["global_coverage"], "native disagreement")
            meters = [build["work"], verify["work"], build["peak_bytes"], verify["peak_bytes"]]
        audit.append([i, mask.bit_count(), labels(mask), labels(mask >> count), bill(mask),
                      best, ops, scores[best], *meters])
    table(out / "temporal-supports.tsv",
          "id inputs starts first paid_work price joins optima native_work replay_work bytes replay_bytes", audit)

    for mode, panel in [
            ("starts", range(1, common+1)),
            ("paid", range(1 << count, len(values), 1 << count)),
            ("all_starts", range(common, len(values), 1 << count)),
            ("mixed", range(1, len(values)))]:
        best = min(values[s] for s in panel)
        selected = [s for s in panel if values[s] == best]
        pick = min(selected, key=lambda s: (bill(s), s.bit_count(), s))
        target = min(s.bit_count() for s in selected)
        small = [s for s in selected if s.bit_count() == target]
        sample = [tree for i, tree in enumerate(trees) if pick >> i & 1]
        scores, ops = chart(productions(sample, n), columns, n, set())
        check(min(scores) == best, "Sankoff donor check")
        forced = common
        for s in selected:
            forced &= (s | (s >> count))
        yield [mode, joins, len(panel), min(values[1 << i] for i in range(count if mode == "starts" else 2*count)
                                          if mode != "paid" or i >= count),
               best, len(selected), target, len(small), min(bill(s) for s in selected), labels(pick),
               labels(pick >> count), labels(forced), ops, scores[best]]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--native", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    table(args.out / "temporal-donors.tsv",
          "menu full_joins subsets singleton pooled ties fewest_trees ties_at_fewest paid_work starts first "
          "necessary_histories check_joins optima_on_sample", experiments(args.source, args.out, args.native))


if __name__ == "__main__":
    main()
