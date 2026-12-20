#!/usr/bin/env python3
"""Check all optimal named trees on tiny literals and optionally the R21 d9 witness.

Run python3 -B tests/topology_family/optimal.py LARCH3 NEW_WORK_DIR [D9_SOURCE_PATH].
"""

import argparse
import json
import random
import shutil
import subprocess
from collections import Counter
from functools import cache
from itertools import product
from math import prod
from pathlib import Path


DNA = "ACGT"
D9 = Path(__file__).resolve().parents[2] / "docs/optimal-topologies/results/d9.json"


def check(ok, detail):
    if not ok:
        raise AssertionError(detail)


def varint(value):
    result = bytearray()
    while value >= 128:
        result.append((value & 127) | 128)
        value >>= 7
    result.append(value)
    return bytes(result)


def field(tag, value):
    if isinstance(value, int):
        return varint(tag << 3) + varint(value)
    return varint((tag << 3) | 2) + varint(len(value)) + value


def literal(reference, tips, root=None, cherry=None):
    """Write a unary UA, a free root and its children, optionally grouping the first two."""
    root = root or reference
    nodes = [b"", b""]
    edges = []

    def connect(parent, slot, child, old, new):
        edge = field(1, len(edges)) + field(2, parent) + field(3, slot) + field(4, child)
        for i, (a, b) in enumerate(zip(old, new), 1):
            if a != b:
                mutation = (field(1, i) + field(2, DNA.index(a)) + field(3, varint(DNA.index(b)))
                            + field(5, b"chromosome_1"))
                edge += field(5, mutation)
        edges.append(field(1, edge))

    connect(0, 0, 1, reference, root)
    if cherry:
        nodes.append(b"")
        connect(1, 0, 2, root, cherry)
    for i, (name, row) in enumerate(tips):
        if cherry and i < 2:
            connect(2, i, len(nodes), cherry, row)
        else:
            connect(1, i - int(bool(cherry)), len(nodes), root, row)
        nodes.append(name.encode())
    records = [field(2, field(1, i) + (field(2, name) if name else b""))
               for i, name in enumerate(nodes)]
    return b"".join(edges + records + [field(3, b"tiny-family"), field(4, reference.encode())])


def insert(tree, tip):
    # Insert on the edge above each node, including the edge from the UA.
    yield tree, tip
    if isinstance(tree, tuple):
        a, b = tree
        for child in insert(a, tip):
            yield child, b
        for child in insert(b, tip):
            yield a, child


@cache
def trees(n):
    if n == 1:
        return (0,)
    return tuple(new for old in trees(n - 1) for new in insert(old, n - 1))


@cache
def clades(tree):
    if isinstance(tree, int):
        return 1 << tree, ()
    left, a = clades(tree[0])
    right, b = clades(tree[1])
    return left | right, tuple(sorted((*a, *b, left | right)))


def brute(reference, rows, audit=None):
    """Return all minimizers using four-state Sankoff on every original column."""
    @cache
    def message(tree):
        # Per-site cost for each parent state, including the incoming edge.
        if isinstance(tree, int):
            return [tuple(int(base != x) for x in DNA) for base in rows[tree]]
        result = []
        for left, right in zip(message(tree[0]), message(tree[1])):
            child = [x + y for x, y in zip(left, right)]
            result.append(tuple(min(c + (s != parent) for s, c in enumerate(child))
                                for parent in range(4)))
        return result

    fixed = [DNA.index(base) for base in reference]
    costs = {}
    for tree in trees(len(rows)):
        mask, key = clades(tree)
        check(mask == (1 << len(rows)) - 1 and key not in costs, "invalid oracle tree")
        costs[key] = sum(column[s] for column, s in zip(message(tree), fixed))
    message.cache_clear()
    check(len(costs) == prod(range(1, 2 * len(rows) - 2, 2)), "missing oracle tree")
    if audit is not None:
        audit.update(costs)
    best = min(costs.values())
    return best, {k for k, v in costs.items() if v == best}


