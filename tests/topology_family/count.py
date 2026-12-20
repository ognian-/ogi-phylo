"""Verify count-topologies using explicit trees and optional pinned research oracles.

python3 -B tests/topology_family/count.py LARCH3 NEW_WORK_DIR [LARCH_DATA]
"""

import gzip
import json
import random
import re
import struct
import subprocess
import sys
from collections import Counter
from functools import cache
from hashlib import sha256
from itertools import product
from pathlib import Path
from time import perf_counter


ORACLES = Path(__file__).resolve().parents[2] / "docs/topology-count"
NODE_IDS = ("--leaf-identity", "node-id")


def varint(n):
    out = bytearray()
    while n >= 128:
        out.append(128 | (n & 127))
        n >>= 7
    out.append(n)
    return bytes(out)


def message(tag, data):
    return varint(tag * 8 + 2) + varint(len(data)) + data


def protobuf(tips, nodes, *, reorder=False, mutations=False):
    """Write just the physical nodes, slots, edge records and a one-site reference."""
    def integer(tag, n):
        if not n and not reorder:  # Exercise omitted parent, child, slot and node zero.
            return b""
        return varint(tag * 8) + varint(n)

    records = [message(3, b"ref"), message(4, b"A")]
    for v in (*tips, *nodes):
        names = tips.get(v, ())
        if isinstance(names, bytes):
            names = (names,)
        row = integer(1, v) + b"".join(message(2, name) for name in names)
        records.append(message(2, row))
    edge = 0
    for parent, slots in nodes.items():
        for side, choices in enumerate(reversed(slots) if reorder else slots):
            for child in choices:
                edge += 1
                data = integer(1, edge) + integer(2, parent) + integer(3, side) + integer(4, child)
                if mutations:
                    data += b"\x35" + struct.pack("<f", edge / 2)
                    if child in tips and edge % 2:
                        data += message(5, integer(1, 1) + integer(2, 0) + integer(3, 1))
                records.append(message(1, data))
    if reorder:
        random.Random(147).shuffle(records)
    return b"".join(records)


def explicit(tips, nodes):
    """Retain route multiplicity, then forget it by hashing unordered rooted trees."""
    keys = tips if all(tips.values()) else {v: v for v in tips}
    rank = {v: 1 << i for i, v in enumerate(sorted(keys, key=keys.get))}
    (ua,) = nodes.keys() - {v for slots in nodes.values() for row in slots for v in row}
    (roots,) = nodes[ua]

    @cache
    def trees(v):
        if v in tips:
            return [rank[v]]
        slots = [[tree for c in row for tree in trees(c)] for row in nodes[v]]
        return [frozenset(children) for children in product(*slots)]

    displays = Counter(tree for r in roots for tree in trees(r))
    marked, routes = Counter(), Counter()
    universe = (1 << len(tips)) - 1

    def visit(t, n):
        if isinstance(t, int):
            return t
        mask = 0
        for child in t:
            part = visit(child, n)
            assert not mask & part
            mask |= part
        if mask != universe:
            marked[mask] += 1
            routes[mask] += n
        return mask

    for tree, multiplicity in displays.items():
        assert visit(tree, multiplicity) == universe
    return len(displays), displays.total(), {m: (marked[m], routes[m]) for m in marked}


def boxes(parents):
    """Each parent permits a product of local choices on disjoint three-tip regions."""
    tips = {i: f"t{i:05d}".encode() for i in range(3 * len(parents[0]))}
    nodes = {}

    def add(*slots):
        v = len(tips) + len(nodes)
        nodes[v] = slots
        return v

    @cache
    def choice(i, k):
        a, b, c = range(3 * i, 3 * i + 3)
        if k in (0, 4):  # Two distinct physical stars.
            return add((a,), (b,), (c,))
        x, y, z = [(a, b, c), (a, c, b), (b, c, a)][k - 1]
        return add((add((x,), (y,)),), (z,))

    roots = []
    for parent in parents:
        roots.append(add(*(tuple(choice(i, k) for k in row) for i, row in enumerate(parent))))
    add(tuple(roots))
    return tips, nodes


