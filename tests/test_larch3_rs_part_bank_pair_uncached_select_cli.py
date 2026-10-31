#!/usr/bin/env python3
"""Uncached numeric local finish; full literal witnesses and owned global result."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import test_larch3_rs_part_bank_secondary_donors_cli as prior

literal, old, model = prior.literal, prior.old, prior.model
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {
    "strict_partitioned_storage_reversed_original_three_reloads": 32,
    "first_TOTAL_UA_ties_three_reloads": 16,
    "singleton_identity_and_B_strict_gain_three_reloads": 16,
    "literal_D6_three_reloads": 8,
    "current_work_bytes_classes_selector_censors_recovery": 8,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class UncachedSelectionCli(unittest.TestCase):
    rows = staticmethod(prior.SecondaryDonorsCli.rows)
    row = prior.SecondaryDonorsCli.row
    success = prior.SecondaryDonorsCli.success
    retired = prior.SecondaryDonorsCli.retired
    inputs = staticmethod(prior.SecondaryDonorsCli.inputs)
    full_score = prior.SecondaryDonorsCli.full_score
    owned_fresh = prior.SecondaryDonorsCli.owned_fresh
    begin = prior.SecondaryDonorsCli.begin
    bank_fields = prior.SecondaryDonorsCli.bank_fields
    update_fields = prior.SecondaryDonorsCli.update_fields
    query_script = prior.SecondaryDonorsCli.query_script
    audit_outputs = prior.SecondaryDonorsCli.audit_outputs
    scenario = prior.SecondaryDonorsCli.scenario

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
                               "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
                              input=script, text=True, capture_output=True, timeout=45)

    def query_fields(self, actual, pool, observations, mode, second=literal.ANCHOR_B):
        declared, expected, cached = prior.SecondaryDonorsCli.query_fields(
            self, actual, pool, observations, mode, second)
        row = self.row(actual, "rs_part_bank_bnb uncached ")
        da = declared["a"]["derivations"]
        gains = expected["counts"]["gains"]
        classes = len(set(zip(observations[0], *observations[1])))
        self.assertEqual(tuple(row[k] for k in ("conditioned_b_final_verifications",
            "conditioned_b_selections_completed", "conditioned_b_selections_verified")), ("0", str(da), str(da)))
        self.assertEqual(tuple(row[k] for k in ("conditioned_a_materializations", "conditioned_working_restorations",
            "conditioned_b_search_identity_verifications")), (str(da-1), str(da-1), str(da)))
        self.assertEqual(tuple(row[k] for k in ("conditioned_b_rebuilds", "conditioned_b_preparation_seed_verifications")),
                         (str(da-1),) * 2)
        self.assertEqual(row["temporary_restorations"], str(gains))
        self.assertEqual((row["materialized_nodes"], row["materialized_clade_members"]),
                         (str(19 * (da + gains)), str(48 * (da + gains))))
        for key in ("conditioned_a_verification_work", "conditioned_b_search_identity_work"):
            self.assertEqual(row[key], str(83 * classes * da))
        self.assertEqual(row["conditioned_b_preparation_seed_work"], str(83 * classes * (da-1)))
        self.assertEqual((row["identity_work"], row["verification_work"]), (str(83 * classes),) * 2)
        self.assertFalse(any(key.startswith("conditioned_right_") and key != "conditioned_right_branches" for key in row))
        self.assertEqual(int(row["working_peak_bytes"]) > 0, da > 1)
        # Both modes omit A0 and both local finishes are numeric.
        self.assertEqual(int(row["topology_copy_bytes"]) * (da + gains),
                         int(cached["topology_copy_bytes"]) * (da + gains))
        self.assertEqual(row["temporary_restorations"], cached["temporary_restorations"])
        return declared, expected, row

    def test_modes_storage_reversed_original(self):
        for mode in ("strict", "partitioned"):
            for storage in ("chain", "cdra"):
                for original in (0, 1):
                    factory = prior.historical.right_display if mode == "strict" else lambda a, b, donor=False: literal.display(a, b, donor=donor, partitioned=True)
                    trees = factory(original, original), factory(original, 1-original, donor=True), factory(1-original, original, donor=True)
                    actions = (("pair", 1), ("legacy", 2)) if storage == "chain" else (("legacy", 2), ("pair", 1))
                    values = ((15, 2),) + ((18, 2),) * 3 if original else ((18, 2),) * 3 + ((15, 2),)
                    with tempfile.TemporaryDirectory(prefix="ogi-uncached-select-mode-") as temporary:
                        self.scenario(Path(temporary), trees, actions, literal.observations(), mode, storage, values)

    def test_first_TOTAL_UA_ties(self):
        for mode in ("strict", "partitioned"):
            for storage in ("chain", "cdra"):
                trees = prior.historical.right_display(), prior.historical.right_display(0, 1, donor=True), prior.historical.right_display(1, 0, donor=True)
                with tempfile.TemporaryDirectory(prefix="ogi-uncached-select-tie-") as temporary:
                    _, expected, _ = self.scenario(Path(temporary), trees, (("pair", 1), ("legacy", 2)),
                        literal.observations(True), mode, storage, ((2, 1), (2, 1), (2, 0), (2, 0)))
                    self.assertEqual((expected["selected"], expected["value"]), (0, (2, 1)))

    def test_singleton_identity_and_B_strict_gain(self):
        for mode, storage in (("strict", "chain"), ("partitioned", "cdra")):
            for gain in (False, True):
                trees = (prior.historical.right_display(1, 0), prior.historical.right_display(1, 1, donor=True)) if gain else (prior.historical.right_display(),)
                with tempfile.TemporaryDirectory(prefix="ogi-uncached-select-single-") as temporary:
                    _, expected, row = self.scenario(Path(temporary), trees, (("pair", 1),) if gain else (),
                        literal.observations(), mode, storage, ((18, 2), (15, 2)) if gain else ((18, 2),))
                    self.assertEqual(row["conditioned_a_materializations"], "0")
                    self.assertEqual((expected["selected"], row["temporary_restorations"], row["materialized_nodes"]),
                                     (1, "1", "38") if gain else (0, "0", "19"))

    def test_literal_D6(self):
        # B0=((e,f),g), B1=(e,(f,g)), B2=((e,g),f), all opposite h.
        # These are explicit raw trees; no native topology/score is an input.
        for mode, storage in (("strict", "chain"), ("partitioned", "cdra")):
            a0, a1 = ("d", (("a", "b"), "c")), ("d", ("a", ("b", "c")))
            b0, b1, b2 = ("h", (("e", "f"), "g")), ("h", ("e", ("f", "g"))), ("h", (("e", "g"), "f"))
            trees = ((a0, b0), ("i", "j")), ((a0, "i"), (b1, "j")), ((a1, "i"), (b0, "j")), ((a0, "i"), (b2, "j"))
            with tempfile.TemporaryDirectory(prefix="ogi-uncached-select-D6-") as temporary:
                declared, expected, row = self.scenario(Path(temporary), trees,
                    (("pair", 1), ("legacy", 2), ("pair", 3)), literal.observations(), mode, storage,
                    ((18, 2), (18, 2), (18, 2), (18, 2), (15, 2), (18, 2)))
                self.assertEqual((declared["derivations"], expected["selected"], row["conditioned_b_selections_verified"]), (6, 4, "2"))

    def test_current_caps_and_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ogi-uncached-select-limits-") as temporary:
            root = Path(temporary); observations = literal.observations()
            trees = prior.historical.right_display(1, 0), prior.historical.right_display(1, 1, donor=True)
            paths = self.inputs(root, observations, trees)
            setup = self.begin(paths[0], "strict") + old.load(paths[1], "donor") + prior.add_pair() + "rs_drop(donor);"
            query = f'rs_part_bank_bnb(uncached,bank,{literal.SELECTOR_B});'
            measured = self.invoke(setup + query + "rs_part_bank_retire(bank);rs_score(uncached);rs_drop(uncached);objects;")
            self.retired(measured); self.full_score(measured, "uncached", observations, (15, 2))
            work = max(int(row["work"]) for prefix in ("rs_part_bank_begin bank ", "rs_part_bank_add_pair bank ", "rs_part_bank_bnb uncached ") for row in self.rows(measured, prefix))
            for label, flags in (("one_less_current_max_observed_operation", ("--max-node-site-work", str(work-1))),
                                 ("complete_class_censor", ("--max-active-sites", "5")),
                                 ("tiny_output_actual_stage", ("--output-bytes", "1")),
                                 ("tiny_working_actual_stage", ("--working-bytes", "1")),
                                 ("tiny_query_actual_stage", ("--score-bytes", "1")),
                                 ("overlapping_selector", ())):
                forbidden = root / (label + ".pb")
                command = query if label != "overlapping_selector" else f'rs_part_bank_bnb(uncached,bank,{literal.SELECTOR_A});'
                actual = self.invoke(setup + command + f'rs_checkpoint(uncached,"{forbidden}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr); self.assertTrue(actual.stderr)
                self.assertFalse(forbidden.exists()); self.assertEqual(list(root.glob("*.tmp.*")), [])
                pair_rows = self.rows(actual, "rs_part_bank_bnb uncached ")
                if label == "tiny_working_actual_stage":
                    # A0 needs no owned working display. The complete pair is
                    # published before its checkpoint's one-byte reload fails.
                    self.assertEqual(len(pair_rows), 1)
                    declared = model.domain(trees, "strict")
                    proxy = prior.SimpleNamespace(returncode=actual.returncode, stderr=actual.stderr,
                        stdout=actual.stdout.replace("rs_part_bank_bnb uncached ", "rs_part_bank_bnb winner "))
                    row, expected = prior.historical.previous.RsPartBankPairBnbCli.scientific(
                        self, proxy, declared, observations, "strict")
                    self.assertEqual(expected["values"], ((18, 2), (15, 2)))
                    self.assertEqual(tuple(row[k] for k in ("working_peak_bytes", "working_allocations",
                        "conditioned_a_materializations", "conditioned_working_restorations",
                        "conditioned_b_preparation_work", "conditioned_b_preparation_seed_work")), ("0",) * 6)
                    self.assertEqual(tuple(row[k] for k in ("conditioned_b_search_identity_verifications",
                        "conditioned_b_selections_completed", "conditioned_b_selections_verified")), ("1",) * 3)
                    classes = len(set(zip(observations[0], *observations[1])))
                    self.assertEqual((row["identity_work"], row["conditioned_a_verification_work"],
                        row["conditioned_b_search_identity_work"], row["verification_work"]), (str(83 * classes),) * 4)
                    self.assertEqual(self.rows(actual, "rs_checkpoint uncached "), [])
                else:
                    self.assertEqual(pair_rows, [])
                for word in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
                    self.assertNotIn(word, actual.stderr)
                CENSOR_STAGES.append(dict(case=label, add_completed=bool(self.rows(actual, "rs_part_bank_add_pair bank ")),
                    pair_result_published=bool(pair_rows), stage="owned_checkpoint_reload_after_complete_pair" if pair_rows
                    else "actual_completed_prefix_recorded_no_operation_only_byte_claim"))
            exact = self.invoke(setup + query + "rs_part_bank_retire(bank);rs_score(uncached);rs_drop(uncached);objects;",
                                ("--max-node-site-work", str(work)))
            self.retired(exact); self.full_score(exact, "uncached", observations, (15, 2))


def main():
    global OPTIONS
    parser = argparse.ArgumentParser(); parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file():
        parser.error("--larch3 must identify an existing executable")
    try:
        result = unittest.main(argv=[sys.argv[0], *arguments], exit=False).result
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")
        return 0 if result.wasSuccessful() else 1
    finally:
        print(json.dumps(dict(case="part-bank-pair-uncached-selection-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX, observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