def expand(dag, names, limit):
    """Expand child pairs into sorted clade masks, preserving each pair's correlation."""
    check(dag["mask_order"] == names, "different leaf names or mask order")
    ranks = {name: 1 << i for i, name in enumerate(names)}
    masks, families, used = [], [], set()
    for i, node in enumerate(dag["nodes"]):
        check(("taxon" in node) != ("choices" in node), f"invalid node {i}")
        if "taxon" in node:
            masks.append(ranks[node["taxon"]])
            families.append({()})
            continue
        spans, keys = set(), set()
        for a, b in node["choices"]:
            check(type(a) is int and type(b) is int and 0 <= a < i and 0 <= b < i,
                  f"invalid child references at {i}")
            check(not masks[a] & masks[b], f"overlapping children at {i}")
            used.update((a, b))
            span = masks[a] | masks[b]
            spans.add(span)
            for left, right in product(families[a], families[b]):
                key = tuple(sorted((*left, *right, span)))
                check(key not in keys, f"duplicate tree at {i}")
                keys.add(key)
                check(len(keys) <= limit, f"too many trees at {i}")
        check(len(spans) == 1, f"empty or inconsistent span at {i}")
        masks.append(spans.pop())
        families.append(keys)
    root = dag["root"]
    check(root == len(masks) - 1 and used == set(range(root)), "unreachable nodes")
    check(masks[root] == (1 << len(names)) - 1, "wrong named root")
    return families[root]


def invoke(binary, *args, reject=False):
    run = subprocess.run([binary, *args], capture_output=True, text=True, timeout=300)
    check(run.returncode > 0 if reject else run.returncode == 0,
          f"{run.args} returned {run.returncode}\n{run.stdout}\n{run.stderr}")


def verify(binary, source, out, reject=False):
    invoke(binary, "verify-topologies", "--source", source, "--result", out, reject=reject)


def solve(binary, source, out, names, score, expected):
    invoke(binary, "optimal-topologies", "--source", source, "--out", out)
    result = json.loads((out / "RESULT.json").read_bytes())
    dag = json.loads((out / "dag.json").read_bytes())
    check(result["complete"] is True, f"incomplete result in {out}")
    for record in (result, dag):
        check(type(record["minimum_changes"]) is int and record["minimum_changes"] == score,
              f"wrong score in {out}, expected {score}")
        check(record["represented_trees"] == str(len(expected)), f"wrong decimal count in {out}")
    actual = expand(dag, names, len(expected))
    check(actual == expected, f"{out} missing {expected - actual}, extra {actual - expected}")
    check(type(result["forced_clades"]) is int and 0 <= result["forced_clades"] <= len(names) - 2,
          f"impossible forced clade count in {out}")
    all_trees = prod(range(1, 2 * len(names) - 2, 2))
    check(type(result["examined"]) is int and len(actual) <= result["examined"] <= all_trees,
          f"impossible examined count in {out}")
    if not result["forced_clades"]:
        check(result["examined"] == all_trees, f"incomplete unforced enumeration in {out}")
    verify(binary, source, out)
    # The binary projection must preserve each pair of children as a unit.
    # A spurious combination can change even the support of an existing clade.
    counted = out.with_name(out.name + "-count")
    projection = out / "topologies.pb"
    invoke(binary, "count-topologies", "--source", projection, "--support", "--out", counted)
    invoke(binary, "verify-count", "--source", projection, "--support", "--result", counted)
    counts = json.loads((counted / "RESULT.json").read_bytes())
    check(counts["mask_order"] == names, f"changed tip order in {projection}")
    check(counts["distinct_topologies"] == counts["routes"] == str(len(expected)),
          f"changed projected count in {projection}")
    proper = Counter(mask for tree in expected for mask in tree if mask != (1 << len(names)) - 1)
    rows = (counted / "support.tsv").read_text().splitlines()
    check(len(rows) == counts["proper_clades"] == len(proper), "wrong support table size")
    check(rows == [f"{mask:x}\t{num}\t{num}" for mask, num in sorted(proper.items())],
          f"changed clade support in {projection}")
    return result


