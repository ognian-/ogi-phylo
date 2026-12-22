"""Cross-check a native A16 grammar with the B16 display automaton.

python3 -B tests/topology_family/b16_expansion.py LARCH3 NEW_WORK_DIR EXPANSION_RESULT
"""

import csv
import json
import sys
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path

from b16_context import b14, count, read_trace


def convert(path, target):
    """Factor disjoint binary production pairs without admitting crossed pairs."""
    nodes, tips = {}, {}
    labels, choices, owners, inside = [], [], [], []
    with path.open() as stream:
        for record in csv.DictReader(stream, delimiter="\t"):
            idx = len(labels)
            assert int(record["state"]) == idx
            m = int(record["mask"], 16)
            assert m
            labels.append(m)
            live = []
            pairs = []
            if record["children"] == "-":
                assert m.bit_count() == 1
                u = len(nodes) + len(tips)
                tips[u] = f"tip-{m.bit_length():05d}".encode()
                live.append(u)
                value = 1
            else:
                value = 0
                rights = defaultdict(list)
                for pair in record["children"].split(","):
                    a, b = map(int, pair.split("/"))
                    if labels[a] > labels[b]:
                        a, b = b, a
                    assert not labels[a] & labels[b] and labels[a] | labels[b] == m
                    pairs.append((a, b))
                    rights[a].append(b)
                    value += inside[a] * inside[b]
                assert len(set(pairs)) == len(pairs)
                rectangles = defaultdict(list)
                for a, bs in rights.items():
                    rectangles[tuple(sorted(bs))].append(a)
                for bs, left in rectangles.items():
                    u = len(nodes) + len(tips)
                    nodes[u] = tuple(tuple(c for s in side for c in owners[s]) for side in (left, bs))
                    live.append(u)
            assert int(record["named_count"]) == value
            choices.append(pairs)
            owners.append(live)
            inside.append(value)

    full = (1 << len(tips)) - 1
    roots = [s for s, m in enumerate(labels) if m == full]
    nodes[len(tips) + len(nodes)] = (tuple(c for r in roots for c in owners[r]),)
    assert sum(inside[r] for r in roots) == target
    outside = Counter(roots)
    support = Counter()
    for r in range(len(labels) - 1, -1, -1):
        assert outside[r]
        if choices[r] and labels[r] != full:
            support[labels[r]] += inside[r] * outside[r]
        for a, b in choices[r]:
            outside[a] += outside[r] * inside[b]
            outside[b] += outside[r] * inside[a]
    expected = target, target, {m: (x, x) for m, x in support.items()}
    return tips, nodes, expected, labels, choices, roots


def check_rectangles(path, labels, choices, roots):
    """Check both language inclusions under the map from A16 to B16 states."""
    spans = {m: i for i, m in enumerate(sorted(set(labels)))}
    ids = [spans[m] for m in labels]
    rules = {}
    for key, layers, ends in read_trace(path.read_text()):
        assert key not in rules
        rules[key] = layers, ends

    # Every A16 rule must execute, and all rules for an A16 state must
    # return one B16 label. Reject ambiguous source production pairs.
    image, multiplicity = [], Counter()
    paired = Counter()
    used = set()
    for r, pairs in enumerate(choices):
        m = ids[r]
        answers = set()
        if not pairs:
            layers, ends = rules[m, ()]
            assert not layers and ends == {0: 0}
            answers.add(0)
        for a, b in pairs:
            assert (a, b) not in used
            used.add((a, b))
            split = ids[a], ids[b]
            (left, right), ends = rules[m, split]
            x, y = image[a], image[b]
            answers.add(ends[right[left[0, x], y]])
            paired[split, x, y] += 1
        q, = answers
        image.append(q)
        multiplicity[m, q] += 1

    # Every B16 pair must lift to the full product of the child classes.
    # This proves that coalescing labels never admits a crossed pair.
    for (m, split), (layers, ends) in rules.items():
        if not split:
            assert multiplicity[m, 0] == 1
        elif len(split) == 1:
            assert m == len(spans) and split == (m - 1,)
            assert layers == [{(0, 0): 0}] and ends == {0: 0}
            assert all(image[r] == 0 for r in roots)
        else:
            left, right = layers
            for (p, x), q in left.items():
                assert p == 0
                for (i, y) in right:
                    if i == q:
                        n = multiplicity[split[0], x] * multiplicity[split[1], y]
                        assert n and paired.pop((split, x, y)) == n
    assert not paired
    return len(multiplicity)


