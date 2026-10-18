#!/usr/bin/env python3
"""Actual native bytes + binary maps, with an independent tiny state oracle."""
import argparse
from io import BytesIO
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from generate_workloads import integer, message, varint
from benchmark_sampling import check_virtual_reservations

PARENTS = (0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4, 5, 5)
CHILDREN = (1, 2, 6, 7, 8, 3, 4, 8, 6, 7, 5, 6, 7)
CLADES = (0, 0, 0, 1, 2, 0, 0, 1, 0, 1, 0, 0, 1)
STATES = ((0, 1, 2, 3), (1, 1, 2, 3), (1, 1, 2, 3), (1, 2, 2, 3),
          (1, 3, 2, 3), (1, 2, 2, 3), (3, 1, 2, 0), (1, 3, 0, 3), (2, 1, 2, 3))
MASK = (1 << 64) - 1
GOLDEN = 0x9E3779B97F4A7C15


def native_fixture(reordered=False):
    order = (5, 2, 7, 1, 8, 0, 6, 4, 3) if reordered else tuple(range(9))
    ids = [900007 + n * 104729 for n in order]
    result = BytesIO()
    for edge in (reversed(range(13)) if reordered else range(13)):
        parent, child = PARENTS[edge], CHILDREN[edge]
        encoded = integer(1, 8000011 + edge * 130363) + integer(2, ids[parent])
        encoded += integer(3, CLADES[edge]) + integer(4, ids[child])
        changes = [(4, [])] + [(p + 1, [STATES[child][p]]) for p in reversed(range(3))
                                 if STATES[parent][p] != STATES[child][p]]
        changes += [(4, [STATES[child][3], (STATES[child][3] + 1) % 4])]
        for position, alleles in changes:
            mutation = integer(1, position) + integer(2, STATES[parent][position - 1])
            mutation += message(3, b"".join(varint(a) for a in alleles)) + message(5, b"c\x00h")
            encoded += message(5, mutation)
        encoded += varint(6 << 3 | 5) + struct.pack("<f", -0.0 if edge == 0 else float(edge + 1))
        result.write(message(1, encoded))
    for n in range(9):
        encoded = integer(1, ids[n])
        if n >= 6:
            encoded += message(2, b"alias" if n < 8 else b"binary\x00" + bytes(range(256)) * 67)
        result.write(message(2, encoded))
    result.write(message(3, b"ref\x00x") + message(4, b"ACGT"))
    return result.getvalue(), ids


def fields(data):
    def read_varint(position):
        value = shift = 0
        while position < len(data) and shift < 70:
            byte = data[position]
            position += 1
            value |= (byte & 127) << shift
            if byte < 128:
                return value, position
            shift += 7
        raise ValueError("truncated/oversized protobuf varint")
    position = 0
    while position < len(data):
        key, position = read_varint(position)
        field, kind = key >> 3, key & 7
        if not field:
            raise ValueError("invalid protobuf field")
        if kind == 0:
            value, position = read_varint(position)
        elif kind == 2:
            count, position = read_varint(position)
            value = data[position:position + count]
            position += count
        elif kind in (1, 5):
            count = 8 if kind == 1 else 4
            value = data[position:position + count]
            position += count
        else:
            raise ValueError("unsupported protobuf wire kind")
        if position > len(data):
            raise ValueError("truncated protobuf field")
        yield field, value


def parse_native(path):
    nodes, edges, reference_id, reference = {}, [], b"", b""
    for field, value in fields(path.read_bytes()):
        if field == 1:
            edge = {"mutations": []}
            for nested, data in fields(value):
                if nested == 5:
                    mutation = dict(fields(data))
                    packed = mutation.get(3, b"")
                    # These independent fixtures use only single-byte A/C/G/T.
                    if not isinstance(packed, bytes) or any(v > 3 for v in packed):
                        raise ValueError("unexpected packed allele")
                    edge["mutations"].append((mutation.get(1, 0), mutation.get(2, 0), tuple(packed), mutation.get(5, b"")))
                else:
                    edge[nested] = data
            edges.append(edge)
        elif field == 2:
            node = dict(fields(value))
            if node[1] in nodes:
                raise ValueError("duplicate native node")
            nodes[node[1]] = node.get(2)
        elif field == 3:
            reference_id = value
        elif field == 4:
            reference = value
    outgoing = {n: [] for n in nodes}
    incoming = {n: [] for n in nodes}
    for i, edge in enumerate(edges):
        outgoing[edge[2]].append(i)
        incoming[edge[4]].append(i)
    roots = [n for n in nodes if not incoming[n]]
    if len(roots) != 1:
        raise ValueError("native graph needs one root")
    states = {roots[0]: tuple(b"ACGT".index(bytes([base])) for base in reference)}
    pending = set(range(len(edges)))
    while pending:
        ready = [e for e in pending if edges[e][2] in states]
        if not ready:
            raise ValueError("cycle or unreachable native graph")
        for i in ready:
            edge = edges[i]
            state = list(states[edge[2]])
            for position, _, alleles, _ in edge["mutations"]:
                state[position - 1] = alleles[0] if alleles else 0
            if edge[4] in states and states[edge[4]] != tuple(state):
                raise ValueError("inconsistent inherited state")
            states[edge[4]] = tuple(state)
            pending.remove(i)
    return {"nodes": nodes, "edges": edges, "outgoing": outgoing, "incoming": incoming,
            "states": states, "root": roots[0], "reference_id": reference_id, "reference": reference}


