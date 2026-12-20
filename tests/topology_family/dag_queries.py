"""Optional B2 proof, clade-query and overlap checks. Uses Python 3.10+.

python3 -B tests/topology_family/dag_queries.py LARCH3 NEW_WORK_DIR [LARCH_DATA]
"""

import csv
import json
import re
import subprocess
import sys
from collections import Counter, defaultdict
from hashlib import sha256
from itertools import product
from pathlib import Path

from count import NODE_IDS, ORACLES, boxes, check_result, explicit, protobuf


PROOF = ("--proof", "--support")
PROFILE = ("leaves", "nodes", "edges", "distinct_topologies", "routes", "proper_clades",
           "states", "products", "gates", "max_prefix", "max_partition_nodes")
METRICS = ("work", "peak_bytes", "elapsed_ns")


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


class Trace:
    """Replay the recorded choices with Python integers, ignoring arithmetic gate IDs."""

    def __init__(self, path):
        self.data = path.read_bytes()
        assert self.data.startswith(b"L3B2v1\r\n")
        self.at = 8
        self.edits = None

    def number(self):
        n = 0
        for shift in range(0, 70, 7):
            x = self.data[self.at]
            self.at += 1
            n |= (x & 127) << shift
            if x < 128:
                assert (not shift or x) and n < 1 << 64
                return n
        raise AssertionError("oversized transition integer")

    def event(self, tag, fields):
        assert self.data[self.at] == ord(tag), (self.at, tag)
        self.at += 1
        return tuple(self.number() for _ in range(fields))

    def mask(self):
        return sum(self.number() << (64 * j) for j in range(self.words))

    def grouped(self, tag, counts):
        ordered = []
        for i in range(len(counts)):
            index, _ = self.event(tag, 2)
            mask = self.mask()
            assert index == i and mask in counts
            ordered.append((mask, counts.pop(mask)))
        return ordered

    def check(self, result):
        support, nodes, slots, edges, _ = self.event("H", 5)
        assert (support, nodes, edges) == (1, result["nodes"], result["edges"])
        # A completed state can occur at several physical targets. A child
        # contributes to a parent once even if multiple targets admit it.
        index = defaultdict(list)
        states = []
        products = peak = largest = 0
        while self.data[self.at] == ord("P"):
            clade, arity, size = self.event("P", 3)
            self.words = (size + 63) // 64
            largest = max(largest, size)
            members = [self.number() for _ in range(size)]
            assert size and len(set(members)) == size
            prefix = [((1 << size) - 1, 1)]
            for pos in range(arity):
                position, child_clade = self.event("S", 2)
                assert position == pos
                owners = defaultdict(int)
                for i, parent in enumerate(members):
                    node, n = self.event("I", 2)
                    assert parent == node and n
                    slots -= 1
                    edges -= n
                    for _ in range(n):
                        child = self.number()
                        assert index[child]
                        for k in index[child]:
                            owners[k] |= 1 << i
                projected = Counter()
                for _ in range(len(owners)):
                    k, _gate = self.event("O", 2)
                    owner = self.mask()
                    assert owner == owners.pop(k) and states[k][0] == child_clade
                    projected[owner] += states[k][1]
                choices = self.grouped("C", projected)
                joined = Counter()
                seen = {}
                for i, (a, x) in enumerate(prefix):
                    for j, (b, y) in enumerate(choices):
                        start = self.at
                        assert self.event("T", 2) == (i, j)
                        mask = self.mask()
                        assert mask == a & b
                        products += 1
                        if mask:
                            joined[mask] += x * y
                        # Save two distinct, same-sized records producing the
                        # same mask in the same slot for a substitution test.
                        if self.edits is None:
                            key = (mask, self.at - start)
                            if key in seen:
                                self.edits = seen[key], (start, self.at)
                            seen[key] = (start, self.at)
                prefix = self.grouped("B", joined)
                peak = max(peak, len(prefix))
            if arity == 1:  # The UA accepts the final union.
                assert len(prefix) == size == 1
                break
            for mask, value in prefix:
                k, _gate = self.event("D", 2)
                assert k == len(states) and self.mask() == mask
                states.append((clade, value))
                while mask:
                    bit = mask & -mask
                    index[members[bit.bit_length() - 1]].append(k)
                    mask -= bit
        assert slots == edges == 0 and len(index) == nodes - 1
        assert str(prefix[0][1]) == result["distinct_topologies"]
        _, ns, np, gates, maximum, parents = self.event("Z", 6)
        assert self.at == len(self.data)
        assert (ns, np, maximum, parents) == (len(states), products, peak, largest)
        assert (ns, np, gates, maximum, parents) == tuple(result[k] for k in PROFILE[-5:])


