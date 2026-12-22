"""Recompute both distances, lift named swaps, audit delayed gaps, score predeclared sibling picks.
Arguments are WORK ARCHIVE_ROOT [panels]. All frames are checked separately.
"""
import csv
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path
import sys

from a15_founder import Experiment, proper


def table(path, heading):
    stream = path.open("w")
    print(*heading.split(), sep="\t", file=stream)
    return stream


def row(stream, *values):
    print(*values, sep="\t", file=stream, flush=True)


def charges(e, tree):
    counts = Counter()

    def add(mask):
        while mask:
            bit = mask & -mask
            counts[len(e.columns) - (bit.bit_length() - 1) // 4] += 1
            mask -= bit

    def visit(t):
        if t.left is not None:
            visit(t.left)
            visit(t.right)
            add(e.fitch.empty(t.left.profile & t.right.profile))

    visit(tree)
    add(e.fitch.empty(tree.profile & e.fitch.leaves[0]))
    assert sum(counts.values()) == e.score(tree)
    return counts


def audit_panel(e, work, name, prior, outputs):
    aggregate, physical, candidates, tracking, unique = outputs
    print(name, flush=True)
    folder = work / name
    masks, inside, bodies, groups = [], [], [], {}
    with (folder / "classes.tsv").open("rb") as stream:
        assert next(stream) == b"state\tmask\tnamed_count\tchildren\n"
        for i, line in enumerate(stream):
            serial, mask, value, body = line.rstrip().split(b"\t")
            m = int(mask, 16)
            assert int(serial) == i and (not i or m >= masks[-1])
            masks.append(m)
            inside.append(int(value))
            bodies.append(body)
            groups.setdefault(m, []).append(i)
    root = len(masks) - 1
    assert masks[root] == e.full and groups[e.full] == [root]
    parents = {i: {} for group in groups.values() if len(group) > 1 for i in group}
    depth = [root + 1] * (root + 1)
    finish = [None] * (root + 1)
    ways = [0] * (root + 1)
    depth[root], ways[root] = 0, 1
    traces = defaultdict(list)
    with (folder / "separators.tsv").open() as stream:
        for record in csv.DictReader(stream, delimiter="\t"):
            key = int(record["left"]), int(record["right"]), record["mode"]
            traces[key].append([int(k) if k != "-" else None for k in list(record.values())[3:]])

    @lru_cache(None)
    def build(i):
        if bodies[i] == b"-":
            return e.tips[masks[i]]
        a, b = map(int, bodies[i].split(b",", 1)[0].split(b"/"))
        t = e.join(build(a), build(b))
        assert t.mask == masks[i]
        return t

    def advance(a, b):
        if a is None or b is None:
            return None
        token = f"{min(a, b)}/{max(a, b)}".encode()
        return next((i for i in groups.get(masks[a] | masks[b], ())
                     if token in bodies[i].split(b",")), None)

    @lru_cache(None)
    def state(t):
        if not t.left:
            return groups[t.mask][0]
        return advance(state(t.left), state(t.right))

    # Transport exactly the named objects across panels, without trusting IDs.
    for source, examples in prior.items():
        for a, b, good, bad, siblings in examples:
            left, right = state(good), state(bad)
            start = left, right
            reject = 0
            shared_siblings = 0
            for j, t in enumerate(siblings, 1):
                sibling = state(t)
                shared_siblings += sibling is not None
                left, right = advance(left, sibling), advance(right, sibling)
                if right is None and not reject:
                    reject = j
            row(tracking, source, name, a, b, *start, len(siblings), shared_siblings, reject,
                int(left == root), int(right == root))
    distances = {}
    grades = defaultdict(Counter)
    count_actions = 0
    pair_count = 0
    for m, group in reversed(groups.items()):
        for a, b in combinations(group, 2):
            pair_count += 1
            # Selection reads only the union menu and the canonical physical
            # representatives. Distances and acceptance are revealed below.
            choices = parents[a].keys() | parents[b].keys()
            gaps = {s: abs(e.join(build(a), build(s)).cost - e.join(build(b), build(s)).cost)
                    for s in choices}
            picks = dict(price=max(choices, key=lambda s: (gaps[s], inside[s], -s)),
                         size=max(choices, key=lambda s: (inside[s], -s)),
                         rare=max(choices, key=lambda s: (gaps[s], -inside[s], -s)),
                         rare_size=min(choices, key=lambda s: (inside[s], s)),
                         plain=max(choices, key=lambda s: (gaps[s], -s)))
            count_actions += len(choices)
            outcomes = {}
            for s in choices:
                p, q = parents[a].get(s), parents[b].get(s)
                if p == q:
                    continue
                if p is None or q is None:
                    r = p if q is None else q
                    distances_s = ((1, inside[s]), (depth[r] + 1, inside[s] * ways[r]))
                else:
                    distances_s = tuple((d + 1, count * inside[s])
                                        for d, _, count in distances[min(p, q), max(p, q)])
                outcomes[s] = distances_s
            both = []
            for t in (0, 1):
                d, sib = min((v[t][0], s) for s, v in outcomes.items())
                both.append((d, sib, sum(v[t][1] for v in outcomes.values() if v[t][0] == d)))
            distances[a, b] = both
            best = {s for s, v in outcomes.items() if v[1][0] == both[1][0]}
            assert len(best) > 0
            for mode, pick in picks.items():
                grades[mode]["success"] += pick in outcomes
                grades[mode]["short"] += pick in best
            grades["uniform"]["success"] += len(outcomes) / len(choices)
            grades["uniform"]["short"] += len(best) / len(choices)
            row(candidates, name, a, b, f"{m:x}", inside[a], inside[b], len(choices), len(outcomes),
                len(best), max(gaps.values()), *picks.values(), *(int(s in outcomes) for s in picks.values()),
                *(int(s in best) for s in picks.values()), both[0][0], both[0][2], both[1][0], both[1][2])
        for p in group:
            assert depth[p] <= root
            if bodies[p] == b"-":
                continue
            for token in bodies[p].split(b","):
                x, y = map(int, token.split(b"/"))
                for c, s in ((x, y), (y, x)):
                    if depth[c] > depth[p] + 1:
                        depth[c] = depth[p] + 1
                        finish[c] = s
                        ways[c] = 0
                    if depth[c] == depth[p] + 1:
                        ways[c] += ways[p] * inside[s]
                    if c in parents:
                        assert s not in parents[c]
                        parents[c][s] = p

    assert len(traces) == 2 * pair_count
    samples = defaultdict(set)
    examples = []
    late = 0
    for a, b in sorted(distances):
        for t, mode in enumerate(("prefix", "complete")):
            trace = traces[a, b, mode]
            x, y = a, b
            trees = [build(x), build(y)]
            start = trees[:]
            siblings = []
            path = []
            first = None
            for i, (step, sibling, p, q, va, vb) in enumerate(trace):
                assert step == i
                if i and sibling is not None:
                    if x is None or y is None:
                        assert mode == "complete" and sibling == finish[y if x is None else x]
                    else:
                        assert sibling == distances[min(x, y), max(x, y)][t][1]
                    x, y = advance(x, sibling), advance(y, sibling)
                    if first is None and (x is None or y is None):
                        first = i
                    siblings.append(build(sibling))
                    trees = [e.join(tree, siblings[-1]) for tree in trees]
                assert (x, y) == (p, q)
                if i and sibling is None:
                    assert t and i == len(trace) - 1
                    assert [e.score(tree) for tree in trees] == [va, vb]
                else:
                    assert [tree.cost for tree in trees] == [va, vb]
                    path.append(vb - va)
            assert len(siblings) == distances[a, b][t][0]
            assert (x is None) != (y is None) and first
            if not t:
                continue
            u, v = a, b
            if x is None:
                trees.reverse()
                start.reverse()
                u, v = b, a
                path = [-d for d in path]
            scores = [e.score(tree) for tree in trees]
            assert scores[0] == 629
            for score, tree in zip(scores, trees):
                samples[score].add(proper(tree))
            good, bad = map(lambda z: charges(e, z), trees)
            deltas = [(i, bad[i] - good[i]) for i in sorted(good.keys() | bad.keys()) if good[i] != bad[i]]
            assert sum(d for i, d in deltas) == scores[1] - scores[0]
            first_gap = next((j for j, diff in enumerate(path) if diff), len(path))
            late += first < first_gap
            entry = [u, v, distances[a, b][0][0], len(siblings), *scores,
                     *(z.key.hex() for z in trees), ",".join(map(str, path)),
                     ",".join(f"{i}/{d:+}" for i, d in deltas)]
            row(physical, name, *entry, first, first_gap)
            if name == "M":
                row(unique, *entry)
            examples.append((u, v, *start, siblings))
    e.verify(samples)
    for mode, grade in grades.items():
        row(aggregate, name, pair_count, count_actions, late, sum(map(len, samples.values())), mode,
            grade["success"], grade["short"])
    build.cache_clear()
    state.cache_clear()
    return examples


def main():
    work, root = map(Path, sys.argv[1:3])
    e = Experiment(root)
    fields = ("accepted rejected prefix completion accepted_score rejected_score accepted_hash rejected_hash "
              "subtree_gaps column_deltas")
    outputs = [table(work / "selection.tsv", "panel pairs choices delayed trees rule hits shortest"),
               table(work / "physical.tsv", "panel " + fields + " rejected_at first_gap"),
               table(work / "actions.tsv", "panel a b span inside_a inside_b choices useful shortest max_gap "
                     "price size rare rare_size plain hit_price hit_size hit_rare hit_rare_size hit_plain "
                     "best_price best_size best_rare best_rare_size best_plain prefix "
                     "prefix_ways complete complete_ways"),
               table(work / "tracking.tsv", "before after a b new_a new_b steps siblings_retained "
                     "rejected_at accepted_survives reject_accepted"),
               table(work / "physical-M.tsv", fields)]
    saved = {}
    for panel in sys.argv[3:] or ["M", "first", "wave"]:
        examples = audit_panel(e, work, panel, saved, outputs)
        saved[panel] = examples
    for stream in outputs:
        stream.close()
    if "M" in saved:
        old = root / "larch3-strassen-xxxiii-xxxvii.9PLdy7fy/physical.tsv"
        assert old.read_bytes() == (work / "physical-M.tsv").read_bytes()


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    main()
