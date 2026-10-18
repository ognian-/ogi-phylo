#!/usr/bin/env python3
"""Actual one-round bytes, independent tiny exhaustive science and proposals."""
import argparse
import csv
from itertools import product
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from generate_workloads import integer, message, varint
from scored_spr_evidence import (SELECTION_FIELDS, PROPOSAL_FIELDS, check_scored_spr, keyed_seed, table,
                                 tree_topology, verify_proposals)
from test_fitch_campaign import parse, projection
from test_merge_campaign import dump, tree_count_and_validate
from compare_loaders import compare


def native_fixture(kind="bad", reordered=False):
    parents = (None, 0, 1, 1, 3, 3, 5, 5) if kind == "good" else (None, 0, 1, 1, 2, 2, 3, 3)
    states = (0, 0, 0, 0, 0, 1, 1, 1) if kind == "good" else (0, 0, 0, 0, 0, 1, 0, 1)
    if kind == "zero":
        states = (0,) * 8
    if kind == "single":
        parents, states = (None, 0), (0, 0)
    ids = tuple(100 + n * 17 for n in range(len(parents))) if reordered else tuple(range(len(parents)))
    children = [[] for _ in parents]
    for node, parent in enumerate(parents):
        if parent is not None:
            children[parent].append(node)
    result = bytearray()
    for node in (reversed(range(1, len(parents))) if reordered else range(1, len(parents))):
        parent = parents[node]
        encoded = integer(1, 500 + node * 23) + integer(2, ids[parent]) + integer(3, children[parent].index(node)) + integer(4, ids[node])
        if states[node] != states[parent]:
            encoded += message(5, integer(1, 1) + integer(2, states[parent]) + message(3, varint(states[node])))
        encoded += b"\x35" + struct.pack("<f", -0.0 if node == 1 else float(node + 1))
        result += message(1, encoded)
    for node in reversed(range(len(parents))):
        encoded = integer(1, ids[node])
        if not children[node]:
            encoded += message(2, b"leaf\x00" + bytes((node,)))
        result += message(2, encoded)
    return bytes(result + message(3, b"ref\x00id") + message(4, b"A"))


def tiny_fitch(source, candidate, mapping, logical_id):
    """Full four-state Sankoff plus exhaustive ancestral assignments."""
    node_ids = sorted(source["nodes"])
    runtime = {node: i for i, node in enumerate(node_ids)}
    data = mapping.read_bytes()
    n, e = len(node_ids), len(source["edges"])
    assert data[:8] == b"OGIFMAP1" and len(data) == 48 + 8 * (n + e)
    assert struct.unpack_from("<5Q", data, 8) == (logical_id, n, e, n, e)
    assert struct.unpack_from(f"<{n + e}Q", data, 48) == tuple(range(n)) + tuple(range(e))
    assert sorted(candidate["nodes"]) == list(range(n))
    assert source["reference"] == candidate["reference"] and source["reference_id"] == candidate["reference_id"]
    assert candidate["root"] == runtime[source["root"]]
    reference = projection(source["reference"])
    expected = {node: [] for node in node_ids}
    internal = [node for node in node_ids if source["outgoing"][node] and node != source["root"]]
    score = ua_score = source_score = source_ua_score = 0
    for p, ref in enumerate(reference):
        costs, masks = {}, {}
        for node in reversed(source["order"]):
            if not source["outgoing"][node]:
                costs[node] = [0 if b == source["states"][node][p] else 10**9 for b in range(4)]
            else:
                costs[node] = [sum(min(costs[source["edges"][edge][4]][child] + (state != child) for child in range(4))
                                       for edge in source["outgoing"][node]) for state in range(4)]
            minimum = min(costs[node])
            masks[node] = {b for b in range(4) if costs[node][b] == minimum}
        optimum = costs[source["root"]][ref]
        exhaustive = 10**9
        for combination in product(range(4), repeat=len(internal)):
            assigned = dict(zip(internal, combination))
            assigned[source["root"]] = ref
            assigned.update((node, source["states"][node][p]) for node in node_ids if not source["outgoing"][node])
            exhaustive = min(exhaustive, sum(assigned[edge[2]] != assigned[edge[4]] for edge in source["edges"]))
        assert optimum == exhaustive
        chosen = {source["root"]: ref}
        for node in source["order"]:
            if node != source["root"]:
                parent = source["edges"][source["incoming"][node][0]][2]
                chosen[node] = chosen[parent] if chosen[parent] in masks[node] else min(masks[node])
            expected[node].append(chosen[node])
        assert sum(chosen[edge[2]] != chosen[edge[4]] for edge in source["edges"]) == optimum
        score += optimum
        for edge in source["edges"]:
            before, after = edge[2], edge[4]
            changed = source["states"][before][p] != source["states"][after][p]
            source_score += changed
            if before == source["root"]:
                source_ua_score += changed
                ua_score += chosen[before] != chosen[after]
    for node in node_ids:
        assert candidate["states"][runtime[node]] == tuple(expected[node])
        assert candidate["nodes"][runtime[node]] == source["nodes"][node]
    for index, edge in enumerate(candidate["edges"]):
        old = source["edges"][index]
        assert (edge[2], edge[4], edge[3], edge[6]) == (runtime[old[2]], runtime[old[4]], old[3], old[6])
        assert edge["mutations"] == [(p + 1, a, (b,), b"") for p, (a, b) in enumerate(zip(expected[old[2]], expected[old[4]])) if a != b]
    assert score == sum(len(edge["mutations"]) for edge in candidate["edges"])
    return {"score": score, "ua_score": ua_score, "source_score": source_score, "source_ua_score": source_ua_score}


