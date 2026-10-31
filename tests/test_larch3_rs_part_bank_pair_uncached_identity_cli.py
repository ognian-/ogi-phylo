#!/usr/bin/env python3
"""Fresh original whole query seed retains all literal uncached pair controls."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import unittest

import test_larch3_rs_part_bank_pair_uncached_reuse_cli as previous

old = previous.old
CLI_CALLS = 0
CENSOR_STAGES = previous.CENSOR_STAGES
CALL_MATRIX = dict(previous.CALL_MATRIX)
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class UncachedOriginalIdentityCli(previous.UncachedPreparedReuseCli):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
                               "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
                              input=script, text=True, capture_output=True, timeout=45)

    def query_fields(self, actual, pool, observations, mode, second=previous.previous.literal.ANCHOR_B):
        declared, expected, row = super().query_fields(actual, pool, observations, mode, second)
        cached = self.row(actual, "rs_part_bank_bnb_cached winner ")
        da = declared["a"]["derivations"]
        classes = len(set(zip(observations[0], *observations[1])))
        self.assertEqual(tuple(row[k] for k in ("conditioned_a_materializations", "conditioned_working_restorations")),
                         (str(da-1),) * 2)
        self.assertEqual(row["conditioned_a_verification_work"], str(83 * classes * da))
        self.assertEqual((row["identity_work"], row["verification_work"]), (str(83 * classes),) * 2)
        for key in ("conditioned_a_work", "conditioned_a_verification_work", "conditioned_correspondence_work",
                    "materialized_nodes", "materialized_clade_members", "topology_copy_bytes"):
            self.assertEqual(row[key], cached[key])
        self.assertEqual(row["conditioned_b_search_identity_verifications"], str(da))
        self.assertEqual(row["conditioned_b_search_identity_work"], str(83 * classes * da))
        self.assertEqual((row["conditioned_b_selections_completed"], row["conditioned_b_selections_verified"]), (str(da),) * 2)
        if da == 1:
            self.assertEqual(row["conditioned_a_work"], str(83 * classes + 3))
            self.assertEqual(tuple(row[k] for k in ("working_peak_bytes", "working_current_bytes", "working_allocations",
                                                    "conditioned_b_preparation_work", "conditioned_b_preparation_seed_work")), ("0",) * 5)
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
        print(json.dumps(dict(case="part-bank-pair-uncached-original-identity-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
            observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
