#!/usr/bin/env python3
"""Actual three-round bytes, exhaustive tiny science and accumulated merge."""
import argparse
import csv
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from generate_workloads import integer, message, varint
from session_evidence import (SESSION_FIELDS, candidate_prefix, check_session, prove_session_exports,
                              verify_session_exports)
from scored_spr_evidence import tree_topology
from test_scored_spr_campaign import native_fixture, tiny_fitch, tiny_snapshot, metrics
from test_fitch_campaign import parse
from test_merge_campaign import dump, tree_count_and_validate
from compare_loaders import compare


def native_session_fixture(zero=False):
    parents = (None, 0, 1, 1, 1)
    states = ((0, 0, 0), (1, 1, 1), (1, 0, 0), (1, 1, 1), (0, 1, 1))
    if zero:
        states = ((0, 0, 0),) * 5
    result = bytearray()
    for node in range(1, 5):
        parent = parents[node]
        edge = integer(1, 200 + node) + integer(2, parent) + integer(3, 0 if node == 1 else node - 2) + integer(4, node)
        for site in range(3):
            if states[node][site] != states[parent][site]:
                edge += message(5, integer(1, site + 1) + integer(2, states[parent][site]) + message(3, varint(states[node][site])))
        edge += b"\x35" + struct.pack("<f", -0.0 if node == 1 else float(node + 1))
        result += message(1, edge)
    for node in reversed(range(5)):
        encoded = integer(1, node)
        if node >= 2:
            encoded += message(2, b"x" + bytes((ord("0") + node - 2,)))
        result += message(2, encoded)
    return bytes(result + message(3, b"session") + message(4, b"AAA"))


def recipe(leaves=3, seed=1):
    return {"count": 4, "search_rounds": 3, "seed": seed, "max_attempts": 64,
            "normalization_bytes": 16 << 20, "job_bytes": 16 << 20, "merge_bytes": 16 << 20,
            "aggregate_bytes": 256 << 20, "tile_sites": 16, "max_active_sites": 1000000,
            "max_node_site_work": 1000000000, "expected_leaves": leaves, "address_space_bytes": 96 << 30}


def command(source, prefix=None, storage="chain", genomes="copied", workers=4, seed=1):
    result = [str(OPTIONS.ogi), "--format", "native", "--storage", storage, "--genomes", genomes,
              "--workers", "1", "--memory-bytes", str(256 << 20), "--scored-spr-session",
              "--scored-spr-rounds", "3", "--scored-spr-workers", str(workers), "--scored-spr-candidates", "4",
              "--scored-spr-job-bytes", str(16 << 20), "--scored-spr-merge-bytes", str(16 << 20), "--scored-spr-seed", str(seed)]
    if prefix is not None:
        result += ["--scored-spr-save-prefix", str(prefix)]
    return result + [str(source)]