def read_map(path):
    data = path.read_bytes()
    if len(data) < 40 or data[:8] != b"OGISMAP1":
        raise ValueError("invalid provenance magic")
    seed, sample_id, nodes, edges = struct.unpack_from("<4Q", data, 8)
    if len(data) != 40 + 8 * (nodes + edges):
        raise ValueError("invalid provenance length")
    values = struct.unpack_from(f"<{nodes + edges}Q", data, 40)
    return seed, sample_id, values[:nodes], values[nodes:]


def exact_projection(source, candidate, mapping):
    seed, sample_id, node_map, edge_map = mapping
    source_nodes = sorted(source["nodes"])
    assert sorted(candidate["nodes"]) == list(range(len(node_map)))
    assert len(set(node_map)) == len(node_map) and len(set(edge_map)) == len(edge_map)
    assert source_nodes[node_map[candidate["root"]]] == source["root"]
    assert candidate["reference"] == source["reference"] and candidate["reference_id"] == source["reference_id"]
    actual_leaves = set()
    for n, original in enumerate(node_map):
        original_id = source_nodes[original]
        assert candidate["states"][n] == source["states"][original_id]
        assert candidate["nodes"][n] == source["nodes"][original_id]
        if not candidate["outgoing"][n]:
            actual_leaves.add(original_id)
        assert len(candidate["incoming"][n]) == (0 if n == candidate["root"] else 1)
    assert actual_leaves == {n for n in source_nodes if not source["outgoing"][n]}
    for i, original in enumerate(edge_map):
        edge, old = candidate["edges"][i], source["edges"][original]
        assert source_nodes[node_map[edge[2]]]==old[2] and source_nodes[node_map[edge[4]]]==old[4]
        assert edge[3] == old[3] and edge[6] == old[6] and edge["mutations"] == old["mutations"]
    # Clade coverage is exact; labels shared by two distinct leaves stay distinct.
    for n, original in enumerate(node_map):
        expected = {source["edges"][e][3] for e in source["outgoing"][source_nodes[original]]}
        actual = [candidate["edges"][e][3] for e in candidate["outgoing"][n]]
        assert set(actual) == expected and len(actual) == len(expected)
    return seed, sample_id


def metrics(stdout):
    return dict(line.split("\t", 1) for line in stdout.splitlines() if "\t" in line)