def run(tool, op, source, out, *options, reject=0):
    target = "--result" if op.startswith("verify-") else "--out"
    command = [tool, op, "--source", source, target, out, *options]
    reply = subprocess.run(command, stdin=subprocess.DEVNULL, capture_output=True, timeout=150)
    assert reply.returncode == reject, (command, reply.returncode, reply.stderr[-1000:])
    if reject:
        if target == "--out":
            assert not (out / "RESULT.json").exists(), out
        return
    metrics = json.loads(reply.stdout)
    assert metrics["complete"] is True and metrics["operation"] == op
    return metrics


def corruptions(tool, source, out, trace):
    (a, b), (c, d) = trace.edits
    src = trace.data
    assert b - a == d - c and src[a:b] != src[c:d]
    path = out / "transitions.bin"
    for replacement in (b"", src[a:b] * 2, src[c:d]):
        path.write_bytes(src[:a] + replacement + src[b:])
        try:
            run(tool, "verify-count", source, out, *PROOF, reject=2)
        finally:
            path.write_bytes(src)
    run(tool, "verify-count", source, out, *PROOF)


def proof(tool, source, out, profile, *identity):
    before = digest(source)
    metrics = run(tool, "count-topologies", source, out, *identity, *PROOF)
    replay = run(tool, "verify-count", source, out, *identity, *PROOF)
    result = json.loads((out / "RESULT.json").read_bytes())
    assert result["complete"] is True and result["support"] is True
    assert result["proof"] == "L3B2v1"
    assert result["source_sha256"] == digest(source) == before
    trace = Trace(out / "transitions.bin")
    trace.check(result)
    if out.name == "overlap":
        corruptions(tool, source, out, trace)
    profile.writerow([out.name, *(result[k] for k in PROFILE), len(trace.data),
                      *(record[k] for record in (metrics, replay) for k in METRICS)])
    print(f"{out.name}  states={result['states']}  peak={result['max_prefix']}  "
          f"products={result['products']}  proof_bytes={len(trace.data)}", flush=True)
    return result


def query(tool, source, out, total, *, require=(), contains=None, samples=0,
          seed=713, identity=()):
    args = list(identity)
    for mask in require:
        args.extend(("--require", f"{mask:x}"))
    if contains is not None:
        path = out.parent / (out.name + ".clades")
        path.write_text("".join(f"{m:x}\n" for m in sorted(contains, reverse=True)))
        args.extend(("--contains", path))
    if samples:
        args.extend(("--samples", str(samples), "--seed", str(seed)))
    run(tool, "query-topologies", source, out, *args)
    run(tool, "verify-query", source, out, *args)
    result = json.loads((out / "RESULT.json").read_bytes())
    assert result["distinct_topologies"] == str(total), (out, total, result)
    assert result["complete"] is True and result["source_sha256"] == digest(source)
    assert result["exact_membership"] is (contains is not None)
    assert result["leaf_identity"] == ("node-id" if identity else "name")
    assert result["samples_requested"] == samples and (not samples or result["seed"] == seed)
    conditions = list(require) if contains is None else sorted(contains, reverse=True)
    assert result["conditions"] == len(conditions)
    assert (out / "conditions.tsv").read_text() == "".join(f"{m:x}\n" for m in conditions)
    table = out / "samples.tsv"
    draws = []
    if table.exists():
        for i, line in enumerate(table.read_text(encoding="ascii").splitlines()):
            index, text = line.split("\t")
            assert index == str(i), (out, line)
            fields = text.split(",") if text else []
            assert all(re.fullmatch("[1-9a-f][0-9a-f]*", s) for s in fields)
            tree = frozenset(int(s, 16) for s in fields)
            assert len(tree) == len(fields) and tree.issuperset(require)
            if contains is not None:
                assert tree == contains
            draws.append(tree)
    assert len(draws) == result["samples"] == (samples if total else 0), (out, len(draws))
    return draws


