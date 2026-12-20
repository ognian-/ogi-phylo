#!/usr/bin/env python3
"""Find all optimal trees within an independently supplied clade hierarchy.

Use python3 -B tests/topology_family/independent.py WITNESS.pb PLAN_DIR [DAG.json].
The caller must separately justify that the plan covers all global minimizers.
The optional DAG is opened only after the oracle finishes its own search.
This research check expands every winner and uses exponential subset tables.
"""

import argparse
import hashlib
import json
import sys
from collections import Counter
from itertools import product
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "topology_certify"))
import replay
from optimal import check, expand


def dataset(witness, directory):
    report = json.loads((directory / "RESULT.json").read_text())
    check(report["complete"] is True, "incomplete plan")
    graph = replay.native(witness)
    obs, _, _, score, _ = replay.parse_tree(graph, literal=True)
    identity = replay.bound["reference_and_observations_pin"](obs, graph.reference, graph.reference_id)
    check(identity == (report["reference_sha256"], report["observations_sha256"]), "foreign observations")
    names = [name.decode() for name in sorted(obs)]
    check(names == report["mask_order"] and score == report["upper"], "unexpected ranks or upper")
    check(len(names) == report["leaves"] and len(graph.reference) == report["sites"], "wrong input sizes")
    columns = [bytearray([1 << b"ACGT".index(letter)]) * (len(obs) + 1) for letter in graph.reference.upper()]
    for i, leaf in enumerate(sorted(obs), 1):
        for pos, mask in obs[leaf]:
            columns[pos - 1][i] = mask
    masks = []
    for i, line in enumerate((directory / "hierarchy.tsv").read_text().splitlines()):
        index, mask = line.split()
        check(int(index) == i, "unordered regions")
        masks.append(int(mask, 16))
    check(len(masks) == report["forced_clades"] + 1, "wrong region count")
    return names, columns, masks, score, identity


def hierarchy(n, masks):
    full = (1 << n) - 1
    check(masks and masks[-1] == full and len(masks) == len(set(masks)), "invalid hierarchy")
    free = {1 << i for i in range(n)}
    nodes = {}
    for mask in sorted(masks, key=int.bit_count):
        parts = sorted(x for x in free if x & mask)
        check(len(parts) >= 2 and sum(parts) == mask, "crossing or invalid region")
        nodes[mask] = parts
        free.difference_update(parts)
        free.add(mask)
    check(free == {full}, "incomplete hierarchy")
    return nodes


def solve(n, columns, masks, upper, *, all_sites=False):
    children = hierarchy(n, masks)
    whole = masks[-1]
    # Keep one nibble per live original coordinate. Even duplicate columns
    # retain their own DNA labels throughout every subtree. When at most one
    # base repeats, using it everywhere inside attains the distinct-base floor
    # on any tree, including the edge to the UA.
    constant = 0
    informative = []
    for col in columns:
        counts = Counter(col)
        if not all_sites and sum(v > 1 for v in counts.values()) < 2:
            constant += len(counts) - 1
        else:
            informative.append(col)
    rows = [sum(col[i] << (4 * j) for j, col in enumerate(informative)) for i in range(n + 1)]
    reference, *tips = rows
    limit = upper - constant
    ones = ((1 << (4 * len(informative))) - 1) // 15
    # The high bit of z | ((z & low) + low) flags nonempty nibbles.
    # Low three bits plus 7 never carry to the next coordinate.
    high, low = ones * 8, ones * 7
    palettes = [[(s, ones * s) for s in range(1, 16) if s.bit_count() == k] for k in range(1, 5)]

    # Independent exterior relaxation for one joining edge per branch.
    # A branch with optimal incoming states S pays its minimum plus one
    # iff the incident state is outside S. Attach an edge for each such
    # mismatch. The resulting connected tree visits a palette P hitting all
    # the S sets and pays at least |P|-1. Union all minimum palettes at each
    # site. If the candidate misses that union, it needs at least one more
    # change. Different sites here may choose different refinements.
    def exterior(branches):
        total = sum(x for x, _ in branches)
        need = high
        allowed = 0
        for layer in palettes:
            matched = 0
            for s, broadcast in layer:
                good = need
                for _, profile in branches:
                    z = profile & broadcast
                    good &= z | ((z & low) + low)
                    if not good:
                        break
                matched |= good
                allowed |= (good >> 3) * s
            need ^= matched
            if not need:
                break
            total += need.bit_count()
        return total, allowed

    # Whole-branch exterior messages deliberately optimize each site
    # separately and can ignore topology coupling. They remain lower bounds.
    messages = {1 << j: (0, row) for j, row in enumerate(tips)}
    for mask, parts in children.items():
        messages[mask] = exterior([messages[x] for x in parts])
    outside = {whole: (0, reference)}
    for mask, parts in reversed(children.items()):
        for x in parts:
            if x in children:
                outside[x] = exterior([outside[mask]] + [messages[t] for t in parts if t != x])

    # A record stores a cost and every child pair attaining that cost
    # with this exact unretired profile. Child records survive pruning.
    roots = {1 << j: {row: [0, []]} for j, row in enumerate(tips)}
    joins = entries = 0
    for mask, parts in children.items():
        check(len(parts) <= 20, "too many children for the independent subset oracle")
        end = (1 << len(parts)) - 1
        table = [None] * (end + 1)
        spans = [0] * (end + 1)
        bounds = []
        for j, x in enumerate(parts):
            table[1 << j] = roots[x]
            # A sibling outside the subset must use one of its surviving
            # profiles in any optimum. Give it the joint minimum cost and
            # the union of every available attachment state at every site.
            allowed = 0
            for profile in roots[x]:
                allowed |= profile
            bounds.append((min(rec[0] for rec in roots[x].values()), allowed))

        for subset in range(1, end + 1):
            t = subset & -subset
            spans[subset] = spans[subset ^ t] | parts[t.bit_length() - 1]
            if table[subset] is not None:
                continue
            target = table[subset] = {}
            other_units = [v for i, v in enumerate(bounds) if not (subset >> i & 1)]
            floor, permitted = exterior([outside[mask], *other_units])
            budget = limit - floor
            # Require the numerically larger child on the left. Each
            # unordered split occurs once, after both children are complete.
            a = (subset - 1) & subset
            while a * 2 > subset:
                b = subset ^ a
                right = table[b]
                if right:
                    joins += len(table[a]) * len(right)
                    for left, lrec in table[a].items():
                        for other, rrec in right.items():
                            common = left & other
                            empty = high & ~(common | ((common & low) + low))
                            cost = lrec[0] + rrec[0] + empty.bit_count()
                            if cost > budget:
                                continue
                            profile = common | ((left | other) & ((empty >> 3) * 15))
                            z = profile & permitted
                            if cost + (high & ~(z | ((z & low) + low))).bit_count() > budget:
                                continue
                            record = target.get(profile)
                            if record is None or record[0] > cost:
                                record = target[profile] = [cost, []]
                            if record[0] == cost:
                                record[1].append((spans[a], lrec, spans[b], rrec))
                a = (a - 1) & subset
            entries += len(target)
        roots[mask] = table[end]
        check(roots[mask], "no viable refinement at supplied upper")

    def families(mask, rec):
        if not rec[1]:
            yield ()
        for a, lrec, b, rrec in rec[1]:
            for left, right in product(families(a, lrec), families(b, rrec)):
                yield tuple(sorted((*left, *right, mask)))

    best = upper + 1
    winners = set()
    for profile, rec in roots[whole].items():
        cost = constant + rec[0] + len(informative) - (profile & reference).bit_count()
        if cost < best:
            best, winners = cost, set()
        if cost == best:
            for key in families(whole, rec):
                check(key not in winners and len(key) == n - 1, "duplicate or incomplete topology")
                winners.add(key)
    check(best <= upper and winners, "hierarchy misses feasible score")
    return best, winners, entries, joins