def strengthened(binary, case, names, expected, costs):
    """Check all additional claims against raw full-tree costs on each tiny case."""
    source = case / "witness.pb"
    plan = case / "plan"
    invoke(binary, "plan-topologies", "--source", source, "--out", plan)
    invoke(binary, "verify-plan", "--source", source, "--result", plan)
    required = {int(row.split()[1], 16) for row in (plan / "hierarchy.tsv").read_text().splitlines()}
    check(all(required.issubset(tree) for tree in expected), "unsafe planner clade")
    meta = json.loads((plan / "RESULT.json").read_bytes())
    possible = sum(required.issubset(key) for key in costs)
    check(int(meta["remaining_refinements"]) == possible, "wrong planning space")
    for mode in ("bounded-chart", "conditional"):
        out = case / mode
        flag = "--" + mode
        invoke(binary, "optimal-topologies", "--source", source, flag, "--out", out)
        invoke(binary, "verify-topologies", "--source", source, flag, "--result", out)
        dag = json.loads((out / "dag.json").read_bytes())
        check(expand(dag, names, len(expected)) == expected, f"wrong optimal family in {out}")
        result = json.loads((out / "RESULT.json").read_bytes())
        check(result["minimum_changes"] == min(costs.values()), f"wrong minimum in {out}")
        if mode == "bounded-chart":
            check(result["examined"] == len(expected), "missed a winner in replay")
            continue
        masks = {r["mask"] for r in result["exclusions"]}
        entries = [(key, cost) for key, cost in costs.items() if masks.issubset(key)]
        bounds = result["conditional"]["bounds"]
        seen = set()
        for row in bounds:
            m = row["mask"]
            check(m not in seen, "duplicate conditional query")
            seen.add(m)
            check(row["inclusion"] == min(v for key, v in entries if m in key), "wrong inclusion")
            check(row["omission"] == min(v for key, v in entries if m not in key), "wrong omission")
        all_masks = set().union(*(set(k) for k, _ in entries)) - masks - {(1 << len(names)) - 1}
        check(seen == all_masks, "missing conditional query")


def corruptions(binary, case):
    # For four identical leaves all 15 rooted trees tie. A balanced root
    # choice contributes one tree. Both cherries occur elsewhere too, so
    # dropping the pair keeps every node reachable.
    source, original = case / "witness.pb", case / "result"
    # Keep serialization identical except for the fields under test.
    def encode(data):
        return json.dumps(data, separators=(",", ":")) + "\n"

    for path in (original / "dag.json", original / "RESULT.json"):
        check(encode(json.loads(path.read_bytes())) == path.read_text(), "unexpected JSON encoding")
    for label, delta in (("omitted", -1), ("duplicated", 1), ("substituted", 0)):
        out = case / label
        shutil.copytree(original, out)
        dag = json.loads((out / "dag.json").read_bytes())
        choices = dag["nodes"][dag["root"]]["choices"]
        first, second, _ = [p for p in choices if all("choices" in dag["nodes"][c] for c in p)]
        if delta < 0:
            choices.remove(first)
            check(len(expand(dag, dag["mask_order"], 15)) == 14, "bad omission control")
        elif delta > 0:
            choices.insert(choices.index(first), first)
        else:
            choices[choices.index(second)] = first
        result = json.loads((out / "RESULT.json").read_bytes())
        dag["represented_trees"] = result["represented_trees"] = str(15 + delta)
        (out / "dag.json").write_text(encode(dag))
        (out / "RESULT.json").write_text(encode(result))
        verify(binary, source, out, reject=True)

    malformed = case / "truncated.pb"
    malformed.write_bytes(source.read_bytes()[:-1])
    for name, path, options in (("limited", source, ["--work", "1"]),
                                ("bad-option", source, ["--max-limbs", "x"]),
                                ("bad-source", malformed, [])):
        out = case / name
        invoke(binary, "optimal-topologies", "--source", path, "--out", out, *options, reject=True)
        check(not (out / "RESULT.json").exists(), f"failed producer published {out}")
    for n, status in ((11, 3), (17, 3), (64, 2)):
        # All tied. At 11 leaves even the minimum replay work exceeds
        # the default allowance. Larger examples exercise the shape caps.
        source, out = case / f"wide-{n}.pb", case / f"wide-{n}"
        source.write_bytes(literal("A", [(f"s{i}", "A") for i in range(n)]))
        run = subprocess.run([binary, "optimal-topologies", "--source", source, "--out", out],
                             capture_output=True, timeout=30)
        check(run.returncode == status and json.loads(run.stderr)["complete"] is False,
              f"unexpected completion for {n} tips")
        check(not out.exists(), "incomplete family was published")