def binary_draws(seed, n):
    """Independent SplitMix64 rejection stream for an equiprobable two-way sum."""
    mask = (1 << 64) - 1
    while n:
        seed = (seed + 0x9E3779B97F4A7C15) & mask
        x = ((seed ^ (seed >> 30)) * 0xBF58476D1CE4E5B9) & mask
        x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & mask
        pick = (x ^ (x >> 31)) & 3
        if pick < 2:
            yield pick
            n -= 1


def tiny(tool, root, profile):
    tips = {0: b"c", 1: b"a", 2: b"b"}
    source = root / "star.pb"
    source.write_bytes(protobuf(tips, {3: ((0,), (1,), (2,)), 4: ((3,),)}))
    proof(tool, source, root / "star", profile)
    stars = query(tool, source, root / "empty", 1, contains=set(), samples=3)
    assert stars == [frozenset()] * 3
    query(tool, source, root / "refinement", 0, require=(3,), samples=1)

    # Two boxes of four trees each share the tree with two cherries.
    parents = [((0, 1), (0, 1)), ((1, 2), (1, 2))]
    tips, nodes = boxes(parents)
    source = root / "overlap.pb"
    source.write_bytes(protobuf(tips, nodes, reorder=True))
    proof(tool, source, root / "overlap", profile)
    check_result(root / "overlap", source, explicit(tips, nodes), tips, True)
    cherries = (0, 3, 5)
    expected = {frozenset({7, 56, cherries[i], cherries[j] << 3} - {0})
                for p in parents for i, j in product(*p)}
    assert len(expected) == 7
    for i, need in enumerate([(), (3,), (3, 40), (3, 5), (9,), (7, 56, 5)]):
        allowed = {tree for tree in expected if tree.issuperset(need)}
        draws = query(tool, source, root / f"require-{i}", len(allowed), require=need, samples=256)
        assert set(draws) == allowed
    # Missing a mandatory clade, incompatible but noncrossing choices, and
    # every displayed topology. Matching a strict superset cannot earn credit.
    candidates = [{7}, {7, 56, 5}, {7, 56, 40}, *sorted(expected, key=sorted)]
    for i, tree in enumerate(candidates):
        query(tool, source, root / f"contains-{i}", int(tree in expected), contains=tree)
    for i, masks in enumerate([("0",), ("1",), ("3f",), ("7f",), ("3", "3"), ("xyz",)]):
        options = [token for m in masks for token in ("--require", m)]
        run(tool, "query-topologies", source, root / f"invalid-{i}", *options, reject=2)
    sample = root / "require-0/samples.tsv"
    original = sample.read_bytes()
    sample.write_bytes(original.split(b"\n", 1)[1])
    try:
        run(tool, "verify-query", source, sample.parent, "--samples", "256", "--seed", "713",
            reject=2)
    finally:
        sample.write_bytes(original)

    # The two trees have route weights 129:1. An exact topology sampler
    # must choose at the one live binary sum with weights 1:1 instead.
    tips, nodes = boxes([((0,), (0,))] * 129 + [((1,), (1,))])
    source = root / "skew.pb"
    source.write_bytes(protobuf(tips, nodes))
    proof(tool, source, root / "skew", profile)
    check_result(root / "skew", source, explicit(tips, nodes), tips, True)
    for seed in (0, 511):
        draws = query(tool, source, root / f"skew-{seed}", 2, samples=256, seed=seed)
        bits = list(binary_draws(seed, 256))
        assert set(draws) == {frozenset({7, 56}), frozenset({3, 7, 24, 56})}
        assert [x == draws[0] for x in draws] == [x == bits[0] for x in bits]