def sankoff(n, columns, masks, winners, minimum):
    """Reconstruct each winning topology and score all original coordinates."""
    # Share computations only across identical physical columns or identical
    # named subtrees. Each message includes the edge to a given parent base.
    literals = Counter(bytes(col) for col in columns)
    unary = [(col[0].bit_length() - 1, weight) for col, weight in literals.items()]
    states = (1, 2, 4, 8)
    messages = [[tuple(int(s != col[j + 1]) for s in states) for col in literals] for j in range(n)]
    seen = {}
    required = set(masks)
    for key in winners:
        check(required.issubset(key), "winner omits a required clade")
        frontier = {1 << j: j for j in range(n)}
        for mask in key:
            parts = [x for x in frontier if x & mask]
            check(len(parts) == 2 and sum(parts) == mask, "invalid binary clade set")
            children = tuple(sorted(frontier.pop(x) for x in parts))
            if children not in seen:
                a, b = children
                result = []
                for left, right in zip(messages[a], messages[b]):
                    raw = [x + y for x, y in zip(left, right)]
                    via_edge = min(raw) + 1
                    result.append(tuple(min(x, via_edge) for x in raw))
                seen[children] = len(messages)
                messages.append(result)
            frontier[mask] = seen[children]
        root = frontier[(1 << n) - 1]
        value = sum(row[ua] * weight for row, (ua, weight) in zip(messages[root], unary))
        check(value == minimum, "winner fails direct four-state Sankoff")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("witness", type=Path)
    parser.add_argument("plan", type=Path)
    parser.add_argument("dag", type=Path, nargs="?")
    parser.add_argument("--all-sites", action="store_true", help="keep even invariant sites in the subset table")
    args = parser.parse_args()
    names, columns, masks, upper, identity = dataset(args.witness, args.plan)
    best, winners, entries, joins = solve(len(names), columns, masks, upper, all_sites=args.all_sites)
    sankoff(len(names), columns, masks, winners, best)
    if args.dag:
        data = json.loads(args.dag.read_text())
        check(identity == (data["reference_sha256"], data["observations_sha256"]), "foreign DAG")
        check(data["complete"] is True and data["represented_trees"] == str(len(winners)), "wrong DAG count")
        check(data["minimum_changes"] == best, "different minimum")
        check(expand(data, names, len(winners)) == winners, "different optimal topology set")
    key = json.dumps(sorted(winners), separators=(",", ":")).encode()
    print(json.dumps(dict(
        leaves=len(names), sites=len(columns), required=len(masks) - 1,
        minimum_changes=best, optimal_trees=len(winners), clade_sets_sha256=hashlib.sha256(key).hexdigest(),
        profiles_excluding_leaves=entries, joins=joins, all_sites_in_chart=args.all_sites,
        sankoff_verified=len(winners), dag_compared=bool(args.dag),
    )))


if __name__ == "__main__":
    main()