def tiny_snapshot(source, snapshot, replay_log):
    rows = table(replay_log, ("step", "src", "dst", "old_parent", "old_destination_parent", "new_parent", "bridge_child", "suppressed"))
    assert len(rows) == 1 and rows[0]["step"] == 1
    move = rows[0]
    n = len(source["nodes"])
    assert sorted(source["nodes"]) == list(range(n)) and move["new_parent"] == n
    parents = {node: source["edges"][source["incoming"][node][0]][2] for node in source["nodes"] if node != source["root"]}
    active, states = set(source["nodes"]), dict(source["states"])
    src, dst = move["src"], move["dst"]
    old_parent, destination_parent = parents[src], parents[dst]
    assert (move["old_parent"], move["old_destination_parent"]) == (old_parent, destination_parent)
    siblings = [node for node, parent in parents.items() if parent == old_parent and node != src]
    assert bool(move["suppressed"]) == (len(siblings) == 1)
    if move["suppressed"]:
        assert move["bridge_child"] == siblings[0]
        parents[siblings[0]] = parents[old_parent]
        active.remove(old_parent)
        del parents[old_parent]
    else:
        assert move["bridge_child"] == (1 << 64) - 1
    active.add(n)
    states[n] = states[destination_parent]
    parents[n], parents[src], parents[dst] = destination_parent, n, n
    remap = {working: runtime for runtime, working in enumerate(sorted(active))}
    assert len(snapshot["nodes"]) == len(active) and snapshot["root"] == remap[source["root"]]
    assert source["reference"] == snapshot["reference"] and source["reference_id"] == snapshot["reference_id"]
    old_weights = {edge[4]: edge[6] for edge in source["edges"]}
    for working in active:
        runtime = remap[working]
        assert snapshot["states"][runtime] == states[working]
        assert snapshot["nodes"][runtime] == (source["nodes"][working] if working < n else None)
        for clade, edge_index in enumerate(snapshot["outgoing"][runtime]):
            assert snapshot["edges"][edge_index][3] == clade
        if working == source["root"]:
            continue
        edge = snapshot["edges"][snapshot["incoming"][runtime][0]]
        assert edge[2] == remap[parents[working]]
        changed = working in {n, src, dst, move["bridge_child"]}
        assert edge[6] == (struct.pack("<f", 1.0) if changed else old_weights[working])
        before, after = states[parents[working]], states[working]
        assert edge["mutations"] == [(p + 1, a, (b,), b"") for p, (a, b) in enumerate(zip(before, after)) if a != b]


def metrics(stdout):
    return dict(line.split("\t", 1) for line in stdout.splitlines() if "\t" in line)