def transitions(work, source, panel):
    with (source / (panel + ".tsv")).open() as stream:
        masks = sorted({int(row["mask"], 16) for row in csv.DictReader(stream, delimiter="\t")})
    masks.append(0)  # distinguish the unary UA
    result = {}
    for (m, slots), layers, final in read_trace((work / panel / "contexts.tsv").read_text()):
        result[masks[m], tuple(masks[s] for s in slots)] = layers, final
    return result


def compare(work, source):
    """Track *the same named subtree* across changing exterior languages.

    The synchronized product runs all old transitions on the new grammar.
    A missing edge is a concrete failure of language inclusion. Count only
    pairs of states with a nonempty language intersection.
    """
    panels = ("wave-1", "splice", "reprice")
    old = transitions(work, source, panels[0])
    with (work / "evolution.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["before", "after", "old_states", "new_states", "intersecting_pairs",
                        "old_split", "new_merged", "new_unseen", "spans_split", "spans_merged",
                        "max_images", "max_preimages"])
        for before, after in zip(panels, panels[1:]):
            new = transitions(work, source, after)
            image = defaultdict(set)
            for key, (layers, final) in old.items():
                m, slots = key
                new_layers, new_final = new[key]
                current = {0: {0}}
                for s, edges, targets in zip(slots, layers, new_layers, strict=True):
                    following = defaultdict(set)
                    for (p, x), q in edges.items():
                        assert current[p] and image[s, x]
                        for u in current[p]:
                            for y in image[s, x]:
                                following[q].add(targets[u, y])
                    current = following
                for p, q in final.items():
                    assert current[p]
                    image[m, q].update(new_final[u] for u in current[p])
            assert image.pop((0, 0)) == {0}
            reverse = Counter((m, y) for (m, _), ys in image.items() for y in ys)
            all_new = {(m, y) for (m, _), (_, final) in new.items() if m for y in final.values()}
            split = [m for (m, _), ys in image.items() if len(ys) > 1]
            merged = [m for (m, _), xs in reverse.items() if xs > 1]
            table.writerow([before, after, len(image), len(all_new), reverse.total(), len(split), len(merged),
                            len(all_new - reverse.keys()), len(set(split)), len(set(merged)),
                            max(map(len, image.values())), max(reverse.values())])
            old = new


def main(binary, work, source):
    work.mkdir()
    with (source / "expansion.tsv").open() as stream:
        targets = {r["panel"]: int(r["optimum"]) for r in csv.DictReader(stream, delimiter="\t")}
    with (work / "expansion.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["panel", "source_sha256", "named_count", "support_rows", "source_states", "rules",
                        "nodes", "edges", "display_states", "gates", "trace_bytes", "work", "peak_bytes",
                        "elapsed_ns", "verify_work", "verify_peak_bytes", "verify_elapsed_ns"])
        for panel in ("wave-1", "splice", "reprice"):
            path = source / (panel + ".tsv")
            tips, nodes, expected, labels, choices, roots = convert(path, targets[panel])
            pb, out = work / (panel + ".pb"), work / panel
            print(panel, len(labels), "source states", len(nodes), "internal physical nodes", flush=True)
            pb.write_bytes(count.protobuf(tips, nodes))
            args = ["--support", "--contexts", "--generators"]
            result = b14.measure(binary, pb, out, args, False)
            count.check_result(out, pb, expected, tips, True)
            saved = json.loads((out / "RESULT.json").read_bytes())
            assert not saved["contexts"]["fallback"]
            trace = out / "contexts.tsv"
            assert check_rectangles(trace, labels, choices, roots) == saved["states"]
            replay = b14.measure(binary, pb, out, args, True)
            table.writerow([panel, sha256(path.read_bytes()).hexdigest(), expected[0], len(expected[2]),
                            len(labels), sum(map(len, choices)), saved["nodes"], saved["edges"],
                            saved["states"], saved["gates"], trace.stat().st_size,
                            *(x[k] for x in (result, replay) for k in ("work", "peak_bytes", "elapsed_ns"))])
            stream.flush()
            print(panel, len(expected[2]), "support rows", saved["states"], "display states", flush=True)
    compare(work, source)


if __name__ == "__main__":
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b16_expansion.py LARCH3 NEW_WORK_DIR EXPANSION_RESULT")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]), Path(sys.argv[3]).resolve(strict=True))
