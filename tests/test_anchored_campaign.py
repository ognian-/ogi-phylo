#!/usr/bin/env python3
"""Actual anchored native bytes, tiny exhaustive science and full variants."""
import argparse
from itertools import product
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from anchor_evidence import (base, descendants, encode_tree, full_variant, parse_tree, prove_bounded_exports,
                             read_anchor_map, read_jobs, reject_pair, score)
from compare_loaders import compare
from scored_spr_evidence import draw, keyed_seed
from test_merge_campaign import dump, tree_count_and_validate


def write_fixture(path, kind="balanced"):
    if kind == "balanced":
        parents = (None, 0, 1, 2, 2, 3, 3, 4, 4, 1)
        states = ((0, 0, 0), (2, 1, 3), (2, 1, 3), (2, 1, 3), (2, 1, 3),
                  (0, 1, 0), (1, 1, 0), (0, 1, 0), (1, 1, 0), (0, 0, 0))
    elif kind == "trap":
        parents = (None, 0, 1, 2, 2, 1)
        states = ((0,), (1,), (1,), (0,), (0,), (0,))
    elif kind == "root-change":
        parents = (None, 0, 1, 1, 3, 3, 5, 5)
        states = ((0,), (2,), (0,), (0,), (0,), (1,), (1,), (1,))
    elif kind == "zero":
        parents = (None, 0, 1, 1)
        states = ((0,),) * 4
    else:
        raise ValueError(kind)
    children = [[] for _ in parents]
    for node, parent in enumerate(parents):
        if parent is not None:
            children[parent].append(node)
    nodes = {n: f"leaf-{n}".encode() if not children[n] else None for n in range(len(parents))}
    edges = []
    for node in range(1, len(parents)):
        parent = parents[node]
        mutations = [(p + 1, a, (b,), b"") for p, (a, b) in enumerate(zip(states[parent], states[node])) if a != b]
        edges.append({2: parent, 4: node, 3: children[parent].index(node), "mutations": mutations,
                      "weight": struct.pack("<f", -0.0 if node == 2 else float(node + 1))})
    encode_tree({"nodes": nodes, "edges": edges, "reference": b"A" * len(states[0]), "reference_id": b"anchor\x00ref"}, path)


def command(source, prefix=None, storage="chain", genomes="shared", workers=4, anchors=(2, 3, 2, 4), seed=1979, attempts=64):
    args = [str(OPTIONS.ogi), "--format", "native", "--storage", storage, "--genomes", genomes, "--workers", "1",
            "--memory-bytes", str(512 << 20), "--anchored-spr", "--anchor-workers", str(workers), "--anchor-jobs", str(len(anchors)),
            "--anchor-job-bytes", str(16 << 20), "--anchor-merge-bytes", str(16 << 20), "--anchor-generation", "17",
            "--anchor-seed", str(seed), "--anchor-attempts", str(attempts)]
    for anchor in anchors:
        args += ["--anchor-node", str(anchor)]
    if prefix is not None:
        args += ["--anchor-save-prefix", str(prefix)]
    return [*args, str(source)]


def exhaustive_full(tree, variable):
    """Optimize the actual complete topology, fixing every other genome."""
    if len(variable) > 8:
        raise ValueError("tiny full-tree exhaustive oracle cap exceeded")
    total = 0
    for p in range(1, len(tree["projection"]) + 1):
        optimum = 10**9
        for states in product(range(4), repeat=len(variable)):
            chosen = {n: base(tree, n, p) for n in tree["nodes"]}
            chosen.update(zip(variable, states))
            optimum = min(optimum, sum(chosen[e[2]] != chosen[e[4]] for e in tree["edges"]))
        total += optimum
    return total


