#!/usr/bin/env python3
"""Original raw B inside data never substitutes for current D, UA or whole seed."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import test_larch3_rs_part_bank_pair_left_dag_cli as previous

literal, old = previous.literal, previous.old
CLI_CALLS = 0
CALL_MATRIX = dict(previous.CALL_MATRIX)
CALL_MATRIX["distinct_current_UA_with_equal_TOTAL_bothstorage_three_reloads"] = 8
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())

class CheckedInsideReuseCli(previous.OrderedLeftDagCli):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
            "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
            input=script, text=True, capture_output=True, timeout=45)

    def query_fields(self, actual, pool, observations, mode, second=literal.ANCHOR_B):
        declared, expected, row = super().query_fields(actual, pool, observations, mode, second)
        reuses = declared["a"]["derivations"]-1
        classes = len(set(zip(observations[0], *observations[1])))
        keys = tuple("conditioned_b_context_"+key for key in (
            "work", "binding_work", "inside_reuses", "reused_forms", "evaluated_forms", "reused_classes"))
        for prefix in ("rs_part_bank_bnb uncached ", "rs_part_bank_bnb_cached winner "):
            result = self.row(actual, prefix)
            self.assertEqual(tuple(result[key] for key in keys[2:]),
                             tuple(map(str, (reuses, 7*reuses, 13*reuses, classes*reuses))))
            if reuses:
                self.assertGreater(int(result[keys[1]]), 0)
                self.assertLessEqual(int(result[keys[1]]), int(result[keys[0]]))
                self.assertLessEqual(int(result[keys[0]]), int(result["conditioned_b_preparation_work"]))
            else:
                self.assertEqual(tuple(result[key] for key in keys), ("0",)*6)
        self.assertTrue(all(key not in self.row(actual, "rs_part_bank_joint off ") for key in keys))
        return declared, expected, row

    def test_current_UA_changes_while_TOTAL_ties(self):
        trees = literal.display(), literal.display(0, 1, donor=True), literal.display(1, 0, donor=True)
        for mode, storage in (("strict", "chain"), ("partitioned", "cdra")):
            with tempfile.TemporaryDirectory(prefix="ogi-inside-current-UA-") as temporary:
                _, expected, row = self.scenario(Path(temporary), trees, (("pair", 1), ("legacy", 2)),
                    literal.observations(True), mode, storage, ((2, 1), (2, 1), (2, 0), (2, 0)))
                # Original whole witness is UA1; current A1's two full rows
                # are UA0. Reusing old UA would invalidate its freshSELECT.
                self.assertEqual((expected["selected"], expected["value"]), (0, (2, 1)))
                self.assertEqual((row["ua"], row["conditioned_b_search_identity_verifications"]), ("1", "2"))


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
        print(json.dumps(dict(case="part-bank-pair-checked-inside-reuse-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX), sort_keys=True), flush=True)

if __name__ == "__main__":
    sys.exit(main())
