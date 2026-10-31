#!/usr/bin/env python3
"""Fresh A0 whole query seed on the owned bank carrier, without A0 emission."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import unittest

import test_larch3_rs_part_bank_pair_identity_reuse_cli as previous

literal, old = previous.literal, previous.old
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


class RsPartBankPairIdentitySeedCli(unittest.TestCase):
    rows = staticmethod(previous.RsPartBankPairIdentityReuseCli.rows)
    row = previous.RsPartBankPairIdentityReuseCli.row
    success = previous.RsPartBankPairIdentityReuseCli.success
    retired = previous.RsPartBankPairIdentityReuseCli.retired
    inputs = staticmethod(previous.RsPartBankPairIdentityReuseCli.inputs)
    begin = staticmethod(previous.RsPartBankPairIdentityReuseCli.begin)
    bank_fields = previous.RsPartBankPairIdentityReuseCli.bank_fields
    full_score = previous.RsPartBankPairIdentityReuseCli.full_score
    owned_fresh = previous.RsPartBankPairIdentityReuseCli.owned_fresh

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
        row, expected = previous.RsPartBankPairIdentityReuseCli.bounded_fields(
            self, actual, declared, observations, mode, cached=cached, name=name, charge_probe=charge_probe)
        if not cached:
            return row, expected
        da = declared["a"]["derivations"]
        self.assertEqual((row["conditioned_a_materializations"], row["conditioned_working_restorations"]),
                         (str(da - 1), str(da - 1)))
        self.assertEqual(row["identity_verifications"], "1")
        self.assertEqual(int(row["identity_verifications"]) + int(row["conditioned_a_materializations"]), da)
        self.assertEqual((row["seed_verified"], row["identity_nodes"], row["identity_classes"]),
                         ("1", "19", str(len(set(zip(observations[0], *observations[1]))))))
        # This current query's fresh whole A0 score establishes UB; the stored
        # preparation score is only a consistency check. B.select has its own
        # fresh whole seed and private cache, measured in separate work fields.
        self.assertGreater(int(row["identity_work"]), 0)
        self.assertLessEqual(int(row["identity_work"]), int(row["conditioned_a_verification_work"]))
        self.assertLessEqual(int(row["conditioned_a_verification_work"]), int(row["conditioned_a_work"]))
        self.assertEqual(row["conditioned_b_search_identity_verifications"], str(da))
        self.assertGreater(int(row["conditioned_b_search_identity_work"]), 0)
        self.assertLessEqual(int(row["conditioned_b_search_identity_work"]), int(row["conditioned_b_search_work"]))
        self.assertEqual((row["conditioned_b_preparation_seed_verifications"], row["conditioned_b_rebuilds"]),
                         ("0", str(da - 1)))
        if da == 1:
            self.assertEqual(row["conditioned_a_verification_work"], row["identity_work"])
            self.assertEqual((row["working_peak_bytes"], row["working_current_bytes"],
                              row["conditioned_a_materializations"], row["conditioned_working_restorations"]), ("0",) * 4)
            self.assertEqual((row["materialized_nodes"], row["materialized_clade_members"]), ("19", "48"))
            self.assertEqual(row["conditioned_b_preparation_seed_work"], "0")
        else:
            self.assertGreater(int(row["working_peak_bytes"]), 0)
        return row, expected

    def scenario(self, *args, **kwargs):
        return previous.RsPartBankPairIdentityReuseCli.scenario(self, *args, **kwargs)

    # Reuse the exact independent full literal programs: additional assertions
    # above measure this feature without changing the scientific domain/caps.
    def test_nonzero_A_partition_zerozero_rebuilds(self):
        previous.RsPartBankPairIdentityReuseCli.test_nonzero_A_partition_zerozero_rebuilds(self)

    def test_RIGHT_domains_retained_donor_order(self):
        previous.RsPartBankPairIdentityReuseCli.test_RIGHT_domains_retained_donor_order(self)

    def test_first_total_ties_keep_original_UA(self):
        previous.RsPartBankPairIdentityReuseCli.test_first_total_ties_keep_original_UA(self)

    def test_singleton_and_one_sided_domains(self):
        previous.RsPartBankPairIdentityReuseCli.test_singleton_and_one_sided_domains(self)

    def test_multirow_and_nonzero_B_zerozero(self):
        previous.RsPartBankPairIdentityReuseCli.test_multirow_and_nonzero_B_zerozero(self)

    def test_saved_product_work_byte_censors_and_recovery(self):
        previous.RsPartBankPairIdentityReuseCli.test_saved_product_work_byte_censors_and_recovery(self)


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
        print(json.dumps(dict(case="conditioned-bank-pair-identity-seed-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
