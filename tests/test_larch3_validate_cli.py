#!/usr/bin/env python3
"""Real CLI validation smoke; native tiny oracles own full scientific proof."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_genome_access_cli import feedback_fixture


def contradictory_clades():
    def varint(value):
        result = bytearray()
        while value >= 128:
            result.append((value & 127) | 128)
            value >>= 7
        result.append(value)
        return bytes(result)

    def integer(field, value):
        return varint(field << 3) + varint(value)

    def message(field, value):
        return varint((field << 3) | 2) + varint(len(value)) + value

    # UA alternatives {3,4} and {3,5} cannot denote the same clade. This is
    # acyclic finalized input, not corruption of a borrowed source after load.
    result = message(4, b"A")
    for edge, (parent, child, clade) in enumerate(((0, 1, 0), (0, 2, 0), (1, 3, 0),
                                                (1, 4, 1), (2, 3, 0), (2, 5, 1))):
        result += message(1, integer(1, edge) + integer(2, parent) + integer(3, clade) + integer(4, child))
    for node, name in ((3, b"x"), (4, b"y"), (5, b"z")):
        result += message(2, integer(1, node) + message(2, name))
    return result


METRICS = (
    "tree_fast_path", "nodes_checked", "edges_checked", "leaf_set_nodes", "leaf_set_index_bytes",
    "leaf_union_visits", "leaf_multiway_calls", "leaf_multiway_operands", "leaf_multiway_node_visits",
    "leaf_multiway_new_branches", "leaf_multiway_workspace_bytes", "genome_branch_visits",
    "genome_leaf_visits", "genome_shared_subtrees_skipped", "genome_shared_entries_skipped",
)


class ValidateCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *flags], input=source, text=True,
                              capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_real_success_repeats_source_drop_and_read_only_inventory(self):
        help_result = self.invoke(flags=("--help",))
        self.assertEqual(help_result.returncode, 0, help_result.stderr)
        self.assertIn("validate(NAME0", help_result.stdout)
        self.assertIn("EACH validation scratch", help_result.stdout)
        with tempfile.TemporaryDirectory(prefix="ogi-validate-cli-") as temporary:
            fixture = Path(temporary) / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            source = (f'load(source,"{fixture}");\nsample(tree,source,1979,12);\nobjects;\n'
                      'validate(source,tree,tree,source);\nvalidate(tree);\nobjects;\n'
                      'drop(source);\nvalidate(tree);\nobjects;\ndrop(tree);\nobjects;\nquit;\n')
            for workers in ("1", "4"):
                actual = self.invoke(source, ("--workers", workers, "--memory-bytes", str(64 << 20),
                                              "--controller-bytes", str(32 << 20), "--score-bytes", str(8 << 20)))
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stderr, "")
                observations = self.rows(actual, "validated ")
                self.assertEqual([row["count"] for row in observations], ["4", "1", "1"])
                self.assertEqual([row["workers_used"] for row in observations], [workers, "1", "1"])
                for row in observations:
                    self.assertEqual(row["succeeded"], row["count"])
                    self.assertEqual((row["failed"], row["cancelled"], row["controller_current_bytes"]), ("0", "0", "0"))
                    self.assertGreaterEqual(int(row["peak_active_job_lifetimes"]), 1)
                    self.assertLessEqual(int(row["peak_active_job_lifetimes"]), int(row["workers_used"]))
                jobs = self.rows(actual, "validation_job ")
                self.assertEqual([row["nodes_checked"] for row in jobs], ["23", "16", "16", "23", "16", "16"])
                self.assertEqual([row["edges_checked"] for row in jobs], ["30", "15", "15", "30", "15", "15"])
                for row in jobs:
                    self.assertEqual((row["problem"], row["scratch_current_bytes"]), ("0", "0"))
                self.assertEqual({key: jobs[0][key] for key in METRICS}, {key: jobs[3][key] for key in METRICS})
                self.assertEqual({key: jobs[4][key] for key in METRICS}, {key: jobs[5][key] for key in METRICS})
                inventory = self.rows(actual, "objects ")
                self.assertEqual([row["graphs"] for row in inventory], ["2", "2", "1", "0"])
                self.assertEqual(inventory[0], inventory[1])
                self.assertTrue(all(row["loads"] == "1" and row["inspections"] == "0" for row in inventory))

    def test_loaded_contradiction_lookup_and_scratch_failures_commit_no_validation(self):
        with tempfile.TemporaryDirectory(prefix="ogi-validate-failure-") as temporary:
            root = Path(temporary)
            bad, good = root / "contradiction.pb", root / "good.pb"
            bad.write_bytes(contradictory_clades())
            good.write_bytes(feedback_fixture())
            cases = ((f'load(bad,"{bad}");\nobjects;\nvalidate(bad);\ndrop(bad);\nobjects;\n', (), 2),
                     (f'load(good,"{good}");\nvalidate(good,absent);\ndrop(good);\n', (), 1),
                     (f'load(good,"{good}");\nvalidate(good);\ndrop(good);\n', ("--score-bytes", "1"), 1))
            for source, flags, prefix in cases:
                actual = self.invoke(source, flags)
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertIn(f"committed_commands={prefix};", actual.stderr)
                self.assertEqual(len(self.rows(actual, "loaded ")), 1)
                self.assertEqual(self.rows(actual, "validated "), [])
                self.assertEqual(self.rows(actual, "validation_job "), [])
                self.assertNotIn("dropped ", actual.stdout)
                self.assertNotIn("ownership imbalance", actual.stderr)

    def test_check_is_syntax_only_and_bad_arity_prevents_all_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-validate-check-") as temporary:
            root = Path(temporary)
            bad = root / "contradiction.pb"
            bad.write_bytes(contradictory_clades())
            script = root / "check.l3"
            for source in (f'load(bad,"{bad}"); validate(bad);',
                           'load(missing,"/definitely/not/a/phylo/file"); validate(absent0,absent1,absent2,absent3);'):
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script-mode", "submission", "--script", str(script)))
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertEqual(actual.stderr, "")
            for invalid in ("validate();", "validate(a,b,c,d,e);", 'validate("a");', "validate(a+1);"):
                script.write_text(f'load(bad,"{bad}"); {invalid}', encoding="ascii")
                actual = self.invoke(flags=("--script-mode", "submission", "--script", str(script)))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
