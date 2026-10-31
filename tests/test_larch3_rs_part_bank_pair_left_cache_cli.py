#!/usr/bin/env python3
"""Original LEFT attached responses are joined with every fresh outside context."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import test_larch3_rs_part_bank_secondary_donors_cli as previous

literal, old, model = previous.literal, previous.old, previous.model
CLI_CALLS = 0
CALL_MATRIX = {"LEFT_variable_modes_storage_original_order_three_reloads": 32,
               "first_TOTAL_UA_tie_three_reloads": 8,
               "nonzero_partition_zerozero_both_original_orders_three_reloads": 16,
               "multi_partition_LEFT_responses_fresh_D_three_reloads": 8,
               "singleton_A_or_B_owned_retirement_three_reloads": 16}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CACHE_KEYS = tuple("conditioned_left_cache_" + name for name in (
    "entries", "rows", "payload_bytes", "charge_bytes", "work", "binding_work", "tiles",
    "node_class_cells", "topologies_prepared", "entries_prepared", "hits", "lookups"))


class LeftResponseCacheCli(unittest.TestCase):
    rows = staticmethod(previous.SecondaryDonorsCli.rows)
    row = previous.SecondaryDonorsCli.row
    success = previous.SecondaryDonorsCli.success
    retired = previous.SecondaryDonorsCli.retired
    inputs = staticmethod(previous.SecondaryDonorsCli.inputs)
    full_score = previous.SecondaryDonorsCli.full_score
    owned_fresh = previous.SecondaryDonorsCli.owned_fresh
    begin = previous.SecondaryDonorsCli.begin
    bank_fields = previous.SecondaryDonorsCli.bank_fields
    update_fields = previous.SecondaryDonorsCli.update_fields
    query_script = previous.SecondaryDonorsCli.query_script
    audit_outputs = previous.SecondaryDonorsCli.audit_outputs
    scenario = previous.SecondaryDonorsCli.scenario

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
            "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
            input=script, text=True, capture_output=True, timeout=45)

    def query_fields(self, actual, pool, observations, mode, second=literal.ANCHOR_B):
        declared, expected, row = previous.SecondaryDonorsCli.query_fields(
            self, actual, pool, observations, mode, second)
        da = declared["a"]["derivations"]
        classes = len(set(zip(observations[0], *observations[1])))
        parts = declared["b"]["rows"]
        searched = [part for p, part in enumerate(parts)
                    if p or part["left_options"] != 1 or part["right_options"] != 1]
        filled = sum(part["left_options"] for part in searched)
        entries = sum(part["left_options"] for part in parts) if searched else 0
        # Exact ordered literal subtree identities; equal masks/rank sets
        # do not merge different leaves or ordered child sequences.
        unique = set()
        def visit(tree):
            unique.add(tree)
            if not isinstance(tree, str):
                for child in tree:
                    visit(child)
        family = declared["b"]
        for part in searched:
            for left in range(part["left_options"]):
                visit(family["displays"][part["derivation_offset"]+left*part["right_options"]][0])
        cells = len(unique)
        values = dict(entries=entries, rows=filled*classes, payload_bytes=32*filled*classes,
            tiles=((classes+3)//4) if filled else 0, node_class_cells=cells*classes,
            topologies_prepared=filled, entries_prepared=filled, hits=da*filled-1 if filled else 0,
            lookups=da*filled*classes*4)
        self.assertEqual({"conditioned_left_cache_"+k: row["conditioned_left_cache_"+k] for k in values},
                         {"conditioned_left_cache_"+k: str(v) for k, v in values.items()})
        for prefix in ("rs_part_bank_bnb uncached ", "rs_part_bank_joint off "):
            held = self.row(actual, prefix)
            self.assertTrue(all(key not in held for key in CACHE_KEYS))
        if filled:
            self.assertGreater(int(row["conditioned_left_cache_charge_bytes"]), values["payload_bytes"])
            self.assertGreater(int(row["conditioned_left_cache_binding_work"]), 0)
            self.assertLessEqual(int(row["conditioned_left_cache_binding_work"]), int(row["conditioned_left_cache_work"]))
            self.assertLessEqual(int(row["conditioned_left_cache_work"]), int(row["conditioned_b_search_work"]))
        else:
            self.assertEqual(tuple(row[key] for key in CACHE_KEYS), ("0",)*12)
        self.assertEqual((row["conditioned_b_search_identity_verifications"],
            row["conditioned_b_selections_completed"], row["conditioned_b_selections_verified"]), (str(da),)*3)
        self.assertEqual((row["conditioned_b_search_identity_work"], row["identity_work"], row["verification_work"]),
                         (str(83*classes*da), str(83*classes), str(83*classes)))
        self.assertEqual((row["conditioned_b_preparation_seed_work"], row["conditioned_b_final_verifications"],
            row["query_current_bytes"], row["working_current_bytes"]), ("0",)*4)
        return declared, expected, row

    def test_LEFT_variable_fresh_outside_D(self):
        # At A0, B1 ties18. At A1 it uniquely wins15. Reusing D_A0
        # would prune that genuine gain even though the wrong whole18 verifies.
        for mode in ("strict", "partitioned"):
            for storage in ("chain", "cdra"):
                for original in (0, 1):
                    trees = literal.display(original, original), literal.display(original, 1-original, donor=True), literal.display(1-original, original, donor=True)
                    actions = (("pair", 1), ("legacy", 2)) if storage == "chain" else (("legacy", 2), ("pair", 1))
                    values = ((15, 2),)+((18, 2),)*3 if original else ((18, 2),)*3+((15, 2),)
                    with tempfile.TemporaryDirectory(prefix="ogi-left-current-D-") as temporary:
                        _, expected, _ = self.scenario(Path(temporary), trees, actions, literal.observations(), mode, storage, values)
                        self.assertEqual(expected["selected"], 0 if original else 3)

    def test_first_TOTAL_ties(self):
        for mode in ("strict", "partitioned"):
            trees = literal.display(), literal.display(0, 1, donor=True), literal.display(1, 0, donor=True)
            with tempfile.TemporaryDirectory(prefix="ogi-left-tie-") as temporary:
                _, expected, _ = self.scenario(Path(temporary), trees, (("pair", 1), ("legacy", 2)),
                    literal.observations(True), mode, "chain", ((2, 1), (2, 1), (2, 0), (2, 0)))
                self.assertEqual((expected["selected"], expected["value"]), (0, (2, 1)))

    def test_nonzero_partition_zerozero(self):
        for storage in ("chain", "cdra"):
            for original in (0, 1):
                factory = lambda a, b, donor=False: literal.display(a, b, donor=donor, partitioned=True)
                trees = factory(original, original), factory(original, 1-original, True), factory(1-original, original, True)
                values = ((15, 2),)+((18, 2),)*3 if original else ((18, 2),)*3+((15, 2),)
                with tempfile.TemporaryDirectory(prefix="ogi-left-row-zerozero-") as temporary:
                    declared, _, row = self.scenario(Path(temporary), trees, (("pair", 1), ("legacy", 2)),
                        literal.observations(), "partitioned", storage, values)
                    self.assertEqual(len(declared["b"]["rows"]), 2)
                    self.assertEqual((row["conditioned_left_cache_entries"], row["conditioned_left_cache_entries_prepared"]), ("2", "1"))

    def test_multi_partition_LEFT(self):
        a = [("d", (("a", "b"), "c")), ("d", ("a", ("b", "c"))),
             ("d", (("a", "c"), "b")), ("d", ("b", ("a", "c")))]
        b = [((("e", "f"), "g"), "h"), (("e", ("f", "g")), "h"),
             ((("f", "g"), "h"), "e"), (("f", ("g", "h")), "e")]
        for storage in ("chain", "cdra"):
            order = (0, 3, 2, 1) if storage == "cdra" else (0, 1, 2, 3)
            trees = (((a[0], b[0]), ("i", "j")),) + tuple(((a[i], "i"), (b[i], "j")) for i in order[1:])
            # All first three A options yield18. Only the final A option
            # changes the fresh outside response, admitting three15 ties.
            values = ((18, 2),)*12+((18, 2), (15, 2), (15, 2), (15, 2)) if storage == "cdra" else ((18, 2),)*4+((18, 2), (15, 2), (15, 2), (15, 2))+((18, 2),)*8
            with tempfile.TemporaryDirectory(prefix="ogi-left-multi-") as temporary:
                declared, _, row = self.scenario(Path(temporary), trees, (("pair", 1), ("pair", 2), ("pair", 3)),
                    literal.observations(), "partitioned", storage, values)
                self.assertEqual((declared["derivations"], row["conditioned_left_cache_entries"], row["conditioned_left_cache_hits"]), (16, "4", "15"))

    def test_singleton_sides(self):
        for mode, storage in (("strict", "chain"), ("partitioned", "cdra")):
            for gain in (False, True):
                trees = (literal.display(1, 0), literal.display(1, 1, donor=True)) if gain else (literal.display(),)
                with tempfile.TemporaryDirectory(prefix="ogi-left-single-") as temporary:
                    declared, _, row = self.scenario(Path(temporary), trees, (("pair", 1),) if gain else (),
                        literal.observations(), mode, storage, ((18, 2), (15, 2)) if gain else ((18, 2),))
                    self.assertEqual(declared["a"]["derivations"], 1)
                    self.assertEqual(row["working_peak_bytes"], "0")
                    self.assertEqual(row["conditioned_left_cache_hits"], "1" if gain else "0")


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
        print(json.dumps(dict(case="part-bank-pair-left-response-cache-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX), sort_keys=True), flush=True)

if __name__ == "__main__":
    sys.exit(main())
