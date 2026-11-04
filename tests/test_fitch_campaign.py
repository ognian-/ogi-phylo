#!/usr/bin/env python3
"""Actual Fitch native/map bytes, independent exhaustive tiny science oracle."""
import argparse
from itertools import product
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from generate_workloads import integer, message, varint
from benchmark_fitch import check_fitch
from test_sampling_campaign import fields

STATES = ((0, 1, 2, 3, 0, 0), (2, 3, 1, 0, 3, 1),
          (0, 1, 1, 3, 0, 1), (0, 1, 1, 3, 0, 1),
          (1, 2, 1, 3, 0, 1), (1, 2, 1, 3, 0, 1))
PARENTS, CHILDREN, CLADES = (0, 1, 1, 1, 1), (1, 2, 3, 4, 5), (0, 0, 1, 2, 3)


def projection(data):
    return tuple({65: 0, 67: 1, 71: 2, 84: 3}.get(c, 0) for c in data.upper())


def native_fixture(reordered=False):
    ids = (500, 900, 200, 800, 100, 700) if reordered else tuple(range(6))
    result = bytearray()
    for edge in (reversed(range(5)) if reordered else range(5)):
        parent, child = PARENTS[edge], CHILDREN[edge]
        encoded = integer(1, 8001 + 97 * edge) + integer(2, ids[parent]) + integer(3, CLADES[edge]) + integer(4, ids[child])
        changes = [(6, [])] + [(p + 1, [STATES[child][p], (STATES[child][p] + 1) % 4]) for p in reversed(range(6))]
        for position, alleles in changes:
            encoded += message(5, integer(1, position) + integer(2, STATES[parent][position - 1])
                               + message(3, b"".join(varint(a) for a in alleles)) + message(5, b"old\x00chrom"))
        encoded += b"\x35" + struct.pack("<f", -0.0 if edge == 0 else float(edge + 1))
        result += message(1, encoded)
    for node in reversed(range(6)) if reordered else range(6):
        encoded = integer(1, ids[node])
        if node >= 2:
            encoded += message(2, b"alias" if node < 5 else b"long\x00" + bytes(range(256)) * 67)
        result += message(2, encoded)
    return bytes(result + message(3, b"ref\x00id") + message(4, b"aCgTNx"))


def parse(path):
    nodes, edges, ref_id, ref = {}, [], b"", b""
    for key, value in fields(path.read_bytes()):
        if key == 1:
            edge = {"mutations": []}
            for field, data in fields(value):
                if field == 5:
                    m = dict(fields(data))
                    packed = m.get(3, b"")
                    assert isinstance(packed, bytes) and all(v < 4 for v in packed)
                    edge["mutations"].append((m.get(1, 0), m.get(2, 0), tuple(packed), m.get(5, b"")))
                else:
                    edge[field] = data
            edges.append(edge)
        elif key == 2:
            node = dict(fields(value))
            assert node[1] not in nodes
            nodes[node[1]] = node.get(2)
        elif key == 3:
            ref_id = value
        elif key == 4:
            ref = value
    outgoing, incoming = {n: [] for n in nodes}, {n: [] for n in nodes}
    for i, edge in enumerate(edges):
        outgoing[edge[2]].append(i)
        incoming[edge[4]].append(i)
    roots = [n for n in nodes if not incoming[n]]
    assert len(roots) == 1
    root = roots[0]
    order, state = [root], {root: projection(ref)}
    for n in order:
        for e in outgoing[n]:
            child = edges[e][4]
            assert child not in state
            genome = list(state[n])
            for position, _, alleles, _ in edges[e]["mutations"]:
                genome[position - 1] = alleles[0] if alleles else 0
            state[child] = tuple(genome)
            order.append(child)
    assert len(order) == len(nodes)
    return dict(nodes=nodes, edges=edges, incoming=incoming, outgoing=outgoing, root=root, order=order,
                states=state, reference=ref, reference_id=ref_id)