def cases():
    yield "two", "GT", ["AC", "GT"], {}
    yield "constant", "AC", ["AC"] * 4, {}
    yield "anchored", "A", ["C"] * 4, {"root": "C"}
    # The witness scores three. Omitting either crossing clade can
    # still tie that score, so neither exclusion is strict.
    yield "equality", "AA", ["CA", "CC", "AC"], {"cherry": "CA"}
    # Three machine words of active sites and two-byte mutation coordinates.
    a, c = "A" * 66, "C" * 66
    yield "wide-equality", a + a, [c + a, c + c, a + c], {"cherry": c + a}
    yield "nested", "AAA", ["CCA", "CCA", "CAA", "AAC", "AAC", "AAA"], {}
    yield "repeated", "ACGTA", ["GTGTA", "GTATA", "ACATA", "ACGTA", "ACGTA"], {}
    rng = random.Random(20261220)
    for n in range(3, 7):
        for trial in range(10):
            symbols = DNA[:2 + trial % 3]
            width = 2 + rng.randrange(7)
            panel = ["".join(rng.choices(symbols, k=width)) for _ in range(n + 1)]
            if trial % 3 == 0:
                panel[-1] = panel[-2]
            yield f"random-{n}-{trial}", panel[0], panel[1:], {}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("larch3", type=Path)
    parser.add_argument("work", type=Path)
    parser.add_argument("d9", type=Path, nargs="?")
    args = parser.parse_args()
    binary = args.larch3.resolve(strict=True)
    args.work.mkdir(parents=True)
    # Deliberately give the source a different traversal and mask order.
    labels = ["z", "sample2", "sample10", "A", "reference_sequence", "a"]
    total = ties = 0
    for label, ref, rows, options in cases():
        case = args.work / label
        case.mkdir()
        tips = list(zip(labels, rows))
        source = case / "witness.pb"
        source.write_bytes(literal(ref, tips, **options))
        names = sorted(dict(tips))
        costs = {}
        score, expected = brute(ref, [seq for _, seq in sorted(tips)], costs)
        strengthened(binary, case, names, expected, costs)
        solve(binary, source, case / "result", names, score, expected)
        total += 1
        ties += len(expected) > 1
        if label == "anchored":
            check((score, len(expected)) == (1, 15), "unary UA control failed")
            corruptions(binary, case)
            # Same names, optimum and tree set with different observations.
            wrong = case / "other.pb"
            wrong.write_bytes(literal("A", [(name, "G") for name in names], root="G"))
            verify(binary, wrong, case / "result", reject=True)
        if label == "equality":
            check((score, len(expected)) == (3, 2), "inclusive tie control failed")
    print(f"Checked {total} tiny families including {ties} ties and all rejection controls")
    if args.d9:
        fixture = json.loads(D9.read_bytes())
        names = fixture["mask_order"]
        expected = expand(fixture, names, 3)
        check((len(names), fixture["minimum_changes"], len(expected)) == (20, 1770, 3),
              "unexpected d9 fixture")
        audit = json.loads(D9.with_name("d9-audit.json").read_bytes())
        check(expected == {tuple(int(m, 16) for m in key) for key in audit["optimal_clades"]},
              "d9 fixture disagrees with audited clade masks")
        result = solve(binary, args.d9, args.work / "d9", names, 1770, expected)
        check((result["forced_clades"], result["examined"]) == (11, 6075), result)
        expected_proof = [
            dict(mask=int(c["mask"], 16), site=c["site"], weight=c["weight"],
                 round=stage, omission_floor=c["omission"])
            for stage, record in enumerate(audit["omission_only"], 1) for c in record["added"]
        ]
        check(result["insertion_upper"] == audit["upper"] and result["exclusions"] == expected_proof,
              "d9 hierarchy or exclusion lower bounds differ from the audited proof")
        edited = args.work / "wrong-exclusion"
        shutil.copytree(args.work / "d9", edited)
        result["exclusions"][-1]["omission_floor"] = result["insertion_upper"]
        (edited / "RESULT.json").write_text(json.dumps(result, separators=(",", ":")) + "\n")
        verify(binary, args.d9, edited, reject=True)
        print("Checked all three d9 named optima at 1770, 11 forced clades, 6075 examined")


if __name__ == "__main__":
    main()