def check_result(out, source, expected, tips, support):
    distinct, routes, rows = expected
    result = json.loads((out / "RESULT.json").read_bytes())
    assert result["complete"] is True and result["support"] is support, out
    assert result["source_sha256"] == sha256(source.read_bytes()).hexdigest(), out
    names = any(tips.values())
    assert result["leaf_identity"] == ("name" if names else "node-id"), out
    order = [label.decode() for label in sorted(tips.values())] if names else sorted(tips)
    assert result["mask_order"] == order, out
    assert result["distinct_topologies"] == str(distinct) and result["routes"] == str(routes), out
    for key, n in (("leaves", len(tips)), ("proper_clades", len(rows))):
        assert type(result[key]) is int and result[key] == n, (out, key, result[key], n)
    table = out / "support.tsv"
    if support:
        seen = set()
        for line in table.read_text(encoding="ascii").splitlines():
            token, top, raw = line.split("\t")
            assert re.fullmatch("[0-9a-f]+", token), (out, token)
            mask = int(token, 16)
            assert mask in rows and mask not in seen, (out, token)
            assert (top, raw) == tuple(map(str, rows[mask])), (out, line, rows[mask])
            seen.add(mask)
        assert seen == rows.keys(), (out, len(seen), len(rows))
    else:
        assert not table.exists(), out


class Suite:
    def __init__(self, binary, work):
        self.binary = binary.resolve(strict=True)
        self.work = work.resolve()
        self.work.mkdir()
        self.calls = 0

    def invoke(self, name, source, *args, failure=False, verify=False):
        if isinstance(source, bytes):
            path = self.work / (name + ".pb")
            path.write_bytes(source)
            source = path
        out = self.work / name
        command, target = ("verify-count", "--result") if verify else ("count-topologies", "--out")
        argv = [self.binary, command, "--source", source, target, out, *args]
        before = sha256(source.read_bytes()).digest()
        start = perf_counter()
        reply = subprocess.run(argv, capture_output=True, stdin=subprocess.DEVNULL, timeout=150)
        elapsed = perf_counter() - start
        self.calls += 1
        assert (reply.returncode > 0 if failure else reply.returncode == 0), (
            argv, reply.returncode, reply.stderr[-1000:], reply.stdout[-500:]
        )
        assert sha256(source.read_bytes()).digest() == before, f"{source} changed"
        return out, elapsed

    def reject(self, name, source, *args):
        out, _ = self.invoke(name, source, *args, failure=True)
        assert not (out / "RESULT.json").exists(), out

    def check(self, name, source, expected, tips, *args, support=True):
        if support:
            args += ("--support",)
        out, elapsed = self.invoke(name, source, *args)
        if isinstance(source, bytes):
            source = self.work / (name + ".pb")
        check_result(out, source, expected, tips, support)
        self.invoke(name, source, *args, verify=True)
        return elapsed


def corruptions(suite):
    source = suite.work / "names.pb"
    # Even alternative encodings with identical counts must bind to their own bytes.
    suite.invoke("names", suite.work / "scores.pb", "--support", verify=True, failure=True)
    suite.invoke("names", source, verify=True, failure=True)
    suite.invoke("numeric", suite.work / "numeric.pb", "--support", verify=True, failure=True)
    for filename in ("RESULT.json", "support.tsv"):
        path = suite.work / "names" / filename
        original = path.read_bytes()
        if filename == "support.tsv":
            changed = b"6\t2\t2\n"  # Looks plausible, but only one distinct tree has this cherry.
        else:
            result = json.loads(original)
            result["routes"] = "2"
            changed = json.dumps(result).encode()
        assert changed != original
        path.write_bytes(changed)
        suite.invoke("names", source, "--support", verify=True, failure=True)
        path.write_bytes(original)


