#!/usr/bin/env python3
"""Reuse original B only for the original A identity, with fresh whole seeds."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import test_larch3_rs_part_bank_pair_select_cli as previous
import test_larch3_rs_part_bank_pair_cached_cli as cached_suite

literal, old = cached_suite.literal, cached_suite.old
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {
    "nonzero_A_partition_zerozero_and_reversed_carrier_three_reload": 8,
    "strict_partitioned_RIGHT_donor_orders_three_reload": 16,
    "first_TOTAL_UA_ties_three_reload": 8,
    "singleton_sides_and_discarded_B_only_three_reload": 12,
    "patterned_multirow_and_nonzero_B_zerozero_three_reload": 8,
    "saved_product_work_byte_censors_and_current_exact_recovery": 12,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class RsPartBankPairIdentityReuseCli(unittest.TestCase):
    rows = staticmethod(previous.RsPartBankPairSelectCli.rows)
    row = previous.RsPartBankPairSelectCli.row
    success = previous.RsPartBankPairSelectCli.success
    retired = previous.RsPartBankPairSelectCli.retired
    inputs = staticmethod(previous.RsPartBankPairSelectCli.inputs)
    begin = staticmethod(previous.RsPartBankPairSelectCli.begin)
    bank_fields = previous.RsPartBankPairSelectCli.bank_fields
    full_score = previous.RsPartBankPairSelectCli.full_score
    owned_fresh = previous.RsPartBankPairSelectCli.owned_fresh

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
        row, expected = previous.RsPartBankPairSelectCli.bounded_fields(
            self, actual, declared, observations, mode, cached=cached, name=name, charge_probe=charge_probe)
        da = declared["a"]["derivations"]
        if cached:
            self.assertEqual(declared["a"]["coordinates"][0], (0, 0, 0))
            self.assertEqual((row["conditioned_prefixes_completed"], row["conditioned_a_materializations"],
                              row["conditioned_working_restorations"]), (str(da), str(da - 1), str(da - 1)))
            self.assertEqual((row["conditioned_b_rebuilds"], row["conditioned_b_preparation_seed_verifications"]),
                             (str(da - 1), "0"))
            self.assertEqual((row["conditioned_b_search_identity_verifications"], row["conditioned_b_selections_completed"],
                              row["conditioned_b_selections_verified"]), (str(da),) * 3)
            self.assertEqual(row["conditioned_b_final_verifications"], "0")
            for key in ("conditioned_b_preparation_work",):
                if da == 1:
                    self.assertEqual(row[key], "0")
                else:
                    self.assertGreater(int(row[key]), 0)
            self.assertEqual(row["conditioned_b_preparation_seed_work"], "0")
            self.assertGreater(int(row["preparation_work"]), 0)  # Original B is still prepared once.
            for key in ("conditioned_a_verification_work", "conditioned_b_selector_work",
                        "conditioned_correspondence_work", "conditioned_b_search_identity_work"):
                self.assertGreater(int(row[key]), 0)
            self.assertLessEqual(int(row["conditioned_b_preparation_seed_work"]),
                                 int(row["conditioned_b_preparation_work"]))
            self.assertLessEqual(int(row["conditioned_b_search_identity_work"]), int(row["conditioned_b_search_work"]))
        return row, expected

    def scenario(self, *args, **kwargs):
        return previous.RsPartBankPairSelectCli.scenario(self, *args, **kwargs)

    def test_nonzero_A_partition_zerozero_rebuilds(self):
        for first, storage in ((0, "chain"), (1, "cdra")):
            trees = (literal.display(first, first, partitioned=True),
                     literal.display(1 - first, 1 - first, donor=True, partitioned=True))
            values = ((18, 2),) * 3 + ((15, 2),) if first == 0 else ((15, 2),) + ((18, 2),) * 3
            with tempfile.TemporaryDirectory(prefix="ogi-pair-identity-nonzero-A-") as temporary:
                declared, expected, row = self.scenario(Path(temporary), trees, literal.observations(),
                                                         "partitioned", storage, values=values)
                self.assertEqual(declared["a"]["coordinates"], [(0, 0, 0), (1, 0, 0)])
                self.assertEqual((row["conditioned_b_rebuilds"], row["conditioned_b_preparation_seed_verifications"],
                                  row["conditioned_b_search_identity_verifications"]), ("1", "0", "2"))
                self.assertEqual(expected["selected"], 3 if first == 0 else 0)
                if first == 0:
                    self.assertEqual(tuple(row[k] for k in ("a_selected_partition", "a_left_choice", "a_right_choice",
                                                            "a_selected_derivation")), ("1", "0", "0", "1"))

    def test_RIGHT_domains_retained_donor_order(self):
        trees = cached_suite.right_display(), cached_suite.right_display(1, 0, donor=True), cached_suite.right_display(1, 1, donor=True)
        for mode in ("strict", "partitioned"):
            for order in ((1, 2), (2, 1)):
                values = ((18, 2),) * 2 if order == (1, 2) else ((18, 2),) * 3 + ((15, 2),)
                with tempfile.TemporaryDirectory(prefix="ogi-pair-identity-RIGHT-") as temporary:
                    declared, _, row = self.scenario(Path(temporary), trees, literal.observations(), mode, "cdra", order, values)
                    self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"]),
                                     (2, 1 if order == (1, 2) else 2))
                    self.assertEqual(row["conditioned_right_cache_solvers_prepared"], "0" if order == (1, 2) else "2")

    def test_first_total_ties_keep_original_UA(self):
        for mode in ("strict", "partitioned"):
            with tempfile.TemporaryDirectory(prefix="ogi-pair-identity-tie-") as temporary:
                _, expected, _ = self.scenario(Path(temporary),
                    (cached_suite.right_display(), cached_suite.right_display(1, 1, donor=True)), literal.observations(True), mode,
                    values=((2, 1), (2, 1), (2, 0), (2, 0)))
                self.assertEqual((expected["selected"], expected["value"]), (0, (2, 1)))

    def test_singleton_and_one_sided_domains(self):
        cases = ((cached_suite.right_display(),),
                 (cached_suite.right_display(), cached_suite.right_display(1, 0, donor=True)),
                 (cached_suite.right_display(), cached_suite.right_display(0, 1, donor=True)))
        for trees in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-identity-singleton-") as temporary:
                declared, expected, row = self.scenario(Path(temporary), trees, literal.observations(), "strict")
                self.assertEqual(expected["value"], (18, 2))
                self.assertEqual(row["conditioned_b_rebuilds"], str(declared["a"]["derivations"] - 1))
                self.assertEqual(row["conditioned_right_cache_solvers_prepared"], "0")

    def test_multirow_and_nonzero_B_zerozero(self):
        nonzero = "G", tuple((mask,) for mask in (4, 4, 4, 4, 4, 1, 2, 2, 4, 4))
        cases = ((literal.observations(), (3, 2, 1), ((18, 2),) * 12 + ((18, 2), (15, 2), (15, 2), (15, 2))),
                 (nonzero, (1, 2, 3), ((3, 0), (3, 0), (2, 0), (2, 0)) * 4))
        for observations, order, values in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-identity-multirow-") as temporary:
                declared, expected, row = self.scenario(Path(temporary), cached_suite.multirow_sources(), observations,
                                                         "partitioned", "cdra", order, values)
                self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"]), (4, 4))
                self.assertEqual((row["conditioned_b_rebuilds"], row["conditioned_b_preparation_seed_verifications"],
                                  row["conditioned_b_search_identity_verifications"], row["conditioned_right_cache_solvers_prepared"],
                                  row["conditioned_right_cache_partitions_prepared"]), ("3", "0", "4", "4", "8"))
                self.assertEqual(expected["selected"], 2 if observations is nonzero else 13)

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
        print(json.dumps(dict(case="conditioned-bank-pair-identity-reuse-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