class ScoredSprSessionCampaign(unittest.TestCase):
    def invoke(self, args):
        child = subprocess.run(args, capture_output=True, text=True, timeout=90)
        self.assertEqual(child.returncode, 0, child.stderr)
        return child

    def test_actual_no_export_metrics_and_partial_export_rejection(self):
        with tempfile.TemporaryDirectory(prefix="ogi-session-no-export-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            source.write_bytes(native_session_fixture())
            binding = {"nodes": 5, "edges": 4, "leaves": 3, "score": 6, "ua_score": 3, "topology": tree_topology(source)}
            for workers in (1, 4):
                config = {"storage": "chain", "genomes": "copied", "scored_spr_workers": workers}
                exported = metrics(self.invoke(command(source, directory / f"proof-{workers}", workers=workers)).stdout)
                timed = metrics(self.invoke(command(source, workers=workers)).stdout)
                expected = check_session(exported, config, recipe(), binding)
                self.assertEqual(check_session(timed, config, recipe(), binding), expected)
                for round_index in range(3):
                    key = f"session_round_{round_index}_export_budget_bytes"
                    self.assertNotIn(key, timed)
                    missing = dict(exported)
                    del missing[key]
                    with self.assertRaises(ValueError, msg=key):
                        check_session(missing, config, recipe(), binding)
                for key in ("session_initial_export_budget_bytes", "session_final_export_budget_bytes", "session_export_limit_bytes",
                            "session_export_owned_live_bytes", "session_export_owned_peak_bytes", "session_export_scratch_owned_peak_bytes",
                            "session_export_allocation_count", "session_export_tracked_copy_bytes"):
                    self.assertEqual(int(timed[key]), 0)
                    damaged = {**timed, key: "1"}
                    with self.assertRaises(ValueError, msg=key):
                        check_session(damaged, config, recipe(), binding)
                with self.assertRaises(ValueError):
                    check_session({**timed, "session_round_0_export_budget_bytes": "0"}, config, recipe(), binding)
                for key in ("session_initial_export_budget_bytes", "session_final_export_budget_bytes"):
                    with self.assertRaises(ValueError, msg=key):
                        check_session({**exported, key: "0"}, config, recipe(), binding)
                missing = dict(timed)
                del missing["session_initial_export_budget_bytes"]
                with self.assertRaises(ValueError):
                    check_session(missing, config, recipe(), binding)

    def test_two_actual_promotions_every_round_science_and_bytes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-session-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"
            source.write_bytes(native_session_fixture())
            original = source.read_bytes()
            canonical = None
            for storage in ("chain", "cdra"):
                for genomes in ("copied", "shared"):
                    for workers in (1, 4):
                        prefix = directory / f"{storage}-{genomes}-{workers}"
                        invocation = command(source, prefix, storage, genomes, workers)
                        values = metrics(self.invoke(invocation).stdout)
                        config = {"storage": storage, "genomes": genomes, "scored_spr_workers": workers}
                        binding = {"nodes": 5, "edges": 4, "leaves": 3, "score": 6, "ua_score": 3, "topology": tree_topology(source)}
                        signature = check_session(values, config, recipe(), binding)
                        normalized = Path(f"{prefix}.normalized.pb")
                        initial = tiny_fitch(parse(source), parse(normalized), Path(f"{prefix}.normalized.map"), 0)
                        self.assertEqual((initial["score"], initial["ua_score"]), (6, 3))
                        preliminary = verify_session_exports(prefix, recipe())
                        self.assertEqual(preliminary["promotions"], 2)
                        self.assertEqual([row["journal"]["incumbent_score"] for row in preliminary["rounds"]], [6, 5, 4])
                        self.assertEqual([row["journal"]["selected_score"] for row in preliminary["rounds"]], [5, 4, 4])
                        proven, winners = {}, [normalized]
                        for row in preliminary["rounds"]:
                            round_index = row["round"]
                            incumbent = parse(Path(row["source"]))
                            scores = {}
                            for outcome in row["proposal_selection"]["outcomes"]:
                                self.assertEqual(outcome["status"], "scored")
                                logical_id = outcome["id"]
                                cp = f"{prefix}.round-{round_index}.candidate-{logical_id}"
                                snapshot, output = parse(Path(cp + ".snapshot.pb")), parse(Path(cp + ".fitch.pb"))
                                tiny_snapshot(incumbent, snapshot, Path(cp + ".spr.tsv"))
                                scores[logical_id] = tiny_fitch(snapshot, output, Path(cp + ".fitch.map"), logical_id)
                            proven[round_index] = scores
                            if row["proposal_selection"]["improved"]:
                                winners.append(Path(f"{prefix}.round-{round_index}.candidate-{row['proposal_selection']['selected_id']}.fitch.pb"))
                        complete = verify_session_exports(prefix, recipe(), proven)
                        self.assertEqual((complete["promotions"], complete["score"]), (2, 4))
                        self.assertEqual(int(values["merge_graphs_added"]), 3)
                        if OPTIONS.spr_verifier and OPTIONS.larch2:
                            programs = {"ogi": OPTIONS.ogi, "fitch_verifier": OPTIONS.fitch_verifier,
                                        "spr_verifier": OPTIONS.spr_verifier, "larch2": OPTIONS.larch2}
                            def invoke(args, phase, logical_id=None, dump=False, round_index=None):
                                child = self.invoke(args)
                                return {"returncode": child.returncode, "timed_out": False, "stdout": child.stdout,
                                        "stderr": child.stderr, "metrics": metrics(child.stdout)}
                            proof = prove_session_exports(source, prefix, values, programs, invoke, recipe())
                            self.assertEqual(len(proof["artifacts"]), 64)
                            self.assertEqual(len(proof["accumulated_inputs"]), 3)
                            self.assertEqual(sum(len(row["independent_fitch"]) for row in proof["rounds"]), 12)
                        else:
                            actual, _ = dump(OPTIONS.ogi, [Path(f"{prefix}.merged.pb")], merge=False, extra=("--validate",))
                            tree_count_and_validate(actual)
                            if OPTIONS.larch2:
                                oracle, _ = dump(OPTIONS.larch2, winners)
                                compare(actual, oracle)
                        retained = {path.name[len(prefix.name):]: path.read_bytes() for path in sorted(directory.glob(prefix.name + ".*"))}
                        self.assertEqual(len(retained), 64)
                        if canonical is None:
                            canonical = retained
                        self.assertEqual(retained, canonical)
                        self.assertEqual(source.read_bytes(), original)
                        # Mutations are applied to REAL successful observations.
                        for field, damaged in {
                            "session_normalization_count": 2, "session_promotions": 1, "session_round_1_previous_generation": 0,
                            "session_round_1_incumbent_score": 6, "session_round_2_generation": 3,
                            "session_round_0_selected_id": 3, "session_round_0_committed": 0,
                            "session_round_1_scored_spr_0_initial_state": int(values["session_round_1_scored_spr_0_initial_state"]) ^ 1,
                            "session_round_1_scored_spr_0_proposal_1_state_after": int(values["session_round_1_scored_spr_0_proposal_1_state_after"]) ^ 1,
                            "session_round_1_scored_spr_0_validation_score": int(values["session_round_1_scored_spr_0_validation_score"]) + 1,
                            "session_round_1_batch_aggregate_reserved_bytes": int(values["session_round_1_batch_aggregate_reserved_bytes"]) + 1,
                            "owned_live_bytes": int(values["owned_live_bytes"]) + 1,
                            "tracked_copy_bytes": int(values["tracked_copy_bytes"]) + 1,
                            "acquired_virtual_arena_bytes": int(values["acquired_virtual_arena_bytes"]) + 1,
                            "virtual_arena_peak_upper_bound_bytes": int(values["virtual_arena_peak_upper_bound_bytes"]) + 1,
                            "index_bytes": int(values["index_bytes"]) + 1,
                            "metadata_bytes": int(values["metadata_bytes"]) + 1,
                            "session_round_0_batch_seconds": str(float(values["total_seconds"]) + 1),
                        }.items():
                            with self.assertRaises(ValueError, msg=field):
                                check_session({**values, field: str(damaged)}, config, recipe(), binding)
                        self.assertTrue(signature)
                        self.assertNotEqual(subprocess.run(invocation, capture_output=True, text=True, timeout=30).returncode, 0)
                        self.assertEqual({path.name[len(prefix.name):]: path.read_bytes() for path in directory.glob(prefix.name + ".*")}, retained)

    def test_journal_predecessor_and_stream_corruptions(self):
        with tempfile.TemporaryDirectory(prefix="ogi-session-corrupt-") as temporary:
            directory = Path(temporary)
            source, prefix = directory / "source.pb", directory / "proof"
            source.write_bytes(native_session_fixture())
            self.invoke(command(source, prefix))
            path = Path(f"{prefix}.session.tsv")
            original = path.read_text()
            rows = list(csv.reader(original.splitlines(), delimiter="\t"))
            self.assertEqual(tuple(rows[0]), SESSION_FIELDS)
            for field in SESSION_FIELDS:
                changed = [row[:] for row in rows]
                at = rows[0].index(field)
                changed[2][at] = str(int(changed[2][at]) + 1)
                path.write_text("\n".join("\t".join(row) for row in changed) + "\n")
                with self.assertRaises(ValueError, msg=field):
                    verify_session_exports(prefix, recipe())
            path.write_text(original)
            predecessor = Path(f"{prefix}.round-1.incumbent.pb")
            original = predecessor.read_bytes()
            predecessor.write_bytes(Path(f"{prefix}.round-0.incumbent.pb").read_bytes())
            with self.assertRaises(ValueError):
                verify_session_exports(prefix, recipe())
            predecessor.write_bytes(original)
            proposals = Path(f"{prefix}.round-1.proposals.tsv")
            original = proposals.read_text()
            rows = list(csv.reader(original.splitlines(), delimiter="\t"))
            for field in ("state_before", "state_after", "src", "dst", "accepted", "code", "offset"):
                changed = [row[:] for row in rows]
                at = rows[0].index(field); changed[1][at] = str(int(changed[1][at]) + 1)
                proposals.write_text("\n".join("\t".join(row) for row in changed) + "\n")
                with self.assertRaises(ValueError, msg=field):
                    verify_session_exports(prefix, recipe())
            proposals.write_text(original)
            verify_session_exports(prefix, recipe())

    def test_no_improvement_and_exhaustion_keep_all_three_rounds(self):
        with tempfile.TemporaryDirectory(prefix="ogi-session-controls-") as temporary:
            directory = Path(temporary)
            for kind in ("zero", "single"):
                source, prefix = directory / f"{kind}.pb", directory / kind
                source.write_bytes(native_session_fixture(True) if kind == "zero" else native_fixture("single"))
                values = metrics(self.invoke(command(source, prefix)).stdout)
                r = recipe(leaves=3 if kind == "zero" else 1)
                checked = verify_session_exports(prefix, r)
                self.assertEqual((checked["promotions"], checked["score"]), (0, 0))
                self.assertEqual(int(values["session_completed_rounds"]), 3)
                self.assertEqual(int(values["session_normalization_count"]), 1)
                self.assertEqual(int(values["merge_graphs_added"]), 1)
                states = []
                for row in checked["rounds"]:
                    states.append(row["proposal_selection"]["outcomes"][0]["initial_state"])
                    if kind == "single":
                        self.assertTrue(all(item["status"] == "exhausted" for item in row["proposal_selection"]["outcomes"]))
                self.assertEqual(len(set(states)), 3)
                if kind == "single":
                    self.assertFalse(list(directory.glob(prefix.name + ".round-*.candidate-*")))
                actual, _ = dump(OPTIONS.ogi, [Path(f"{prefix}.merged.pb")], merge=False, extra=("--validate",))
                self.assertEqual(tree_count_and_validate(actual), 1)

    def test_invalid_session_cli_and_legacy_mode(self):
        with tempfile.TemporaryDirectory(prefix="ogi-session-invalid-") as temporary:
            directory = Path(temporary)
            source = directory / "source.pb"; source.write_bytes(native_session_fixture())
            for flags in (("--scored-spr-rounds", "0"), ("--scored-spr-merge-bytes", "0"), ("--scored-spr-workers", "0"),
                          ("--scored-spr-candidates", "0"), ("--scored-spr-job-bytes", "0"), ("--memory-bytes", "1"),
                          ("--fitch",), ("--sample-trees", "1"), ("--spr-moves", "1")):
                result = subprocess.run([str(OPTIONS.ogi), "--format", "native", "--scored-spr-session", *flags, str(source)],
                                        capture_output=True, text=True, timeout=30)
                self.assertNotEqual(result.returncode, 0, flags)
            legacy = self.invoke([str(OPTIONS.ogi), "--format", "native", "--scored-spr", "--scored-spr-job-bytes", str(16 << 20),
                                  "--memory-bytes", str(256 << 20), str(source)])
            self.assertEqual(metrics(legacy.stdout)["operation"], "scored_spr")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--ogi", required=True, type=Path)
    parser.add_argument("--fitch-verifier", required=True, type=Path)
    parser.add_argument("--spr-verifier", type=Path)
    parser.add_argument("--larch2", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