class SamplingCampaign(unittest.TestCase):
    def test_actual_exports_and_bad_evidence(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-test-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                native = directory / f"source-{int(reordered)}.pb"
                data, ids = native_fixture(reordered)
                native.write_bytes(data)
                source = parse_native(native)
                self.assertEqual(source["states"], dict(zip(ids, STATES)))
                for storage in ("chain", "cdra"):
                    for genomes in ("copied", "shared"):
                        expected = None
                        for workers in (1, 2, 4):
                            prefix = directory / f"{int(reordered)}-{storage}-{genomes}-{workers}"
                            command = [str(OPTIONS.ogi), "--format", "native", "--storage", storage, "--genomes", genomes,
                                "--workers", "1", "--sample-trees", "4", "--sample-seed", "1979", "--sample-start", "13",
                                "--sample-workers", str(workers), "--sample-job-bytes", str(16 << 20),
                                "--memory-bytes", str(128 << 20), "--sample-save-prefix", str(prefix), str(native)]
                            process = subprocess.run(command, capture_output=True, text=True, timeout=45)
                            self.assertEqual(process.returncode, 0, process.stderr)
                            values = metrics(process.stdout)
                            self.assertEqual(values["operation"], "sampling")
                            self.assertEqual(values["sampling_succeeded"], "4")
                            self.assertEqual(values["sample_workers_used"], str(workers))
                            retained = []
                            for sample_id in range(13, 17):
                                output = Path(f"{prefix}.sample-{sample_id}.pb")
                                mapping = Path(f"{prefix}.sample-{sample_id}.map")
                                self.assertEqual(exact_projection(source, parse_native(output), read_map(mapping)), (1979, sample_id))
                                verified = subprocess.run([str(OPTIONS.verifier), "--source", str(native), "--candidate", str(output),
                                    "--map", str(mapping), "--seed", "1979", "--id", str(sample_id)], capture_output=True, text=True, timeout=30)
                                self.assertEqual(verified.returncode, 0, verified.stderr)
                                self.assertEqual(metrics(verified.stdout)["verified"], "exact")
                                retained.append((output.read_bytes(), mapping.read_bytes()))
                            if expected is None:
                                expected = retained
                            self.assertEqual(retained, expected)
                        # Corrupt an otherwise valid proof: unknown node, truncated,
                        # trailing, duplicate node, seed mismatch, edge substitution.
                        output = Path(f"{prefix}.sample-13.pb")
                        mapping = Path(f"{prefix}.sample-13.map")
                        good = mapping.read_bytes()
                        variants = [good[:39], good + b"x", good[:40] + struct.pack("<Q", MASK) + good[48:],
                                    good[:48] + good[40:48] + good[56:], good[:8] + struct.pack("<Q", 1980) + good[16:]]
                        _, _, node_map, _ = read_map(mapping)
                        offset = 40 + 8 * len(node_map)
                        variants.append(good[:offset] + struct.pack("<Q", 0) + good[offset + 8:])
                        for i, bad in enumerate(variants):
                            broken = directory / f"bad-{int(reordered)}-{storage}-{genomes}-{i}.map"
                            broken.write_bytes(bad)
                            process = subprocess.run([str(OPTIONS.verifier), "--source", str(native), "--candidate", str(output),
                                "--map", str(broken), "--seed", "1979", "--id", "13"], capture_output=True, text=True, timeout=30)
                            self.assertNotEqual(process.returncode, 0)
                        # The verifier consumes the actual exported native bytes:
                        # changing a scientifically significant field with an
                        # unchanged, valid provenance map must also be rejected.
                        native_good = output.read_bytes()
                        original_weight = parse_native(output)["edges"][0][6]
                        weight_needle = b"\x35" + original_weight
                        bad_native = native_good.replace(weight_needle, b"\x35" + struct.pack("<f", 42.0), 1)
                        self.assertNotEqual(bad_native, native_good)
                        for i, damaged in enumerate((bad_native, native_good.replace(b"alias", b"other", 1))):
                            broken = directory / f"bad-native-{int(reordered)}-{storage}-{genomes}-{i}.pb"
                            broken.write_bytes(damaged)
                            process = subprocess.run([str(OPTIONS.verifier), "--source", str(native), "--candidate", str(broken),
                                "--map", str(mapping), "--seed", "1979", "--id", "13"], capture_output=True, text=True, timeout=30)
                            self.assertNotEqual(process.returncode, 0)
                        # Export paths are exclusive and the retained bytes survive.
                        process = subprocess.run(command, capture_output=True, text=True, timeout=30)
                        self.assertNotEqual(process.returncode, 0)
                        self.assertEqual(output.read_bytes(), retained[0][0])

    def test_invalid_cli(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-invalid-") as temporary:
            native = Path(temporary) / "input.pb"
            native.write_bytes(native_fixture()[0])
            for extra in (["--sample-workers", "0"], ["--sample-trees", "0"], ["--sample-job-bytes", "0"],
                          ["--sample-trees", "2", "--sample-start", str(MASK)],
                          ["--sample-trees", "4", "--memory-bytes", "1"],
                          ["--sample-trees", "2", "--dump"]):
                process = subprocess.run([str(OPTIONS.ogi), "--format", "native", *extra, str(native)],
                                         capture_output=True, text=True, timeout=30)
                self.assertNotEqual(process.returncode, 0, extra)


class SamplingHarness(unittest.TestCase):
    def test_virtual_reservations_include_planned_queue(self):
        recipe = {"count": 4}
        for queue_bytes in (16384, 32768):
            queue = {"sampling_queue_capacity": str(queue_bytes), "sampling_queue_bytes": str(queue_bytes)}
            for storage, graph_bytes in (("chain", 0), ("cdra", 20 << 30)):
                good = queue | {"virtual_arena_bytes": str(graph_bytes + queue_bytes)}
                check_virtual_reservations(good, {"storage": storage}, recipe)
                # Reject the original mistaken accounting and omitted graph
                # arenas independently; retain exact graph-arena expectations.
                for wrong in (graph_bytes, graph_bytes + queue_bytes + 1,
                              graph_bytes + queue_bytes - (4 << 30)):
                    with self.assertRaises(ValueError):
                        check_virtual_reservations(queue | {"virtual_arena_bytes": str(wrong)}, {"storage": storage}, recipe)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