class ScoredSprCampaign(unittest.TestCase):
    def invoke(self, command):
        child = subprocess.run(command, capture_output=True, text=True, timeout=90)
        self.assertEqual(child.returncode, 0, child.stderr)
        return child

    def test_complete_actual_bytes_and_independent_oracles(self):
        with tempfile.TemporaryDirectory(prefix="ogi-scored-spr-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            source.write_bytes(native_fixture())
            original = source.read_bytes()
            canonical = None
            for storage in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    for workers in (1, 2, 4):
                        prefix = directory / f"{storage}-{genomes}-{workers}"
                        command = [str(OPTIONS.ogi), "--format", "native", "--storage", storage, "--genomes", genomes,
                                   "--workers", "1", "--memory-bytes", str(256 << 20), "--scored-spr",
                                   "--scored-spr-workers", str(workers), "--scored-spr-job-bytes", str(16 << 20),
                                   "--scored-spr-save-prefix", str(prefix), str(source)]
                        values = metrics(self.invoke(command).stdout)
                        incumbent = Path(f"{prefix}.incumbent.pb")
                        binding = {"nodes": 8, "edges": 7, "leaves": 4, "score": 2, "ua_score": 0,
                                   "topology": tree_topology(source)}
                        recipe = {"count": 4, "seed": 1979, "max_attempts": 64, "normalization_bytes": 16 << 20,
                                  "job_bytes": 16 << 20, "aggregate_bytes": 256 << 20, "tile_sites": 16,
                                  "max_active_sites": 1000000, "max_node_site_work": 1000000000, "expected_leaves": 4}
                        configuration = {"storage": storage, "genomes": genomes, "scored_spr_workers": workers}
                        check_scored_spr(values, configuration, recipe, binding)
                        # Mutate REAL successful CLI observations. A checker that
                        # accepted fabricated rows would not exercise this path.
                        for field, damaged in {
                            "aggregate_reserved_bytes": int(values["aggregate_reserved_bytes"]) + 1,
                            "acquired_virtual_arena_bytes": int(values["acquired_virtual_arena_bytes"]) - int(values["scored_spr_queue_bytes"]),
                            "virtual_arena_peak_upper_bound_bytes": int(values["virtual_arena_peak_upper_bound_bytes"]) + 1,
                            "owned_live_bytes": int(values["owned_live_bytes"]) + 1,
                            "scored_spr_0_node_site_cells": int(values["scored_spr_0_node_site_cells"]) - 1,
                            "scored_spr_0_validation_score": int(values["scored_spr_0_validation_score"]) + 1,
                            "scored_spr_0_proposal_1_state_after": int(values["scored_spr_0_proposal_1_state_after"]) ^ 1,
                            "scored_spr_selected_score": int(values["scored_spr_selected_score"]) + 1,
                            "scored_spr_0_error_code": 6,
                            "scored_spr_0_error_offset": 1,
                            "scored_spr_normalization_admission_bytes": int(values["scored_spr_normalization_admission_bytes"]) + 1,
                            "scored_spr_merge_budget_bytes": int(values["scored_spr_merge_budget_bytes"]) - 1,
                            "scored_spr_export_budget_bytes": int(values["scored_spr_export_budget_bytes"]) - 1,
                            "scored_spr_controller_owned_live_bytes": int(values["scored_spr_controller_owned_live_bytes"]) + 1,
                        }.items():
                            with self.assertRaises(ValueError, msg=field):
                                check_scored_spr({**values, field: str(damaged)}, configuration, recipe, binding)
                        baseline = tiny_fitch(parse(source), parse(incumbent), Path(f"{prefix}.incumbent.map"), 0)
                        self.assertEqual(baseline["score"], 2)
                        selection = verify_proposals(prefix, incumbent, 1979, 4, 64)
                        scores = {}
                        for outcome in selection["outcomes"]:
                            logical_id = outcome["id"]
                            self.assertEqual(outcome["status"], "scored")
                            base = f"{prefix}.candidate-{logical_id}"
                            snapshot, output = Path(base + ".snapshot.pb"), Path(base + ".fitch.pb")
                            replay, mapping = Path(base + ".spr.tsv"), Path(base + ".fitch.map")
                            tiny_snapshot(parse(incumbent), parse(snapshot), replay)
                            scores[logical_id] = tiny_fitch(parse(snapshot), parse(output), mapping, logical_id)
                            checked = self.invoke([str(OPTIONS.fitch_verifier), "--source", str(snapshot), "--candidate", str(output),
                                                   "--map", str(mapping), "--id", str(logical_id)])
                            self.assertEqual(metrics(checked.stdout)["verified"], "exact_fitch_sankoff")
                            if OPTIONS.spr_verifier:
                                checked = self.invoke([str(OPTIONS.spr_verifier), "--replay-log", str(replay), "--replay-step", "1", str(incumbent), str(snapshot)])
                                self.assertEqual(metrics(checked.stdout)["verified"], "exact_spr_replay")
                        selection = verify_proposals(prefix, incumbent, 1979, 4, 64, scores)
                        self.assertTrue(selection["improved"])
                        self.assertEqual((selection["selected_score"], selection["selected_id"]), (1, 0))
                        merged = Path(f"{prefix}.merged.pb")
                        actual, _ = dump(OPTIONS.ogi, [merged], merge=False, extra=("--validate",))
                        self.assertGreaterEqual(tree_count_and_validate(actual), 2)
                        if OPTIONS.larch2:
                            oracle, _ = dump(OPTIONS.larch2, [incumbent, Path(f"{prefix}.candidate-0.fitch.pb")])
                            compare(actual, oracle)
                        files = sorted(directory.glob(prefix.name + ".*"))
                        retained = {path.name[len(prefix.name):]: path.read_bytes() for path in files}
                        if canonical is None:
                            canonical = retained
                        self.assertEqual(retained, canonical)
                        self.assertEqual(source.read_bytes(), original)
                        self.assertNotEqual(subprocess.run(command, capture_output=True, text=True, timeout=30).returncode, 0)
                        self.assertEqual({path.name[len(prefix.name):]: path.read_bytes() for path in files}, retained)

    def test_zero_score_exhaustion_and_corruptions(self):
        with tempfile.TemporaryDirectory(prefix="ogi-scored-controls-") as temporary:
            directory = Path(temporary)
            for kind in ("zero", "single"):
                source, prefix = directory / f"{kind}.pb", directory / kind
                source.write_bytes(native_fixture(kind))
                command = [str(OPTIONS.ogi), "--format", "native", "--scored-spr", "--scored-spr-workers", "4",
                           "--scored-spr-job-bytes", str(16 << 20), "--memory-bytes", str(256 << 20),
                           "--scored-spr-max-attempts", "7", "--scored-spr-save-prefix", str(prefix), str(source)]
                self.invoke(command)
                incumbent = Path(f"{prefix}.incumbent.pb")
                selection = verify_proposals(prefix, incumbent, 1979, 4, 7)
                self.assertFalse(selection["improved"])
                if kind == "single":
                    self.assertTrue(all(row["status"] == "exhausted" for row in selection["outcomes"]))
                    self.assertFalse(any(directory.glob(prefix.name + ".candidate-*")))
                actual, _ = dump(OPTIONS.ogi, [Path(f"{prefix}.merged.pb")], merge=False, extra=("--validate",))
                self.assertEqual(tree_count_and_validate(actual), 1)
                if OPTIONS.larch2:
                    oracle, _ = dump(OPTIONS.larch2, [incumbent])
                    compare(actual, oracle)
                # These files otherwise have valid headers and dimensions: every
                # changed science/state/order field must independently reject.
                proposal_path = Path(f"{prefix}.proposals.tsv")
                good = proposal_path.read_text()
                rows = list(csv.reader(good.splitlines(), delimiter="\t"))
                for column in (1, 2, 3, 4, 6, 7, 8):
                    changed = [row[:] for row in rows]
                    changed[1][column] = str(int(changed[1][column]) + 1)
                    proposal_path.write_text("\n".join("\t".join(row) for row in changed) + "\n")
                    with self.assertRaises(ValueError):
                        verify_proposals(prefix, incumbent, 1979, 4, 7)
                proposal_path.write_text(good)
                selection_path = Path(f"{prefix}.selection.tsv")
                good = selection_path.read_text()
                rows = list(csv.reader(good.splitlines(), delimiter="\t"))
                for field in ("initial_state", "final_state", "attempted", "rejected", "selected", "incumbent_score", "selected_score"):
                    changed = [row[:] for row in rows]
                    at = rows[0].index(field)
                    changed[1][at] = str(int(changed[1][at]) + 1)
                    selection_path.write_text("\n".join("\t".join(row) for row in changed) + "\n")
                    with self.assertRaises(ValueError):
                        verify_proposals(prefix, incumbent, 1979, 4, 7)
                selection_path.write_text(good)

    def test_invalid_cli_and_narrow_eligibility(self):
        with tempfile.TemporaryDirectory(prefix="ogi-scored-invalid-") as temporary:
            directory = Path(temporary)
            source = directory / "tree.pb"
            source.write_bytes(native_fixture())
            for flags in (["--scored-spr-workers", "0"], ["--scored-spr-candidates", "0"], ["--scored-spr-job-bytes", "0"],
                          ["--scored-spr-max-attempts", "0"], ["--scored-spr-tile-sites", "0"], ["--memory-bytes", "1"],
                          ["--scored-spr-max-active-sites", "0"], ["--scored-spr-max-node-site-work", "7"],
                          ["--fitch"], ["--sample-trees", "1"], ["--spr-moves", "1"]):
                child = subprocess.run([str(OPTIONS.ogi), "--format", "native", "--scored-spr", *flags, str(source)], capture_output=True, text=True, timeout=30)
                self.assertNotEqual(child.returncode, 0, flags)
            bad = native_fixture().replace(b"leaf\x00\x05", b"leaf\x00\x04")
            self.assertNotEqual(bad, source.read_bytes())
            source.write_bytes(bad)
            child = subprocess.run([str(OPTIONS.ogi), "--format", "native", "--scored-spr", str(source)], capture_output=True, text=True, timeout=30)
            self.assertNotEqual(child.returncode, 0)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--fitch-verifier", required=True, type=Path)
    parser.add_argument("--spr-verifier", type=Path)
    parser.add_argument("--larch2", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
