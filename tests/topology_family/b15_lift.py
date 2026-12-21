"""Reconstruct B15 witnesses and verify coverage, local ambiguity and support.

python3 -B tests/topology_family/b15_lift.py LARCH3 NEW_WORK_DIR [LARCH_DATA]
"""

import csv
import gzip
import json
import random
import sys
from collections import Counter, defaultdict
from functools import cache
from hashlib import sha256
from itertools import groupby, product
from math import prod
from pathlib import Path

import count
from b14_suffix import fixture as serialize, measure, samples
from strassen_moments import fixture, synchronize
from strassen_suffix import prefix
from experiment import Graph, WIRE, fold, routes, validate
from oracle import enumerate_at


def physical_order(src, g):
    """The B1 input reader uses reverse Kahn order, scanning edges backwards."""
    data = src.read_bytes()
    if data.startswith(b"\x1f\x8b"):
        data = gzip.decompress(data)
    adj = defaultdict(list)
    pending = Counter()
    for tag, row in WIRE["fields"](data):
        if tag == 1:
            edge = dict((k, v) for k, v in WIRE["fields"](row, edge=True) if k != 5)
            w = edge.get(4, 0)
            adj[edge.get(2, 0)].append(w)
            pending[w] += 1
    seq = [g.root]
    for v in seq:
        for w in reversed(adj[v]):
            pending[w] -= 1
            if pending[w] == 0:
                seq.append(w)
    assert len(seq) == len(g.slots)
    return seq[::-1]


def grammar(source, out, g, info):
    order = physical_order(source, g)
    clades = sorted(set(g.cover.values()))
    owners, definitions, slots, covers = {}, {}, {}, {}
    edges = 0
    with (out / "lift.tsv").open() as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            v = int(row["state"])
            assert v == len(slots)
            covers[v] = clades[int(row["clade"])]
            ids = [int(x) for x in row["owners"].split(",")]
            assert ids and min(ids) >= 0 and ids == sorted(set(ids))
            physical = owners[v] = {order[x] for x in ids}
            children = slots[v] = {}
            for entry in row["slots"].split("|") if row["slots"] != "-" else ():
                token, sep, values = entry.partition("=")
                ref = int(token)
                if sep:
                    assert ref == len(definitions)
                    targets = tuple(map(int, values.split(",")))
                    assert tuple(sorted(set(targets))) == targets
                    definitions[ref] = targets
                choices = definitions[ref]
                span, = {covers[t] for t in choices}
                assert span not in children
                children[span] = choices
                edges += len(choices)
            for x in physical:
                assert g.cover[x] == covers[v] and tuple(children) == tuple(g.slots[x])
                for s, alternatives in children.items():
                    allowed = set(g.slots[x][s])
                    assert all(allowed & owners[y] for y in alternatives), "unliftable subtree"
    root = len(slots) - 1
    assert owners[root] == {g.root}
    assert info["nodes"] == len(slots) and info["edges"] == edges
    assert info["choices"] == len(definitions) == len(set(definitions.values()))
    assert info["targets"] == sum(map(len, definitions.values()))
    return Graph(root, covers, slots)


def boundaries(g):
    incoming = defaultdict(set)
    universal = {}
    groups = defaultdict(list)
    for v, slots in g.slots.items():
        universal[v] = {g.cover[v]}
        if v != g.root:
            groups[g.cover[v], tuple(slots)].append(v)
        for span, targets in slots.items():
            incoming[span].add(frozenset(targets))
            universal[v].update(set.intersection(*(universal[t] for t in targets)))
    free = {s for s, owners in incoming.items() if len(owners) == 1}
    return free, universal[g.root], groups


def local(g, cuts=None):
    """Check all clips by a separate DP of counts and saturated multiplicities."""
    free, universal, groups = boundaries(g)
    if cuts is not None:
        assert cuts <= free
        free = cuts
    by_span = defaultdict(list)
    for (span, slots), owners in sorted(groups.items()):
        prefixes = {(1,) * len(owners): 1}
        for s in slots:
            if s in free:
                continue
            choices = Counter()
            for vector, trees in by_span[s]:
                v = tuple(min(3, sum(vector.get(t, 0) for t in g.slots[x][s])) for x in owners)
                if any(v):
                    choices[v] += trees
            joined = Counter()
            for x, left in prefixes.items():
                for y, right in choices.items():
                    v = tuple(min(3, a * b) for a, b in zip(x, y, strict=True))
                    if any(v):
                        joined[v] += left * right
            prefixes = joined
        for vector, trees in prefixes.items():
            by_span[span].append((dict(zip(owners, vector, strict=True)), trees))

    @cache
    def tuples(nodes):
        parts = g.slots[nodes[0]]
        if any(parts.keys() != g.slots[v].keys() for v in nodes):
            return 0
        return prod(sum(tuples(children) for children in product(*(g.slots[v][s] for v in nodes)))
                    for s in parts if s not in free)

    results = {}
    for c, s in enumerate(sorted(set(g.cover.values()))):
        if s not in free or s.bit_count() == 1:
            continue
        physical = set().union(*(set(row) for row, _ in by_span[s]))
        r = sum(tuples((v,)) for v in physical)
        # Group by actual partitions to avoid all possible pairs at a wide root.
        parts = defaultdict(list)
        for v in physical:
            parts[tuple(g.slots[v])].append(v)
        square = sum(tuples(z) for group in parts.values() for z in product(group, repeat=2))
        hist = Counter()
        for row, n in by_span[s]:
            hist[min(3, sum(row.values()))] += n
        results[c] = (r, sum(hist.values()), square, max(hist), s in universal, hist)
    tuples.cache_clear()
    return results