def small(suite):
    tips = {0: b"z", 1: b"A", 7: b"A1", 10: "β".encode()}
    # A star and two differently ordered physical realizations of one cherry.
    nodes = {9: ((0,), (7,)), 8: ((9,), (1,), (10,)), 2: ((1,), (10,), (9,)),
             5: ((1,), (7,), (10,), (0,)), 6: ((8, 5, 2),)}
    expected = explicit(tips, nodes)
    assert expected == (2, 3, {6: (1, 2)})
    data = protobuf(tips, nodes)
    suite.check("names", data, expected, tips)
    suite.check("totals", data, expected, tips, "--max-limbs", "1",
                "--work", "1000000000", "--memory-mib", "128", support=False)
    suite.check("scores", protobuf(tips, nodes, mutations=True), expected, tips)
    ids = {v: () for v in tips}
    suite.check("numeric", protobuf(ids, nodes), explicit(ids, nodes), ids, *NODE_IDS)

    # Give the UA ID zero, change internal IDs, reorder slots and shuffle wire records.
    rename = {v: (0 if v == 6 else 2000 - v) for v in (*tips, *nodes)}
    labels = {rename[v]: label for v, label in tips.items()}
    changed = {rename[v]: tuple(tuple(rename[c] for c in row) for row in slots)
               for v, slots in nodes.items()}
    suite.check("ua-zero", protobuf(labels, changed), expected, labels)
    zipped = suite.work / "reordered.pb.gz"
    zipped.write_bytes(gzip.compress(protobuf(labels, changed, reorder=True), mtime=0))
    suite.check("reordered", zipped, expected, labels)

    out = suite.work / "names"
    snapshot = {p: p.read_bytes() for p in out.iterdir()}
    suite.invoke("names", suite.work / "numeric.pb", *NODE_IDS, failure=True)
    assert {p: p.read_bytes() for p in out.iterdir()} == snapshot
    corruptions(suite)
    (suite.work / "existing").mkdir()
    suite.reject("existing", data)
    suite.reject("work", data, "--work", "1")
    suite.reject("unknown", data, "--leaf-identity", "auto-repair")

    cases = {
        "correlated": [((0,), (0,)), ((1,), (1,))],
        "covered": [((0, 1), (0,)), ((0,), (0,)), ((1,), (0,))],
        "partial": [((0, 1), (0, 1)), ((1, 2), (1, 2))],
        # Singleton owner masks 2 and 8 probe the same initial hash bucket.
        "collision": [((k,), (k,)) for k in range(4)],
        # Only the last of 130 owners admits the last combination.
        "many-owners": [((0,), (0,))] * 129 + [((1,), (1,))],
    }
    rng = random.Random(323)
    for i in range(48):
        width = rng.randint(2, 4)
        cases[f"seed-{i}"] = [
            [rng.sample(range(5), rng.randint(1, 4)) for _ in range(width)]
            for _ in range(rng.randint(1, 7))
        ]
    for name, parents in cases.items():
        tips, nodes = boxes(parents)
        expected = explicit(tips, nodes)
        suite.check(name, protobuf(tips, nodes, reorder=True), expected, tips)


def malformed(suite):
    tips = {0: b"a", 1: b"b", 2: b"c"}
    plain = {3: ((0,), (1,), (2,)), 4: ((3,),)}
    star = protobuf(tips, plain)
    suite.check("star", star, (1, 1, {}), tips)
    suite.reject("truncated", star[:-1])
    suite.reject("no-names", protobuf(dict.fromkeys(tips, ()), plain))
    suite.reject("names-as-ids", star, *NODE_IDS)
    suite.reject("duplicate", protobuf(tips | {1: b"a"}, plain))
    suite.reject("condensed", protobuf(tips | {1: (b"b", b"d")}, plain))
    mixed = protobuf(tips | {1: ()}, plain)
    suite.reject("mixed", mixed)
    suite.reject("mixed-ids", mixed, *NODE_IDS)
    suite.reject("disconnected", protobuf(tips | {7: b"d"}, plain))
    for name, nodes in {
        "repairable": {3: ((0, 1), (2,)), 4: ((3,),)},
        "overlap": {3: ((0,), (1,)), 4: ((3,), (1,), (2,)), 5: ((4,),)},
        "nonuniform": {3: ((0,), (1,)), 4: ((1,), (2,)), 5: ((3, 4),)},
        "repeated-child": {3: ((0, 0), (1,), (2,)), 4: ((3,),)},
        "unary": plain | {5: ((4,),)},
        "missing-ua": {3: plain[3]},
        "cycle": {3: ((0,), (4,)), 4: ((1,), (2,), (3,)), 5: ((4,),)},
    }.items():
        suite.reject(name, protobuf(tips, nodes), "--support")