class AnchoredCampaign(unittest.TestCase):
    def invoke(self, args, success=True):
        result = subprocess.run(args, capture_output=True, text=True, timeout=90)
        if success:
            self.assertEqual(result.returncode, 0, result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0)
        return result

    def verify_native(self, source, prefix, row, mapping=None, success=True):
        cp = f"{prefix}.job-{row['id']}"
        args = [str(OPTIONS.verifier), "--source", str(source), "--anchor", str(row["anchor"]),
                "--fragment", cp + ".fragment.pb", "--map", str(mapping or cp + ".anchor.map"),
                "--id", str(row["id"]), "--generation", "17", "--normalized", cp + ".normalized.pb",
                "--memory-bytes", str(256 << 20)]
        if row["candidate_status"] == "scored":
            args += ["--snapshot", cp + ".snapshot.pb", "--spr-log", cp + ".spr.tsv", "--candidate", cp + ".fitch.pb"]
        return self.invoke(args, success)

    def test_actual_bytes_science_and_full_variant_merge(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            write_fixture(source)
            original = source.read_bytes()
            canonical = None
            for storage in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    for workers in (1, 4):
                        prefix = directory / f"{storage}-{genomes}-{workers}"
                        self.invoke(command(source, prefix, storage, genomes, workers))
                        variants_dir = directory / f"variants-{storage}-{genomes}-{workers}"
                        variants_dir.mkdir()
                        proof, variants = prove_bounded_exports(source, prefix, generation=17, exhaustive=True, variant_directory=variants_dir)
                        self.assertEqual(len(proof), 4)
                        self.assertEqual(len(variants), 4)
                        self.assertTrue(all(row["improved"] for row in proof))
                        self.assertEqual([row["anchor"] for row in proof], [2, 3, 2, 4])
                        jobs = read_jobs(f"{prefix}.jobs.tsv")
                        self.assertEqual([row["original_score"] for row in jobs], [8, 4, 8, 4])
                        self.assertEqual([row["normalized_score"] for row in jobs], [4, 3, 4, 3])
                        self.assertEqual(jobs[1]["candidate_status"], "exhausted")
                        for row in jobs:
                            self.verify_native(source, prefix, row)
                        actual, _ = dump(OPTIONS.ogi, [Path(f"{prefix}.merged.pb")], merge=False, extra=("--validate",))
                        tree_count_and_validate(actual)
                        full, _ = dump(OPTIONS.ogi, [source, *variants])
                        compare(actual, full)
                        if OPTIONS.larch2:
                            reference, _ = dump(OPTIONS.larch2, [source, *variants])
                            compare(actual, reference)
                        retained = {p.name[len(prefix.name):]: p.read_bytes() for p in directory.glob(prefix.name + ".*")}
                        if canonical is None:
                            canonical = retained
                        self.assertEqual(retained, canonical)
                        self.assertEqual(source.read_bytes(), original)
            # Damage an actual successful provenance, including same-sized
            # foreign attachment/subset and source-generation substitutions.
            cp = f"{prefix}.job-0"
            data = Path(cp + ".anchor.map").read_bytes()
            bad = directory / "bad.map"
            mutations = [data[:-1], data + b"x"]
            for word, value in ((0, 123), (1, 18), (4, 3), (5, 0), (6, 0), (7, 0), (8, 1), (11, 0), (12, 9)):
                altered = bytearray(data)
                struct.pack_into("<Q", altered, 8 + word * 8, value)
                mutations.append(altered)
            for mutated in mutations:
                bad.write_bytes(mutated)
                self.verify_native(source, prefix, jobs[0], bad, False)

    def test_boundary_trap_fixed_exterior_and_incoming_cost(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-trap-") as temporary:
            directory = Path(temporary)
            source, prefix = directory / "source.pb", directory / "proof"
            write_fixture(source, "trap")
            self.invoke(command(source, prefix, anchors=(2,), workers=1))
            proofs, variants = prove_bounded_exports(source, prefix, generation=17, exhaustive=True, variant_directory=directory)
            self.assertEqual(proofs[0]["selected_score"], 1)
            original, variant = parse_tree(source), parse_tree(variants[0])
            outside = set(original["nodes"]) - set(descendants(original, 2))
            variable = [n for n in variant["nodes"] if n not in outside and variant["outgoing"][n]]
            self.assertEqual(exhaustive_full(variant, variable), 3)
            global_variable = [n for n in variant["nodes"] if n != variant["root"] and variant["outgoing"][n]]
            self.assertEqual(exhaustive_full(variant, global_variable), 0)
            row = read_jobs(f"{prefix}.jobs.tsv")[0]
            self.verify_native(source, prefix, row)
            self.assertEqual((row["original_score"], row["normalized_score"]), (2, 1))

    def test_changed_fragment_root_and_neutral_selection(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-root-") as temporary:
            directory = Path(temporary)
            source, prefix = directory / "source.pb", directory / "proof"
            write_fixture(source, "root-change")
            # Local DFS IDs: UA0,R1,X2,Y3,B4,C5. Find a seed whose
            # first legal proposal is X->B, independently of the CLI.
            topology = {"root": 0, "nodes": dict.fromkeys(range(6)), "edges": [{2: a, 4: b} for a, b in ((0, 1), (1, 2), (1, 3), (3, 4), (3, 5))],
                        "incoming": {0: [], 1: [0], 2: [1], 3: [2], 4: [3], 5: [4]}, "outgoing": {0: [0], 1: [1, 2], 2: [], 3: [3, 4], 4: [], 5: []}}
            chosen_seed = None
            for seed in range(1, 10000):
                state = keyed_seed(seed, 0)
                for _ in range(64):
                    state, a = draw(state)
                    state, b = draw(state)
                    pair = a % 6, b % 6
                    if not reject_pair(topology, *pair):
                        if pair == (2, 4):
                            chosen_seed = seed
                        break
                if chosen_seed is not None:
                    break
            self.assertIsNotNone(chosen_seed)
            self.invoke(command(source, prefix, anchors=(3,), workers=4, seed=chosen_seed))
            proof, _ = prove_bounded_exports(source, prefix, generation=17, exhaustive=True, seed=chosen_seed)
            row = read_jobs(f"{prefix}.jobs.tsv")[0]
            self.assertEqual((row["src"], row["dst"]), (2, 4))
            self.assertEqual((row["normalized_score"], row["candidate_score"]), (2, 2))
            self.assertFalse(row["selected_candidate"])
            boundary = {1: 2}
            normal = parse_tree(f"{prefix}.job-0.normalized.pb", boundary)
            snapshot = parse_tree(f"{prefix}.job-0.snapshot.pb", boundary)
            self.assertEqual(normal["edges"][normal["outgoing"][0][0]][4], 1)
            self.assertEqual(snapshot["edges"][snapshot["outgoing"][0][0]][4], 2)
            self.verify_native(source, prefix, row)

    def test_no_improvement_exhaustion_and_no_export(self):
        with tempfile.TemporaryDirectory(prefix="ogi-anchor-neutral-") as temporary:
            directory = Path(temporary)
            source, prefix = directory / "source.pb", directory / "proof"
            write_fixture(source, "zero")
            self.invoke(command(source, prefix, anchors=(1, 2, 1, 3)))
            proofs, variants = prove_bounded_exports(source, prefix, generation=17, exhaustive=True, variant_directory=directory)
            self.assertEqual(variants, [])
            self.assertTrue(all(not row["improved"] and row["selected_score"] == 0 for row in proofs))
            for row in read_jobs(f"{prefix}.jobs.tsv"):
                self.verify_native(source, prefix, row)
            self.invoke(command(source, anchors=(1, 2, 1, 3)))
            for anchors in ((0,), (100,)):
                self.invoke(command(source, directory / f"invalid-{anchors[0]}", anchors=anchors), False)
            tiny = command(source, directory / "tiny", anchors=(1,))
            tiny[tiny.index("--anchor-job-bytes") + 1] = "1"
            self.invoke(tiny, False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--verifier", required=True, type=Path)
    parser.add_argument("--larch2", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
