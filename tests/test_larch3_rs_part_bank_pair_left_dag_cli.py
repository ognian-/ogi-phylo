#!/usr/bin/env python3
"""Exact shared ordered subtrees retain distinct root options and fresh D."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import test_larch3_rs_part_bank_pair_left_cache_cli as previous

literal, old = previous.literal, previous.old
CLI_CALLS = 0
CALL_MATRIX = dict(previous.CALL_MATRIX)
CALL_MATRIX["three_ordered_roots_shared_FG_first_TOTAL_four_scenarios_three_reloads"] = 16
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())

class OrderedLeftDagCli(previous.LeftResponseCacheCli):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
            "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
            input=script, text=True, capture_output=True, timeout=45)

    def query_fields(self, actual, pool, observations, mode, second=literal.ANCHOR_B):
        declared, expected, row = super().query_fields(actual, pool, observations, mode, second)
        family = declared["b"]
        roots = [family["displays"][part["derivation_offset"]+left*part["right_options"]][0]
                 for p, part in enumerate(family["rows"])
                 if p or part["left_options"] != 1 or part["right_options"] != 1
                 for left in range(part["left_options"])]
        unique = set()
        def visit(tree):
            unique.add(tree)
            return 1 if isinstance(tree, str) else 1+sum(visit(child) for child in tree)
        occurrences = sum(visit(root) for root in roots)
        keys = tuple("conditioned_left_cache_dag_"+key for key in (
            "source_nodes", "unique_nodes", "unique_edges", "intern_probes", "compile_work", "batches_prepared"))
        self.assertEqual(tuple(row[key] for key in (keys[0], keys[1], keys[2], keys[5])),
            tuple(map(str, (occurrences, len(unique), sum(len(node) for node in unique if not isinstance(node, str)), int(bool(roots))))))
        self.assertGreaterEqual(int(row[keys[3]]), occurrences)
        if roots:
            self.assertGreater(int(row[keys[4]]), 0)
            self.assertLessEqual(int(row[keys[4]]), int(row["conditioned_left_cache_work"]))
        else:
            self.assertEqual(tuple(row[key] for key in keys), ("0",)*6)
        for prefix in ("rs_part_bank_bnb uncached ", "rs_part_bank_joint off "):
            self.assertTrue(all(key not in self.row(actual, prefix) for key in keys))
        return declared, expected, row

    def test_three_ordered_roots_share_exact_FG(self):
        for mode in ("strict", "partitioned"):
            for storage in ("chain", "cdra"):
                a0, a1 = ((("a", "b"), "c"), "d"), (("a", ("b", "c")), "d")
                b0, b1, b2 = ((("e", "f"), "g"), "h"), (("e", ("f", "g")), "h"), ((("f", "g"), "e"), "h")
                trees = ((a0, b0), ("i", "j")), ((a1, "i"), (b1, "j")), ((a0, "i"), (b2, "j"))
                actions = (("pair", 1), ("pair", 2)) if storage == "chain" else (("pair", 2), ("pair", 1))
                with tempfile.TemporaryDirectory(prefix="ogi-left-dag-roots-") as temporary:
                    declared, expected, row = self.scenario(Path(temporary), trees, actions,
                        literal.observations(), mode, storage, ((18, 2),)*4+((15, 2),)*2)
                    self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"], expected["selected"]), (2, 3, 4))
                    self.assertEqual(tuple(row["conditioned_left_cache_"+key] for key in
                        ("entries_prepared", "node_class_cells", "tiles", "hits", "lookups")),
                        ("3", "48", "2", "5", "144"))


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
        print(json.dumps(dict(case="part-bank-pair-ordered-left-dag-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX), sort_keys=True), flush=True)

if __name__ == "__main__":
    sys.exit(main())