def exact(source, candidate, map_path, expected_id):
    data = map_path.read_bytes()
    assert len(data) >= 48 and data[:8] == b"OGIFMAP1"
    job_id, sn, se, n, e = struct.unpack_from("<5Q", data, 8)
    assert job_id == expected_id and sn == n == len(source["nodes"]) == len(candidate["nodes"])
    assert se == e == len(source["edges"]) == len(candidate["edges"])
    assert len(data) == 48 + 8 * (n + e)
    assert struct.unpack_from(f"{n + e}Q", data, 48) == tuple(range(n)) + tuple(range(e))
    source_nodes = sorted(source["nodes"])
    assert sorted(candidate["nodes"]) == list(range(n))
    assert source_nodes[candidate["root"]] == source["root"]
    assert source["reference"] == candidate["reference"] and source["reference_id"] == candidate["reference_id"]
    reference = projection(source["reference"])
    internal = [node for node in source["order"] if node != source["root"] and source["outgoing"][node]]
    expected = {node: [] for node in source_nodes}
    total = 0
    for p, ref in enumerate(reference):
        costs, masks = {}, {}
        for node in reversed(source["order"]):
            if not source["outgoing"][node] and node != source["root"]:
                costs[node] = [0 if b == source["states"][node][p] else 10**9 for b in range(4)]
            else:
                costs[node] = [sum(min(costs[source["edges"][edge][4]][child] + (state != child) for child in range(4))
                                   for edge in source["outgoing"][node]) for state in range(4)]
            masks[node] = {b for b in range(4) if costs[node][b] == min(costs[node])}
        optimum = costs[source["root"]][ref]
        # Exhaustive, not merely a second DP implementation.
        exhaustive = 10**9
        for combination in product(range(4), repeat=len(internal)):
            assignment = dict(zip(internal, combination))
            assignment[source["root"]] = ref
            assignment.update((node, source["states"][node][p]) for node in source_nodes if not source["outgoing"][node])
            exhaustive = min(exhaustive, sum(assignment[edge[2]] != assignment[edge[4]] for edge in source["edges"]))
        assert optimum == exhaustive
        chosen = {source["root"]: ref}
        for node in source["order"]:
            if node == source["root"]:
                continue
            parent = source["edges"][source["incoming"][node][0]][2]
            chosen[node] = chosen[parent] if chosen[parent] in masks[node] else min(masks[node])
        assert sum(chosen[edge[2]] != chosen[edge[4]] for edge in source["edges"]) == optimum
        total += optimum
        for node in source_nodes:
            expected[node].append(chosen[node])
    for runtime, original in enumerate(source_nodes):
        assert candidate["states"][runtime] == tuple(expected[original])
        assert candidate["nodes"][runtime] == source["nodes"][original]
    for i, edge in enumerate(candidate["edges"]):
        # Native runtime edges retain wire order (only nodes are ID-sorted).
        old = source["edges"][i]
        assert source_nodes[edge[2]] == old[2] and source_nodes[edge[4]] == old[4]
        assert edge[3] == old[3] and edge[6] == old[6]
        a, b = expected[old[2]], expected[old[4]]
        assert edge["mutations"] == [(p + 1, x, (y,), b"") for p, (x, y) in enumerate(zip(a, b)) if x != y]
    assert total == sum(len(edge["mutations"]) for edge in candidate["edges"]) == 6


def metrics(stdout):
    return dict(line.split("\t", 1) for line in stdout.splitlines() if "\t" in line)


