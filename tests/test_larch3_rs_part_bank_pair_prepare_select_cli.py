#!/usr/bin/env python3
"""Immediate nonidentity B preparation keeps fresh whole search authority."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import unittest

import test_larch3_rs_part_bank_pair_uncached_identity_cli as previous

old = previous.old
CLI_CALLS = 0
CENSOR_STAGES = previous.CENSOR_STAGES
CALL_MATRIX = dict(previous.CALL_MATRIX)
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class ImmediatePrepareSelectCli(previous.UncachedOriginalIdentityCli):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
                               "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
                              input=script, text=True, capture_output=True, timeout=45)

    def query_fields(self, actual, pool, observations, mode, *args, **kwargs):
        declared, expected, row = super().query_fields(actual, pool, observations, mode, *args, **kwargs)
        cached = self.row(actual, "rs_part_bank_bnb_cached winner ")
        da = declared["a"]["derivations"]
        classes = len(set(zip(observations[0], *observations[1])))
        for result in (row, cached):
            self.assertEqual(result["conditioned_b_rebuilds"], str(da-1))
            self.assertEqual((result["conditioned_b_preparation_seed_verifications"],
                              result["conditioned_b_preparation_seed_work"]), ("0", "0"))
            self.assertEqual((result["conditioned_b_search_identity_verifications"],
                              result["conditioned_b_selections_completed"],
                              result["conditioned_b_selections_verified"]), (str(da),) * 3)
            self.assertEqual(result["conditioned_b_search_identity_work"], str(83 * classes * da))
            self.assertEqual((result["identity_work"], result["verification_work"]), (str(83 * classes),) * 2)
            self.assertEqual(int(result["conditioned_b_preparation_work"]) > 0, da > 1)
            self.assertGreater(int(result["conditioned_correspondence_work"]), 0)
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
        print(json.dumps(dict(case="part-bank-pair-immediate-prepare-select-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
            observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