def stress(tool, root, profile):
    # Parent i allows a cherry in every region except i. Intersections
    # generate every nonempty subset of the n parents. Only the all-cherry
    # tree is absent from the union of the n boxes.
    for n in (4, 8, 12, 16):
        tips, nodes = boxes([[(0,) if i == j else (0, 1) for i in range(n)] for j in range(n)])
        out = root / f"prefix-{n}"
        source = out.with_suffix(".pb")
        source.write_bytes(protobuf(tips, nodes))
        total, routes = 2**n - 1, n * 2 ** (n - 1)
        rows = {7 << (3 * i): (total, routes) for i in range(n)}
        rows.update({3 << (3 * i): (2 ** (n - 1) - 1, (n - 1) * 2 ** (n - 2))
                     for i in range(n)})
        result = proof(tool, source, out, profile)
        check_result(out, source, (total, routes, rows), tips, True)
        assert result["max_prefix"] == total and result["states"] == 6 * n + total
        assert result["products"] == 7 * n + 2 * total + 1
    run(tool, "count-topologies", source, root / "limited", *PROOF, "--work", "100000",
        reject=3)

    # Same 1,920-tip case as B1. Observe high bits, including a cherry
    # spanning a word boundary. More than one physical star has the same tree.
    n = 640
    tips, nodes = boxes([[(0, 1, 4)] * n])
    source = root / "large.pb"
    source.write_bytes(protobuf(tips, nodes))
    out = root / "large"
    result = proof(tool, source, out, profile)
    assert result["routes"] == str(3**n) and result["distinct_topologies"] == str(2**n)
    required = (3, 3 << 63, 3 << (3 * (n - 1)))
    draws = query(tool, source, root / "large-filter", 2 ** (n - 3), require=required, samples=3)
    base = {7 << (3 * i) for i in range(n)}
    optional = {3 << (3 * i) for i in range(n)}
    assert all(base <= tree <= base | optional for tree in draws)
    query(tool, source, root / "large-member", 1, contains=draws[0])


def production(tool, root, profile, base):
    pins = json.loads((ORACLES / "counts.json").read_bytes())
    manifest = ORACLES.parents[1] / "publication/benchmark-a1-b1.sha256"
    hashes = {path: h for h, path in (line.split() for line in manifest.read_text().splitlines())}
    rows = 0
    for tag in ("full", "merged", "optimized"):
        pin = pins[tag]
        mode = NODE_IDS if pin["tips_by"] == "node_id" else ()
        source, out = base / pin["file"], root / tag
        assert digest(source) == pin["sha256"]
        result = proof(tool, source, out, profile, *mode)
        assert result["distinct_topologies"] == str(pin["distinct_topologies"])
        assert result["routes"] == str(pin["raw"]["routes"])
        assert result["proper_clades"] == pin["proper_clades"]
        table = out / "support.tsv"
        assert digest(table) == hashes[tag + "/support.tsv"]
        support = {}
        for row in table.read_text().splitlines():
            mask, numerator, _ = row.split("\t")
            support[int(mask, 16)] = int(numerator)
        assert len(support) == result["proper_clades"]
        rows += len(support)
        required = max(m for m, n in support.items() if n < pin["distinct_topologies"])
        draws = query(tool, source, root / (tag + "-filter"), support[required],
                      require=(required,), samples=1, identity=mode)
        assert draws[0] <= support.keys()
        query(tool, source, root / (tag + "-member"), 1, contains=draws[0], identity=mode)
    assert rows == 10_824


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or not __debug__:
        sys.exit("usage: python3 -B dag_queries.py LARCH3 NEW_WORK_DIR [LARCH_DATA]")
    binary = Path(sys.argv[1]).resolve(strict=True)
    work = Path(sys.argv[2]).resolve()
    work.mkdir()
    with (work / "profiles.tsv").open("w") as log:
        writer = csv.writer(log, delimiter="\t", lineterminator="\n")
        writer.writerow(["case", *PROFILE, "proof_bytes", *METRICS, *("verify_" + k for k in METRICS)])
        tiny(binary, work, writer)
        stress(binary, work, writer)
        if len(sys.argv) == 4:
            production(binary, work, writer, Path(sys.argv[3]).resolve(strict=True))
    print("B2 DAG proofs, conditional counts, samples and membership passed")
