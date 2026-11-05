#!/usr/bin/env python3
"""Bounded independent parent/state replay of owned and borrowed sampled SPR."""
import argparse
import copy
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from benchmark_sampling_spr import (CONFIGURATIONS, audit_artifacts, check_observation,
    command_for, logical_ids, observation, replay_log, tiny_fixture, transcript)
from benchmark_sampling_view import command_for as sample_command, scientific_signature
from scored_spr_evidence import draw, keyed_seed
from test_sampling_campaign import metrics, native_fixture, parse_native
from test_sampling_export_campaign import record
from benchmark_sampling_session import prove_tiny

NONE = (1 << 64) - 1


def recipe(genomes="shared", moves=4):
    return {"waves": 1, "width": 4, "count": 4, "start": 12, "seed": 1979,
        "genomes": genomes, "spr_moves": moves, "spr_seed": 2718, "spr_attempts": 1000,
        "job_bytes": 32 << 20, "aggregate_bytes": 256 << 20}


def independent_replay(base_path, final_path, moves, seed, attempts):
    """Tiny-only exact oracle: parent maps, active IDs, states, RNG and every edge.

    Never allocate a full20B dense genome table; this helper only sees the
    generated four-site fixture under its explicit native node bound.
    """
    base, final = parse_native(base_path), parse_native(final_path)
    assert len(base["nodes"]) <= 16 and len(base["reference"]) == 4
    count = len(base["nodes"])
    assert sorted(base["nodes"]) == list(range(count))
    root = base["root"]
    parents = {root: NONE}
    children = {node: [] for node in base["nodes"]}
    parent_edges, weights = {}, {}
    for edge_index, edge in enumerate(base["edges"]):
        parents[edge[4]] = edge[2]
        parent_edges[edge[4]] = edge_index
        weights[edge[4]] = edge[6]
        children[edge[2]].append(edge[4])
    active, states, names = list(range(count)), dict(base["states"]), dict(base["nodes"])
    state, total_attempts, rejected, edge_slots = seed, 0, 0, len(base["edges"])
    for step, move in enumerate(moves, 1):
        for _ in range(attempts):
            total_attempts += 1
            state, value = draw(state); src = active[value % len(active)]
            state, value = draw(state); dst = active[value % len(active)]
            invalid = src == root or dst == root or src == dst or src == children[root][0]
            if not invalid:
                old_parent, destination_parent = parents[src], parents[dst]
                suppress = len(children[old_parent]) == 2
                invalid = suppress and (dst == old_parent or destination_parent == old_parent)
                cursor = dst
                while not invalid and cursor != root:
                    invalid = cursor == src
                    cursor = parents[cursor]
            if not invalid:
                break
            rejected += 1
        else:
            raise AssertionError("tiny independent proposal replay exhausted")
        assert (move["src"], move["dst"]) == (src, dst)
        assert (move["old_parent"], move["old_destination_parent"], move["new_parent"]) == (old_parent, destination_parent, count + step - 1)
        assert move["suppressed"] == int(suppress)
        graft = move["new_parent"]
        bridge = next((node for node in children[old_parent] if node != src), NONE) if suppress else NONE
        assert move["bridge_child"] == bridge
        removed = [parent_edges[src]]
        if suppress:
            removed.extend([parent_edges[old_parent], parent_edges[bridge]])
        removed.append(parent_edges[dst])
        assert move["removed_edges"] == removed
        assert move["new_edges"] == list(range(edge_slots, edge_slots + (4 if suppress else 3)))
        # Remove endpoints using old parents before publishing any new parent.
        children[old_parent].remove(src)
        children[destination_parent].remove(dst)
        next_edge = edge_slots
        if suppress:
            grandparent = parents[old_parent]
            children[grandparent].remove(old_parent)
            children[grandparent].append(bridge)
            parents[bridge] = grandparent
            weights[bridge] = struct.pack("<f", 1.0)
            parent_edges[bridge] = next_edge; next_edge += 1
            children[old_parent] = []
            position = active.index(old_parent)
            active[position] = active[-1]; active.pop()
        children[destination_parent].append(graft)
        children[graft] = [dst, src]
        parents[graft], parents[dst], parents[src] = destination_parent, graft, graft
        states[graft], names[graft] = states[destination_parent], None
        for node in (graft, dst, src):
            weights[node] = struct.pack("<f", 1.0)
            parent_edges[node] = next_edge; next_edge += 1
        active.append(graft); edge_slots = next_edge
    remap = {node: index for index, node in enumerate(sorted(active))}
    assert sorted(final["nodes"]) == list(range(len(active)))
    assert final["root"] == remap[root]
    assert final["reference"] == base["reference"] and final["reference_id"] == base["reference_id"]
    assert len(final["edges"]) == len(active) - 1
    by_child = {edge[4]: edge for edge in final["edges"]}
    assert len(by_child) == len(active) - 1
    for node in sorted(active):
        candidate = remap[node]
        assert final["nodes"][candidate] == names[node]
        assert final["states"][candidate] == states[node]
        assert len(final["outgoing"][candidate]) == len(children[node])
        clades = [final["edges"][edge][3] for edge in final["outgoing"][candidate]]
        assert sorted(clades) == list(range(len(children[node])))
        if node == root:
            continue
        edge = by_child[candidate]
        assert edge[2] == remap[parents[node]] and edge[6] == weights[node]
        expected = [(position + 1, before, (after,), b"") for position, (before, after) in
            enumerate(zip(states[parents[node]], states[node])) if before != after]
        assert edge["mutations"] == expected
    return {"final_rng_state": state, "attempted": total_attempts, "rejected": rejected}


