#!/usr/bin/env python3
"""Original B reuse retains fresh whole A0 and B selection without an A0 copy."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import unittest

import test_larch3_rs_part_bank_pair_uncached_select_cli as previous

old = previous.old
CLI_CALLS = 0
CENSOR_STAGES = previous.CENSOR_STAGES
CALL_MATRIX = {
    "strict_partitioned_storage_reversed_original_three_reloads": 32,
    "first_TOTAL_UA_ties_three_reloads": 16,
    "singleton_identity_and_B_strict_gain_three_reloads": 16,
    "literal_D6_three_reloads": 8,
    "current_work_bytes_classes_selector_censors_recovery": 8,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class UncachedPreparedReuseCli(previous.UncachedSelectionCli):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
                               "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
                              input=script, text=True, capture_output=True, timeout=45)

    def query_fields(self, actual, pool, observations, mode, second=previous.literal.ANCHOR_B):
        declared, expected, row = super().query_fields(actual, pool, observations, mode, second)
        cached = self.row(actual, "rs_part_bank_bnb_cached winner ")
        da = declared["a"]["derivations"]
        self.assertEqual((row["conditioned_b_rebuilds"], row["conditioned_b_preparation_seed_verifications"]),
                         (str(da-1),) * 2)
        self.assertEqual(row["conditioned_b_rebuilds"], cached["conditioned_b_rebuilds"])
        self.assertEqual(row["conditioned_b_preparation_seed_work"], cached["conditioned_b_preparation_seed_work"])
        self.assertEqual(tuple(row[k] for k in ("conditioned_a_materializations", "conditioned_working_restorations",
            "conditioned_b_search_identity_verifications", "conditioned_b_selections_verified")), (str(da-1), str(da-1), str(da), str(da)))
        # Both modes resolve B on the original carrier. Ordered option
        # correspondence remains charged outside B preparation.
        self.assertEqual(int(row["conditioned_correspondence_work"]) - int(cached["conditioned_correspondence_work"]), 0)
        if da == 1:
            self.assertEqual((row["conditioned_b_preparation_work"], row["conditioned_b_preparation_seed_work"]), ("0", "0"))
            self.assertEqual(row["working_peak_bytes"], "0")
            self.assertEqual((row["conditioned_a_materializations"], row["conditioned_working_restorations"]), ("0", "0"))
            self.assertEqual((cached["working_peak_bytes"], cached["conditioned_a_materializations"]), ("0", "0"))
        self.assertEqual((row["conditioned_b_final_verifications"], row["verification_completed"]), ("0", "1"))
        return declared, expected, row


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
        print(json.dumps(dict(case="part-bank-pair-uncached-prepared-reuse-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX, observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