def large(suite):
    # Each region displays two stars and one cherry. The parent chooses
    # independently across regions, so no exponential enumeration is needed.
    n = 640
    tips, nodes = boxes([[(0, 1, 4)] * n])
    data = protobuf(tips, nodes)
    rows = {}
    for i in range(n):
        rows[7 << (3 * i)] = (2**n, 3**n)
        rows[3 << (3 * i)] = (2 ** (n - 1), 3 ** (n - 1))
    expected = 2**n, 3**n, rows
    suite.check("large", data, expected, tips)
    source = suite.work / "large.pb"
    suite.check("large-count", source, expected, tips, support=False)
    suite.reject("limbs", source, "--max-limbs", "1")
    suite.reject("memory", source, "--memory-mib", "1", "--support")


def tip_labels(source, fields):
    """Reconstruct the physical tip IDs and name bytes for the reported mask order."""
    data = source.read_bytes()
    if data.startswith(b"\x1f\x8b"):
        data = gzip.decompress(data)
    parents, labels = set(), {}
    for tag, record in fields(data):
        if tag == 1:
            parents.add(next((v for k, v in fields(record, edge=True) if k == 2), 0))
        elif tag == 2:
            row = dict(fields(record))
            labels[row.get(1, 0)] = row.get(2, b"")
    return {i: name for i, name in labels.items() if i not in parents}


def production(suite, base):
    # audit() compares against the independent signed inclusion-exclusion
    # and physical-route oracles, and enumerates all displays of the full case.
    sys.path.insert(0, str(ORACLES))
    import experiment

    pins = json.loads((ORACLES / "counts.json").read_bytes())
    total = 0
    for tag in ("full", "merged", "optimized"):
        record, table = experiment.audit(tag, base)
        assert record == pins[tag], f"{tag} differs from pinned results"
        rows = {}
        for line in table.splitlines():
            bits, top, raw, _folded = line.split("\t")
            rows[int(bits, 16)] = int(top), int(raw)
        assert len(rows) == record["proper_clades"]
        total += len(rows)
        expected = record["distinct_topologies"], record["raw"]["routes"], rows
        source = base / record["file"]
        mode = NODE_IDS if record["tips_by"] == "node_id" else ()
        if mode:
            suite.reject("optimized-unnamed", source)
        tips = tip_labels(source, experiment.WIRE["fields"])
        assert len(tips) == record["tips"]
        args = (source, expected, tips, *mode)
        elapsed = suite.check(tag + "-count", *args, support=False)
        support = suite.check(tag, *args)
        print(f"{tag}  trees={expected[0]}  routes={expected[1]}  rows={len(rows)}  "
              f"count={elapsed:.3f}s  count+support={support:.3f}s", flush=True)
    assert total == 10_824


if __name__ == "__main__":
    if len(sys.argv) not in (3, 4) or not __debug__:
        sys.exit("usage: python3 -B tests/topology_family/count.py LARCH3 NEW_WORK_DIR [LARCH_DATA]")
    run = Suite(Path(sys.argv[1]), Path(sys.argv[2]))
    small(run)
    malformed(run)
    large(run)
    if len(sys.argv) == 4:
        production(run, Path(sys.argv[3]).resolve(strict=True))
    print(f"count-topologies passed {run.calls} invocations")