class FitchCampaign(unittest.TestCase):
    def test_exports_oracle_and_corruption(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fitch-") as temporary:
            directory = Path(temporary)
            sources = []
            for i in range(4):
                path = directory / f"tree-{i}.pb"
                path.write_bytes(native_fixture(bool(i % 2)))
                sources.append(path)
            for storage in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    canonical = None
                    for workers in (1, 2, 4):
                        prefix = directory / f"{storage}-{genomes}-{workers}"
                        command = [str(OPTIONS.ogi), "--fitch", "--format", "native", "--storage", storage, "--genomes", genomes,
                                   "--workers", "1", "--fitch-workers", str(workers), "--fitch-job-bytes", str(16 << 20),
                                   "--memory-bytes", str(128 << 20), "--fitch-save-prefix", str(prefix), *map(str, sources)]
                        child = subprocess.run(command, capture_output=True, text=True, timeout=60)
                        self.assertEqual(child.returncode, 0, child.stderr)
                        values = metrics(child.stdout)
                        self.assertEqual(values["operation"], "fitch")
                        self.assertEqual(values["fitch_succeeded"], "4")
                        self.assertEqual(values["fitch_workers_used"], str(workers))
                        self.assertEqual(values["fitch_score"], "24")
                        recipe = {"count": 4, "expected_leaves": 4, "tile_sites": 16,
                                  "max_active_sites": 1000000, "max_node_site_work": 1000000000,
                                  "job_bytes": 16 << 20, "aggregate_bytes": 128 << 20}
                        binding = {"inputs": [{"nodes": 6, "edges": 5} for _ in range(4)]}
                        configuration = {"storage": storage, "genomes": genomes, "fitch_workers": workers}
                        check_fitch(values, configuration, recipe, binding)
                        # Exercise exact harness bookkeeping on REAL CLI rows,
                        # including chain's nonzero borrowed-queue virtual span.
                        corruptions = {
                            "virtual_arena_bytes": int(values["virtual_arena_bytes"]) - int(values["fitch_queue_bytes"]),
                            "aggregate_reserved_bytes": int(values["aggregate_reserved_bytes"]) + 1,
                            "fitch_0_node_site_cells": int(values["fitch_0_node_site_cells"]) - 1,
                            "fitch_0_validation_score": int(values["fitch_0_validation_score"]) + 1,
                        }
                        for field, damaged in corruptions.items():
                            with self.assertRaises(ValueError, msg=field):
                                check_fitch({**values, field: str(damaged)}, configuration, recipe, binding)
                        retained = []
                        for i, source in enumerate(sources):
                            output, mapping = Path(f"{prefix}.fitch-{i}.pb"), Path(f"{prefix}.fitch-{i}.map")
                            exact(parse(source), parse(output), mapping, i)
                            verified = subprocess.run([str(OPTIONS.verifier), "--source", str(source), "--candidate", str(output),
                                                       "--map", str(mapping), "--id", str(i)], capture_output=True, text=True, timeout=30)
                            self.assertEqual(verified.returncode, 0, verified.stderr)
                            self.assertEqual(metrics(verified.stdout)["verified"], "exact_fitch_sankoff")
                            retained.append((output.read_bytes(), mapping.read_bytes()))
                        if canonical is None:
                            canonical = retained
                        self.assertEqual(retained, canonical)
                    output, mapping = Path(f"{prefix}.fitch-0.pb"), Path(f"{prefix}.fitch-0.map")
                    good = mapping.read_bytes()
                    variants = [good[:47], good + b"x", good[:8] + struct.pack("<Q", 1) + good[16:],
                                good[:48] + struct.pack("<Q", 1) + good[56:], good[:16] + struct.pack("<Q", 999) + good[24:]]
                    for i, broken in enumerate(variants):
                        bad = directory / f"bad-{storage}-{genomes}-{i}.map"
                        bad.write_bytes(broken)
                        child = subprocess.run([str(OPTIONS.verifier), "--source", str(sources[0]), "--candidate", str(output),
                                                "--map", str(bad), "--id", "0"], capture_output=True, text=True, timeout=30)
                        self.assertNotEqual(child.returncode, 0)
                    original = output.read_bytes()
                    for i, damaged in enumerate((original.replace(b"alias", b"other", 1),
                                                 original.replace(b"\x35" + struct.pack("<f", -0.0), b"\x35" + struct.pack("<f", 42.0), 1))):
                        self.assertNotEqual(original, damaged)
                        bad = directory / f"bad-native-{storage}-{genomes}-{i}.pb"
                        bad.write_bytes(damaged)
                        child = subprocess.run([str(OPTIONS.verifier), "--source", str(sources[0]), "--candidate", str(bad),
                                                "--map", str(mapping), "--id", "0"], capture_output=True, text=True, timeout=30)
                        self.assertNotEqual(child.returncode, 0)
                    child = subprocess.run(command, capture_output=True, text=True, timeout=30)
                    self.assertNotEqual(child.returncode, 0)
                    self.assertEqual(output.read_bytes(), canonical[0][0])

    def test_literal_paths_reload_and_late_map_collision(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fitch % {paths}-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            original = native_fixture()
            source.write_bytes(original)
            prefix = directory / "Fitch prefix % {success}"
            flags = [str(OPTIONS.ogi), "--fitch", "--format", "native", "--storage", "chain",
                     "--genomes", "shared", "--workers", "1", "--fitch-workers", "1",
                     "--fitch-job-bytes", str(16 << 20), "--memory-bytes", str(128 << 20)]
            child = subprocess.run([*flags, "--fitch-save-prefix", str(prefix), str(source)],
                                   capture_output=True, text=True, timeout=30)
            self.assertEqual(child.returncode, 0, child.stderr)
            self.assertEqual(metrics(child.stdout)["fitch_succeeded"], "1")
            output, mapping = Path(f"{prefix}.fitch-0.pb"), Path(f"{prefix}.fitch-0.map")
            self.assertEqual(set(directory.glob(prefix.name + ".*")), {output, mapping})
            exact(parse(source), parse(output), mapping, 0)
            retained = {path: path.read_bytes() for path in (output, mapping)}
            reloaded = subprocess.run([str(OPTIONS.ogi), "--format", "native", "--validate", str(output)],
                                      capture_output=True, text=True, timeout=30)
            self.assertEqual(reloaded.returncode, 0, reloaded.stderr)
            self.assertEqual(metrics(reloaded.stdout)["semantic_validation"], "pass")
            self.assertEqual({path: path.read_bytes() for path in retained}, retained)
            self.assertEqual(source.read_bytes(), original)

            blocked = directory / "Fitch prefix % {late collision}"
            earlier, sentinel_path = Path(f"{blocked}.fitch-0.pb"), Path(f"{blocked}.fitch-0.map")
            sentinel = b"old provenance\x00 % {held}\xff"
            sentinel_path.write_bytes(sentinel)
            failed = subprocess.run([*flags, "--fitch-save-prefix", str(blocked), str(source)],
                                    capture_output=True, text=True, timeout=30)
            self.assertEqual(failed.returncode, 1)
            self.assertTrue(failed.stderr.startswith(
                "ogi-phylo Fitch: cannot exclusively create Fitch provenance map (code "), failed.stderr)
            self.assertEqual(set(directory.glob(blocked.name + ".*")), {earlier, sentinel_path})
            self.assertEqual(earlier.read_bytes(), retained[output])
            self.assertEqual(sentinel_path.read_bytes(), sentinel)
            self.assertEqual(source.read_bytes(), original)

    def test_invalid_cli(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fitch-bad-") as temporary:
            source = Path(temporary) / "tree.pb"
            source.write_bytes(native_fixture())
            for flags in (["--fitch-workers", "0"], ["--fitch-job-bytes", "0"], ["--fitch-tile-sites", "0"],
                          ["--fitch-max-active-sites", "5"], ["--fitch-max-node-site-work", "35"],
                          ["--memory-bytes", "1"], ["--sample-trees", "1"]):
                child = subprocess.run([str(OPTIONS.ogi), "--fitch", "--format", "native", *flags, str(source)], capture_output=True, text=True, timeout=30)
                self.assertNotEqual(child.returncode, 0, (flags, child.stdout))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
