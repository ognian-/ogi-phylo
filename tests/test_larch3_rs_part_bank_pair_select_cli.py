#!/usr/bin/env python3
"""Cached numeric local B finish, full original output and held optimize controls."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_pair_select_oracle as selection
import test_larch3_rs_part_bank_pair_cached_cli as cached_suite

literal, old = cached_suite.literal, cached_suite.old
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {
    "strict_partitioned_chain_cdra_matched_three_owned_reloads": 16,
    "retained_first_contributor_only_three_owned_reloads": 4,
    "first_TOTAL_UA_ties_three_owned_reloads": 8,
    "identity_and_one_sided_three_owned_reloads": 12,
    "two_partition_asymmetric_constant_patterned_nonzero00_three_owned_reloads": 12,
    "saved_product_work_byte_censors_and_exact_recovery": 12,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class RsPartBankPairSelectCli(unittest.TestCase):
    rows = staticmethod(cached_suite.RsPartBankPairCachedCli.rows)
    row = cached_suite.RsPartBankPairCachedCli.row
    success = cached_suite.RsPartBankPairCachedCli.success
    retired = cached_suite.RsPartBankPairCachedCli.retired
    inputs = staticmethod(cached_suite.RsPartBankPairCachedCli.inputs)
    begin = staticmethod(cached_suite.RsPartBankPairCachedCli.begin)
    bank_fields = cached_suite.RsPartBankPairCachedCli.bank_fields
    full_score = cached_suite.RsPartBankPairCachedCli.full_score
    owned_fresh = cached_suite.RsPartBankPairCachedCli.owned_fresh

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS,
                               "--max-search-leaves", "10", "--max-node-site-work", str(old.WORK),
                               "--tile-sites", "4", *flags], input=script, text=True,
                              capture_output=True, timeout=45)

    def denied(self, actual, forbidden, label=None, restored=False):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertTrue(actual.stderr)
        for word in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
            self.assertNotIn(word, actual.stderr)
        self.assertFalse(forbidden.exists())
        self.assertEqual(list(forbidden.parent.glob(forbidden.name + ".tmp.*")), [])
        self.assertEqual(self.rows(actual, "rs_part_bank_bnb_cached winner "), [])
        if label is not None:
            rows = self.rows(actual, "rs_part_bank_restore bank ")
            self.assertIn(len(rows), (0, 1))
            if restored:
                self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
            CENSOR_STAGES.append(dict(case=label, restore_completed=bool(rows),
                                      stage="pair_operation_after_restore" if rows else "before_restore_completed",
                                      pair_result_published=False, provisional_selection_exposed=False))

    def bounded_fields(self, actual, declared, observations, mode, *, cached, name="winner", charge_probe=None):
        if not cached:
            row, expected = cached_suite.RsPartBankPairCachedCli.bounded_fields(
                self, actual, declared, observations, mode, cached=False, name=name, charge_probe=charge_probe)
            self._uncached = row
            self.assertNotIn("conditioned_b_selections_completed", row)
            self.assertNotIn("conditioned_b_selections_verified", row)
            return row, expected
        row = self.row(actual, "rs_part_bank_bnb_cached " + name + " ")
        row, expected = selection.cached_fields(self, row, declared, observations, mode, charge_probe)
        da = declared["a"]["derivations"]
        # The old public optimize path still has a full local B final display.
        # Cached select removes each local B final and the original A0 display.
        previous = getattr(self, "_uncached", None)
        if previous is not None:
            self.assertEqual(int(previous["conditioned_b_final_verifications"]), da)
            self.assertEqual(int(previous["materialized_nodes"]) - int(row["materialized_nodes"]), 19 * (da + 1))
            self.assertEqual(int(previous["materialized_clade_members"]) - int(row["materialized_clade_members"]), 48 * (da + 1))
            self.assertEqual(int(previous["temporary_restorations"]) - int(row["temporary_restorations"]), da)
            self.assertLess(int(row["topology_copy_bytes"]), int(previous["topology_copy_bytes"]))
            # All complete fixedbinary fixture emissions have N19/P9/S18.
            # Compare their actual copy charge without hardcoding sizeof.
            old_emissions = 2 * da + expected["counts"]["gains"] + 1
            new_emissions = da + expected["counts"]["gains"]
            self.assertEqual(int(row["topology_copy_bytes"]) * old_emissions,
                             int(previous["topology_copy_bytes"]) * new_emissions)
            self.assertEqual(int(row["conditioned_b_preparation_seed_verifications"]) + 1,
                             int(previous["conditioned_b_preparation_seed_verifications"]))
            self.assertLess(int(row["conditioned_b_preparation_seed_work"]),
                            int(previous["conditioned_b_preparation_seed_work"]))
            self.assertEqual(row["conditioned_b_preparation_seed_work"] == "0", da == 1)
            # Original B source IDs/layout can differ from the A0-emitted fold;
            # retain the fresh search seed, recording its actual measured work.
            self.assertGreater(int(row["conditioned_b_search_identity_work"]), 0)
            self.assertLessEqual(int(row["conditioned_b_search_identity_work"]), int(row["conditioned_b_search_work"]))
            for key in ("conditioned_b_search_identity_verifications",):
                self.assertEqual(row[key], previous[key])
                self.assertGreater(int(row[key]), 0)
            # The fresh A0 score uses the bank carrier, whose source layout can
            # differ from an emitted A0. Require actual whole-verification work.
            self.assertGreater(int(row["conditioned_a_verification_work"]), 0)
            self.assertLessEqual(int(row["conditioned_a_verification_work"]), int(row["conditioned_a_work"]))
        # Two-argument cached queries keep the public owned-display finish and
        # receive neither of the pair-only numeric-selection diagnostics.
        public_rows = (self.rows(actual, "rs_part_bank_bnb_cached probe ") +
                       self.rows(actual, "rs_part_bank_joint off "))
        for public in public_rows:
            self.assertNotIn("conditioned_b_selections_completed", public)
            self.assertNotIn("conditioned_b_selections_verified", public)
        return row, expected

    def scenario(self, *args, **kwargs):
        self._uncached = None
        return cached_suite.RsPartBankPairCachedCli.scenario(self, *args, **kwargs)

    def test_matched_modes_storage_reversed_carriers(self):
        for mode in ("strict", "partitioned"):
            for storage in ("chain", "cdra"):
                reverse = storage == "cdra"; first = int(reverse); second = 1 - first
                trees = (cached_suite.right_display(first, first), cached_suite.right_display(second, first, donor=True),
                         cached_suite.right_display(second, second, donor=True))
                values = ((15, 2),) + ((18, 2),) * 3 if reverse else ((18, 2),) * 3 + ((15, 2),)
                with tempfile.TemporaryDirectory(prefix="ogi-pair-select-matched-") as temporary:
                    declared, expected, row = self.scenario(Path(temporary), trees, literal.observations(), mode,
                                                             storage, (2, 1), values)
                    self.assertEqual(declared["a"]["derivations"], 2)
                    self.assertEqual((row["conditioned_b_selections_completed"], row["conditioned_b_selections_verified"],
                                      row["conditioned_b_final_verifications"]), ("2", "2", "0"))
                    self.assertEqual(expected["selected"], 0 if reverse else 3)

    def test_retained_order_excludes_later_B_only_change(self):
        trees = (cached_suite.right_display(), cached_suite.right_display(1, 0, donor=True),
                 cached_suite.right_display(1, 1, donor=True))
        with tempfile.TemporaryDirectory(prefix="ogi-pair-select-retained-") as temporary:
            declared, expected, row = self.scenario(Path(temporary), trees, literal.observations(), "strict",
                                                     "chain", (1, 2), ((18, 2),) * 2)
            self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"]), (2, 1))
            self.assertEqual(expected["selected"], 0)
            self.assertEqual(row["conditioned_right_cache_solvers_prepared"], "0")

    def test_first_total_ties_retain_original_UA(self):
        for mode in ("strict", "partitioned"):
            with tempfile.TemporaryDirectory(prefix="ogi-pair-select-tie-") as temporary:
                _, expected, row = self.scenario(Path(temporary),
                    (cached_suite.right_display(), cached_suite.right_display(1, 1, donor=True)), literal.observations(True), mode,
                    values=((2, 1), (2, 1), (2, 0), (2, 0)))
                self.assertEqual((expected["selected"], expected["value"]), (0, (2, 1)))
                self.assertEqual(row["conditioned_b_incumbents_verified"], "0")

    def test_identity_and_one_sided_selections(self):
        cases = ((cached_suite.right_display(),),
                 (cached_suite.right_display(), cached_suite.right_display(1, 0, donor=True)),
                 (cached_suite.right_display(), cached_suite.right_display(0, 1, donor=True)))
        for trees in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-select-identity-") as temporary:
                declared, expected, row = self.scenario(Path(temporary), trees, literal.observations(), "strict")
                self.assertEqual(expected["value"], (18, 2))
                self.assertEqual(row["conditioned_b_selections_verified"], str(declared["a"]["derivations"]))
                self.assertEqual(row["conditioned_right_cache_solvers_prepared"], "0")

    def test_partition_rows_nonzero_zerozero_and_strict_gain(self):
        # Explicit cases share only fixture topology; original observations
        # independently determine full16 values and the first winning tuple.
        nonzero00 = "G", tuple((mask,) for mask in (4, 4, 4, 4, 4, 1, 2, 2, 4, 4))
        cases = ((('A', ((2,),) * 10), (1, 2, 3), ((1, 1),) * 16),
                 (literal.observations(), (3, 2, 1), ((18, 2),) * 12 + ((18, 2), (15, 2), (15, 2), (15, 2))),
                 (nonzero00, (1, 2, 3), ((3, 0), (3, 0), (2, 0), (2, 0)) * 4))
        for observations, order, values in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-select-multirow-") as temporary:
                declared, expected, row = self.scenario(Path(temporary), cached_suite.multirow_sources(), observations,
                                                         "partitioned", "cdra", order, values)
                self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"]), (4, 4))
                self.assertEqual((row["conditioned_b_selections_verified"], row["conditioned_b_final_verifications"]), ("4", "0"))
                self.assertEqual(row["conditioned_right_cache_partitions_prepared"], "8")
                self.assertEqual(expected["selected"], {"A": 0, "G": 2}.get(observations[0], 13))
                if observations is nonzero00:
                    self.assertEqual(tuple(row[k] for k in ("b_selected_partition", "b_left_choice", "b_right_choice",
                                                            "b_selected_derivation")), ("1", "0", "0", "2"))

    def test_saved_product_work_byte_censors_and_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-cache-limits-") as temporary:
            root = Path(temporary); observations = literal.observations()
            trees = cached_suite.right_display(), cached_suite.right_display(1, 1, donor=True)
            paths = self.inputs(root, observations, trees); saved, output = root / "original.bank", root / "owned.pb"
            made = self.invoke(self.begin(paths) + f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
            self.retired(made); original = saved.read_bytes(); declared = literal.domain(trees, literal.ANCHOR_A, literal.ANCHOR_B)
            script = f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});'
            actual = self.invoke(script + f'rs_part_bank_retire(bank);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;')
            self.retired(actual); _, expected = self.bounded_fields(actual, declared, observations, "partitioned", cached=True)
            self.owned_fresh(actual, output, "winner", observations, expected)
            work = max(int(self.row(actual, "rs_part_bank_restore bank ")["work"]),
                       int(self.row(actual, "rs_part_bank_bnb_cached winner ")["work"]))
            for cap in (4, 3):
                changed = bytearray(original); struct.pack_into("<Q", changed, 8 + 6 * 8, cap)
                limited = root / f"product-{cap}.bank"; limited.write_bytes(changed); forbidden = root / f"product-{cap}.pb"
                attempt = self.invoke(f'rs_part_bank_restore(bank,"{limited}");rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});' +
                                      ("rs_part_bank_retire(bank);rs_drop(winner);objects;" if cap == 4 else f'rs_checkpoint(winner,"{forbidden}");'))
                if cap == 4:
                    self.retired(attempt); self.bounded_fields(attempt, declared, observations, "partitioned", cached=True)
                else:
                    self.denied(attempt, forbidden, "combined_product3", restored=True)
                self.assertEqual(limited.read_bytes(), changed)
            forbidden = root / "work.pb"
            self.denied(self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");',
                                    ("--max-node-site-work", str(work - 1))), forbidden, "current_work_one_below_max_observed_operation")
            for flag in ("--working-bytes", "--score-bytes", "--output-bytes", "--controller-bytes", "--aggregate-bytes"):
                forbidden = root / (flag[2:] + ".pb")
                self.denied(self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");', (flag, "1")), forbidden, flag)
            recovered = self.invoke(script + "rs_part_bank_retire(bank);rs_drop(winner);objects;", ("--max-node-site-work", str(work)))
            self.retired(recovered); self.bounded_fields(recovered, declared, observations, "partitioned", cached=True)
            self.assertEqual(saved.read_bytes(), original)
            self.assertEqual(list(root.glob("*.tmp.*")), [])


def main():
    global OPTIONS
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file():
        parser.error("--larch3 must identify an existing executable")
    try:
        result = unittest.main(argv=[sys.argv[0], *arguments], exit=False).result
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")
        return 0 if result.wasSuccessful() else 1
    finally:
        print(json.dumps(dict(case="conditioned-bank-pair-select-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