def verify(source, out, g, expected, info, literal=False):
    h = grammar(source, out, g, info)
    distinct, total, support = expected
    assert routes(h) == (distinct, {k: v[0] for k, v in support.items()})
    if literal:
        left, right = enumerate_at(g, g.root), enumerate_at(h, h.root)
        assert left.keys() == right.keys() and set(right.values()) == {1}
        assert sum(right[t] ** 2 for t in right) == distinct
        assert sum(left[t] * right[t] for t in right) == total
    else:
        assert synchronize(h, h) == distinct
        assert synchronize(g, h) == total
    rows = local(g)
    with (out / "lift-check.tsv").open() as stream:
        data = list(csv.DictReader(stream, delimiter="\t"))
    final = data.pop()
    assert final["clade"] == "UA" and all(int(final[k]) == v for k, v in
                                         zip(("routes", "distinct", "HH", "GH"),
                                             (total, distinct, distinct, total), strict=True))
    assert [int(r["clade"]) for r in data] == sorted(rows)
    for row in data:
        r, d, square, cap, _, _ = rows[int(row["clade"])]
        assert tuple(int(row[k]) for k in ("routes", "distinct", "local_GG")) == (r, d, square)
        assert row["max_routes"] == ("3+" if cap == 3 else str(cap))
    for k, key in enumerate(("local_unique", "local_double", "local_multiple"), 1):
        assert info[key] == sum(r[3] == k for r in rows.values())
    return rows


class Suite(count.Suite):
    def invoke(self, name, source, *args, **kwargs):
        return super().invoke(name, source, "--lift", *args, **kwargs)


def controls(suite):
    count.small(suite)
    count.malformed(suite)
    count.large(suite)
    # The independent product of the two slot projections admits two
    # extra trees. Both synchronized equalities still pass.
    actual = fixture([[(0,), (0,)], [(1,), (1,)]])
    extra = fixture([[(0, 1), (0, 1)]])
    assert synchronize(actual, extra) == routes(actual)[0] == 2
    assert synchronize(extra, extra) == routes(extra)[0] == 4
    assert len(enumerate_at(extra, extra.root).keys() - enumerate_at(actual, actual.root).keys()) == 2

    # Change just one incoming edge. The two owners keep the same slots.
    g = prefix(4, True)
    tips, nodes = serialize(g)
    original = count.explicit(tips, nodes)
    suite.check("address", count.protobuf(tips, nodes), original, tips)
    first, second, *_ = next(iter(g.slots[g.root].values()))
    (old,), sibling = nodes[first]
    (added,), _ = nodes[second]
    nodes[first] = ((old, added), sibling)
    edited = count.explicit(tips, nodes)
    assert edited[0] == original[0] + 4
    suite.check("edited", count.protobuf(tips, nodes), edited, tips)
    edited_source = suite.work / "edited.pb"
    out = suite.work / "edited"
    verify(edited_source, out, validate({**dict.fromkeys(tips, ()), **nodes}, tips), edited,
           json.loads((out / "RESULT.json").read_bytes())["lift"], literal=True)
    suite.invoke("address", edited_source, "--support", failure=True, verify=True)
    for cap, why in ((120, "edges"), (196, "pair-states"), (700, "matched-edges")):
        suite.check(why, edited_source, edited, tips, "--tuple-limit", str(cap))
        assert json.loads((suite.work / why / "RESULT.json").read_bytes())["lift"]["fallback"] == why
    suite.reject("hard-stop", edited_source, "--work", "1")
    assert not (suite.work / "hard-stop").exists()
    rng = random.Random(20261221)
    for i in range(64):
        slots = rng.randrange(2, 5)
        parents = [[tuple(rng.sample(range(5), rng.randrange(1, 5))) for _ in range(slots)]
                   for _ in range(rng.randrange(1, 6))]
        name = f"random-{i}"
        tips, nodes = count.boxes(parents)
        expected = count.explicit(tips, nodes)
        suite.check(name, count.protobuf(tips, nodes, reorder=True), expected, tips)
        out = suite.work / name
        stats = json.loads((out / "RESULT.json").read_bytes())["lift"]
        assert stats["verified"] and not stats["fallback"]
        verify(suite.work / f"{name}.pb", out, fixture(parents), expected, stats, literal=True)
    source = suite.work / "names.pb"
    for extra in ("--proof", "--moments", "--suffix", "--lift"):
        suite.reject("conflict", source, extra)
    suite.invoke("names", source, "--support", "--tuple-limit", "1", verify=True, failure=True)
    for filename in ("lift.tsv", "lift-check.tsv"):
        path = suite.work / "names" / filename
        saved = path.read_bytes()
        for bad in (saved + b"x", saved[:-3], saved.replace(b"1", b"2", 1)):
            assert bad != saved
            path.write_bytes(bad)
            suite.invoke("names", source, "--support", verify=True, failure=True)
        path.write_bytes(saved)
    suite.invoke("names", source, "--support", verify=True)
    suite.check("input-cap", source, (2, 3, {6: (1, 2)}),
                {0: b"z", 1: b"A", 7: b"A1", 10: "β".encode()}, "--tuple-limit", "1")
    assert json.loads((suite.work / "input-cap/RESULT.json").read_bytes())["lift"]["fallback"] == "input"