class SamplingSprCampaign(unittest.TestCase):
    def invoke(self, command, okay=True):
        result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode == 0, okay, result.stderr)
        return result

    def bootstrap(self, directory, run, reordered=False):
        source = directory / "source.pb"
        source.write_bytes(tiny_fixture(reordered))
        prefix = directory / "initial"
        config = {"mode": "owned", "storage": "chain", "workers": 1}
        packet = record(self.invoke(sample_command(OPTIONS.ogi, source, config, run, prefix)), [])
        binding = {"nodes": 8, "edges": 12, "leaves": 3,
            "scientific_signature": scientific_signature(packet["metrics"], run)}
        for logical in logical_ids(run):
            prove_tiny(source, Path(f"{prefix}.sample-{logical}.pb"), Path(f"{prefix}.sample-{logical}.map"), run["seed"], logical)
        return source, prefix, binding

    def test_all_ownership_backings_genomes_workers_exact_complete_replay(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-spr-") as temporary:
            directory = Path(temporary)
            for reordered in (False, True):
                target = directory / str(reordered); target.mkdir()
                source, initial, binding = self.bootstrap(target, recipe(), reordered)
                original = source.read_bytes()
                canonical = common_signature = None
                for genomes in ("shared", "copied"):
                    run = recipe(genomes)
                    for config in CONFIGURATIONS:
                        prefix = target / f"{genomes}-{config['mode']}-{config['storage']}-{config['workers']}"
                        command = command_for(OPTIONS.ogi, source, config, run, prefix)
                        packet = record(self.invoke(command), command)
                        common, _ = check_observation(packet, config, run, binding, exported=True)
                        artifacts = audit_artifacts(prefix, run, packet["metrics"], canonical, write_logs=True)
                        if canonical is None:
                            canonical, common_signature = artifacts, common
                        self.assertEqual(common, common_signature)
                        self.assertEqual(observation(packet, config, run)["produced_jobs"], 4)
                        for logical in logical_ids(run):
                            oracle = independent_replay(Path(f"{initial}.sample-{logical}.pb"),
                                Path(f"{prefix}.sample-{logical}.spr.pb"), transcript(packet["metrics"], logical, run["spr_moves"]),
                                keyed_seed(run["spr_seed"], logical), run["spr_attempts"])
                            for key, value in oracle.items():
                                suffix = key if key == "final_rng_state" else "working_" + key
                                self.assertEqual(int(packet["metrics"][f"sample_{logical}_spr_{suffix}"]), value)
                            if OPTIONS.spr_verifier and genomes == "shared" and config == CONFIGURATIONS[0]:
                                checked = self.invoke([OPTIONS.spr_verifier, "--replay-log", f"{prefix}.sample-{logical}.spr.moves.tsv",
                                    "--replay-step", str(run["spr_moves"]), f"{initial}.sample-{logical}.pb", f"{prefix}.sample-{logical}.spr.pb"])
                                self.assertEqual(metrics(checked.stdout)["verified"], "exact_spr_replay")
                        self.assertEqual(source.read_bytes(), original)

    def test_two_waves_match_fresh_spr_and_preserve_slot_histories(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-spr-waves-") as temporary:
            directory = Path(temporary)
            run = {**recipe(), "waves": 2, "width": 2, "count": 4}
            source, initial, binding = self.bootstrap(directory, run)
            original = source.read_bytes()
            config = {"mode": "source_view", "storage": "chain", "workers": 2}
            prefix = directory / "two-waves"
            values = metrics(self.invoke(command_for(OPTIONS.ogi, source, config, run, prefix)).stdout)
            expected = {"session_width": 2, "session_waves": 2, "session_jobs": 4,
                "session_attempted_waves": 2, "session_completed_waves": 2, "session_evaluated_jobs": 4,
                "session_source_preparations": 1, "session_executor_preparations": 1,
                "session_failed": 0, "session_cancelled": 0, "sampling_succeeded": 4,
                "sampling_failed": 0, "sampling_cancelled": 0, "sampling_spr_submitted": 4,
                "sampling_spr_succeeded": 4, "sampling_spr_failed": 0, "sampling_spr_cancelled": 0,
                "sampling_spr_exported_jobs": 4, "session_budget_history_is_cumulative": 1,
                "sampling_output_totals_include_retired": 1}
            for key, wanted in expected.items():
                self.assertEqual(int(values[key]), wanted, key)
            self.assertEqual(scientific_signature(values, run), binding["scientific_signature"])
            previous = [{"allocation_count": 0, "tracked_copy_bytes": 0, "owned_peak_bytes": 0} for _ in range(2)]
            for wave in range(2):
                for field, wanted in (("started", 1), ("submitted", 2), ("succeeded", 2),
                        ("failed", 0), ("cancelled", 0), ("workers_requested", 2), ("workers_used", 2)):
                    self.assertEqual(int(values[f"session_wave_{wave}_spr_{field}"]), wanted)
                fresh_run = {**run, "waves": 1, "count": 2, "start": run["start"] + 2 * wave}
                fresh_prefix = directory / f"fresh-{wave}"
                fresh = metrics(self.invoke(command_for(OPTIONS.ogi, source, config, fresh_run, fresh_prefix)).stdout)
                self.assertEqual(scientific_signature(fresh, fresh_run),
                    {key: binding["scientific_signature"][key] for key in scientific_signature(fresh, fresh_run)})
                for logical in logical_ids(fresh_run):
                    slot = (logical - run["start"]) % 2
                    p = f"sample_{logical}_"
                    self.assertEqual((int(values[p + "wave"]), int(values[p + "slot"])), (wave, slot))
                    self.assertEqual(values[p + "status"], "succeeded")
                    self.assertEqual(values[p + "spr_status"], "succeeded")
                    self.assertEqual(int(values[p + "spr_working_released"]), 1)
                    for field in previous[slot]:
                        current = int(values[p + field])
                        self.assertGreaterEqual(current, previous[slot][field], field)
                        previous[slot][field] = current
                    self.assertLessEqual(int(values[p + "owned_live_bytes"]), int(values[p + "owned_peak_bytes"]))
                    self.assertLessEqual(int(values[p + "owned_peak_bytes"]), run["job_bytes"])
                    moves = transcript(values, logical, run["spr_moves"])
                    self.assertEqual(moves, transcript(fresh, logical, run["spr_moves"]))
                    result = Path(f"{prefix}.sample-{logical}.spr.pb")
                    self.assertEqual(result.read_bytes(), Path(f"{fresh_prefix}.sample-{logical}.spr.pb").read_bytes())
                    oracle = independent_replay(Path(f"{initial}.sample-{logical}.pb"), result, moves,
                        keyed_seed(run["spr_seed"], logical), run["spr_attempts"])
                    for key, wanted in oracle.items():
                        suffix = key if key == "final_rng_state" else "working_" + key
                        self.assertEqual(int(values[p + "spr_" + suffix]), wanted)
                        self.assertEqual(int(fresh[p + "spr_" + suffix]), wanted)
            for slot in range(2):
                for field, lower_bound in previous[slot].items():
                    self.assertGreaterEqual(int(values[f"session_slot_{slot}_{field}"]), lower_bound)
            self.assertEqual(source.read_bytes(), original)

    def test_checker_requires_complete_transcript_journals_and_all_consumer_fields(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-spr-checker-") as temporary:
            directory = Path(temporary)
            run = recipe()
            source, _, binding = self.bootstrap(directory, run)
            config = {"mode": "source_view", "storage": "chain", "workers": 4}
            command = command_for(OPTIONS.ogi, source, config, run)
            packet = record(self.invoke(command), command)
            check_observation(packet, config, run, binding)
            self.assertFalse(list(directory.glob("*.spr.*")))
            changes = [("sampling_spr_enabled", "0"), ("sampling_spr_moves", "0"), ("sampling_spr_seed", "0"),
                ("sampling_spr_workers_requested", "1"), ("sampling_spr_workers_used", "1"),
                ("sampling_spr_submitted", "0"), ("sampling_spr_failed", "1"), ("sampling_spr_cancelled", "1"),
                ("sample_12_spr_status", "failed"), ("sample_12_spr_error_code", "1"),
                ("sample_12_spr_initial_rng_state", "0"), ("sample_12_spr_completed_moves", "3"),
                ("sample_12_spr_working_inventory_growths", "1"), ("sample_12_spr_working_inventory_copied_bytes", "8"),
                ("sample_12_spr_working_snapshot_failures", "1"), ("sample_12_spr_consumer_leaves", "2"),
                ("sample_12_spr_move_1_removed_count", "0"), ("sample_12_spr_move_1_new_count", "0"),
                ("sample_12_spr_move_1_suppressed", "2"), ("sample_12_materialization_selected_nodes", "1"),
                ("sample_12_spr_snapshot_nodes", "0"), ("sample_12_spr_initialize_seconds", "nan"),
                ("session_wave_0_spr_started", "0"), ("session_wave_0_spr_succeeded", "0"),
                ("session_wave_0_spr_aggregate_reserved_bytes", str(run["aggregate_bytes"] + 1)),
                ("sampling_spr_work_seconds", "999"), ("spr_export_seconds", "1")]
            for key, value in changes:
                broken = copy.deepcopy(packet); broken["metrics"][key] = value
                broken["stdout"] = "".join(f"{name}\t{item}\n" for name, item in broken["metrics"].items())
                with self.assertRaises((ValueError, KeyError), msg=key):
                    check_observation(broken, config, run, binding)
            for key in ("sample_12_spr_move_1_src", "sample_12_spr_consumer_genome_entries", "sample_12_spr_final_rng_state",
                    "sampling_spr_work_seconds", "sample_12_spr_working_snapshot_calls"):
                broken = copy.deepcopy(packet); del broken["metrics"][key]
                broken["stdout"] = "".join(f"{name}\t{item}\n" for name, item in broken["metrics"].items())
                with self.assertRaises((ValueError, KeyError), msg=key):
                    check_observation(broken, config, run, binding)
            duplicate = copy.deepcopy(packet); duplicate["stdout"] += "sampling_spr_enabled\t1\n"
            with self.assertRaises(ValueError):
                check_observation(duplicate, config, run, binding)

    def test_invalid_combinations_and_exclusive_native_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampling-spr-errors-") as temporary:
            directory = Path(temporary)
            missing = directory / "must-not-open.pb"
            base = [OPTIONS.ogi, "--format", "native", "--sample-trees", "4", "--sample-workers", "4"]
            for flags in (["--sample-spr", "--sample-spr-moves", "65"], ["--sample-spr", "--sample-spr-attempts", "0"],
                    ["--sample-spr", "--sample-materialize"], ["--sample-spr", "--sample-save-prefix", directory / "bad"],
                    ["--sample-spr", "--sample-view-map-prefix", directory / "bad"],
                    ["--sample-spr", "--sample-export-workers", "4"], ["--sample-spr", "--dump"]):
                failed = self.invoke([*base, *flags, missing], False)
                self.assertNotIn("cannot open input", failed.stderr)
            run = recipe()
            source, _, _ = self.bootstrap(directory, run)
            prefix = directory / "blocked"
            blocked = Path(f"{prefix}.sample-12.spr.pb"); blocked.write_bytes(b"preexisting")
            config = {"mode": "source_view", "storage": "chain", "workers": 4}
            failed = self.invoke(command_for(OPTIONS.ogi, source, config, run, prefix), False)
            self.assertEqual(blocked.read_bytes(), b"preexisting")
            values = metrics(failed.stdout)
            self.assertEqual(values["sampling_spr_succeeded"], "4")
            self.assertEqual(values["sampling_spr_failed"], "0")
            for logical in logical_ids(run):
                self.assertEqual(values[f"sample_{logical}_spr_status"], "succeeded")
            # Existing CLI serial-export convention stops at the first failed
            # exclusive open; kernel siblings have already joined successfully.
            self.assertFalse(Path(f"{prefix}.sample-13.spr.pb").exists())
            # A structurally valid, non-unary source with duplicate names must
            # fail, never silently rename scientific sample identity.
            duplicate = directory / "duplicates.pb"
            duplicate.write_bytes(tiny_fixture().replace(b"\x12\x05leafA", b"\x12\x05alias").replace(b"\x12\x05leafB", b"\x12\x05alias"))
            rejected = self.invoke(command_for(OPTIONS.ogi, duplicate, config, run), False)
            self.assertIn("unique", rejected.stderr.lower())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--spr-verifier", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
