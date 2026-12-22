"""Lower bounds for exact disjoint product counts at fixed response states."""

import csv
import json
from collections import Counter, defaultdict
from itertools import product


def rank2(rows):
    pivots = {}
    labels = {}
    for neighbors in rows.values():
        x = sum(1 << labels.setdefault(k, len(labels)) for k in neighbors)
        while x:
            col = x.bit_length() - 1
            if col not in pivots:
                pivots[col] = x
                break
            x ^= pivots[col]
    return len(pivots)


def incompatible(blocks, rows):
    """Choose one edge per product such that no rectangle covers two.

    Duplicate row and column signatures are interchangeable in this search.
    An exhausted search budget gives no stronger conclusion.
    """
    columns = defaultdict(set)
    for x, neighbors in rows.items():
        for y in neighbors:
            columns[y].add(x)

    def representatives(ids, relation):
        return {frozenset(relation[k]): k for k in ids}.values()

    options = sorted((list(product(representatives(a, rows), representatives(b, columns)))
                      for a, b in blocks), key=len)
    selected = []
    remaining = 100_000

    def choose(i):
        nonlocal remaining
        if i == len(options):
            return True
        for x, y in options[i]:
            remaining -= 1
            if remaining < 0:
                return False
            if all(y not in rows[u] or v not in rows[x] for u, v in selected):
                selected.append((x, y))
                if choose(i + 1):
                    return True
                selected.pop()
        return False

    return len(options) <= 64 and choose(0)


def bounds(work):
    # The named parent span and left child span fix the right complement.
    # Grouping by their IDs avoids constructing 3.7 million small matrices.
    ids = []
    count = Counter()
    previous = None
    with (work / "grouped/rectangles.tsv").open("rb") as stream:
        assert next(stream) == b"state\tmask\tnamed_count\trectangles\n"
        for line in stream:
            _, label, _, body = line.rstrip().split(b"\t")
            if label != previous:
                marker, previous = len(ids), label
            ids.append(marker)
            if body == b"-":
                continue
            splits = defaultdict(list)
            for block in body.split(b";"):
                key = block.split(b"/", 1)[0].split(b",", 1)[0]
                splits[ids[int(key)]].append(block)
            for group in splits.values():
                if len(group) == 1:
                    count[1, 1, 1] += 1
                    continue
                rows = defaultdict(set)
                blocks = []
                for block in group:
                    a, b = [list(map(int, side.split(b","))) for side in block.split(b"/")]
                    blocks.append((a, b))
                    for x in a:
                        rows[x].update(b)
                k, lower = len(group), rank2(rows)
                assert 1 <= lower <= k
                proof = k if lower == k or incompatible(blocks, rows) else lower
                count[k, lower, proof] += 1
    with (work / "rank.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["rectangles", "binary_rank", "proved_lower", "state_splits"])
        for dimensions, number in sorted(count.items()):
            writer.writerow([*dimensions, number])
    lower = sum(k[2] * n for k, n in count.items())
    upper = sum(k[0] * n for k, n in count.items())
    assert upper == 3_776_326 and count.total() == 3_772_731
    result = json.loads((work / "shared/RESULT.json").read_bytes())
    assert lower == result["rectangles"] == 3_776_325
    print("minimum disjoint product count", lower, "at fixed states and splits", flush=True)