def summarize(work):
    with (work / "local.tsv").open() as source, (work / "local-summary.tsv").open("w") as summary:
        table = csv.writer(summary, delimiter="\t", lineterminator="\n")
        table.writerow("case mode spans universal unique double multiple all_multiple mixed all_three_bins "
                       "max_distinct_bits rows_sha256".split())
        next(source)
        for key, rows in groupby(source, key=lambda row: row.split("\t", 2)[:2]):
            digest = sha256()
            counts = Counter()
            bits = 0
            for line in rows:
                digest.update(line.encode())
                c, common, r, d, square, one, two, many = map(int, line.split("\t")[2:])
                assert d == one + two + many and square >= r >= one + 2 * two + 3 * many
                assert bool(many) == (square - r > 2 * (r - d))
                counts["universal"] += common
                counts[3 if many else 2 if two else 1] += 1
                counts["all"] += many == d
                bins = sum(v > 0 for v in (one, two, many))
                counts["mixed"] += bins > 1
                counts["three"] += bins == 3
                bits = max(bits, d.bit_length())
            table.writerow([*key, sum(counts[i] for i in range(1, 4)), counts["universal"],
                            counts[1], counts[2], counts[3], counts["all"], counts["mixed"],
                            counts["three"], bits, digest.hexdigest()])


def main(binary, work, data):
    work.mkdir()
    suite = Suite(binary, work / "controls")
    controls(suite)
    print(suite.calls, "control invocations", flush=True)
    with (work / "lift.tsv").open("w") as stream, (work / "local.tsv").open("w") as region:
        table = None
        local_out = csv.writer(region, delimiter="\t", lineterminator="\n")
        local_out.writerow("case mode clade universal routes distinct local_GG one two three_or_more".split())
        for name, g, source, expected, tips, identity in samples(data, work):
            args = (*identity, "--lift", "--support")
            out = work / name
            result = measure(binary, source, out, args, False)
            count.check_result(out, source, expected, tips, True)
            saved = json.loads((out / "RESULT.json").read_bytes())
            replay = measure(binary, source, out, args, True)
            info = saved["lift"]
            files = [out / "lift.tsv", out / "lift-check.tsv"]
            if info["verified"]:
                assert not info["fallback"]
                rows = verify(source, out, g, expected, info, literal=name.startswith("prefix-"))
                # Preserve the physical cut set in the first fold to isolate
                # multiplicity changes. Then test all newly available cuts.
                reduced = fold(g)
                fixed = local(reduced, cuts=boundaries(g)[0])
                fresh = local(reduced)
                assert rows.keys() == fixed.keys() <= fresh.keys()
                for c, (r, d, square, cap, common, hist) in rows.items():
                    f = fixed[c]
                    assert f[0] <= r and f[1] == d and f[2] <= square and f[3] <= cap
                    assert f[4] == common == fresh[c][4]
                    assert f[5][1] >= hist[1] and f[5][3] <= hist[3]
                for mode, data_rows in (("raw", rows), ("fold_fixed", fixed), ("fold", fresh)):
                    for c, (r, d, square, cap, common, hist) in data_rows.items():
                        local_out.writerow([name, mode, c, int(common), r, d, square, hist[1], hist[2], hist[3]])
            else:
                assert name in {"prefix-16", "prefix-130"}
                assert all(file.read_text() == "fallback\t" + info["fallback"] + "\n" for file in files)
            row = dict(case=name, physical_nodes=len(g.slots), physical_edges=saved["edges"],
                       supports=len(expected[2]), gates=saved["gates"], **info,
                       work=result["work"], peak_bytes=result["peak_bytes"], elapsed_ns=result["elapsed_ns"],
                       proof_bytes=sum(f.stat().st_size for f in files), verify_work=replay["work"],
                       verify_peak_bytes=replay["peak_bytes"], verify_elapsed_ns=replay["elapsed_ns"])
            if table is None:
                table = csv.DictWriter(stream, fieldnames=row, delimiter="\t", lineterminator="\n")
                table.writeheader()
            table.writerow(row)
            print(name, "support rows", len(expected[2]), "lift", info["fallback"] or info["nodes"], flush=True)
    summarize(work)


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/b15_lift.py LARCH3 NEW_WORK_DIR [LARCH_DATA]")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]),
         Path(sys.argv[3]).resolve(strict=True) if len(sys.argv) == 4 else None)
