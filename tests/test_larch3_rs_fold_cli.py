#!/usr/bin/env python3
"""Owned canonical RS folds through the authored command line, synthetic only."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import native_tree


def star_fixture(reverse_states=False):
    states = (1, 1, 2, 2) if reverse_states else (2, 2, 1, 1)
    return native_tree("A", (0, 1, 1, 1, 1),
                       {(n, 1): state for n, state in enumerate(states, 2)},
                       {n: (f"full-logical-leaf-{n}",) for n in range(2, 6)})


class RsFoldCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_normalized_policy_owned_source_retirement_and_typed_lifecycle(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-fold-cli-") as temporary:
            fixture = Path(temporary) / "star.pb"
            fixture.write_bytes(star_fixture())
            script = (f'load(source,"{fixture}");rs_score(source);rs_fold(fold,source);'
                      'rs_fold_stats(fold);objects;drop(source);rs_score(fold);objects;'
                      'rs_drop(fold);objects;quit;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    actual = self.invoke(script, ("--storage", storage, "--workers", workers))
                    with self.subTest(storage=storage, workers=workers):
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                        scores = self.rows(actual, "rs_score ")
                        self.assertEqual([(r["policy"], r["total"], r["ua"]) for r in scores],
                                         [("native_multiway", "2", "0"), ("canonical_left_comb", "1", "0")])
                        created = self.rows(actual, "rs_fold ")
                        stats = self.rows(actual, "rs_fold_stats ")
                        self.assertEqual((len(created), len(stats)), (1, 1), actual.stdout)
                        for row in (created[0], stats[0]):
                            expected = {"policy": "canonical_left_comb", "status": "ready", "nodes": "7",
                                        "partitions": "3", "slots": "6", "alternatives": "6",
                                        "logical_leaves": "4", "classes": "1", "contracted_unaries": "0",
                                        "condensed_stars": "0", "auxiliary_nodes": "2", "prepared": "1"}
                            self.assertEqual({key: row[key] for key in expected}, expected)
                        self.assertEqual(created[0]["published"], "1")
                        self.assertEqual(scores[-1]["score_current_bytes"], "0")
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([(row["graphs"], row["folds"]) for row in inventory], [("1", "1"), ("0", "1"), ("0", "0")])
                        self.assertEqual(len(self.rows(actual, "rs_drop ")), 1)
                        self.assertTrue(any(row["kind"] == "rs_fold" for row in self.rows(actual, "object ")))
            # Reference closure distinguishes the other canonical leaf order:
            # A,A,C,C left comb costs TOTAL2/UA1, despite native TOTAL2/UA0.
            fixture.write_bytes(star_fixture(True))
            actual = self.invoke(f'load(source,"{fixture}");rs_fold(fold,source);rs_score(fold);')
            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
            self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("2", "1")])

    def test_condensed_interleaved_full_names_survive_source_drop(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-condensed-fold-cli-") as temporary:
            fixture = Path(temporary) / "condensed.pb"
            fixture.write_bytes(native_tree("A", (0, 1, 1), {(2, 1): 6, (3, 1): 1},
                                            {2: ("z-full-name", "a-full-name"), 3: ("m-full-name",)}))
            for workers in ("1", "4"):
                actual = self.invoke(f'load(source,"{fixture}");rs_fold(fold,source);drop(source);'
                                     'rs_fold_stats(fold);rs_score(fold);rs_drop(fold);', ("--workers", workers))
                self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                row = self.rows(actual, "rs_fold_stats ")[0]
                self.assertEqual(tuple(row[key] for key in ("logical_leaves", "nodes", "condensed_stars")), ("3", "5", "1"))
                score = self.rows(actual, "rs_score ")[0]
                self.assertEqual(tuple(score[key] for key in ("total", "ua", "logical_leaves")), ("1", "0", "3"))

    def test_graph_commands_reject_fold_kind_and_do_not_execute_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-type-fence-cli-") as temporary:
            root = Path(temporary)
            fixture = root / "source.pb"
            fixture.write_bytes(star_fixture())
            forbidden = root / "forbidden.pb"
            operations = ("stats(fold);", "drop(fold);", "sample(out,fold,1979,0);", "sample_batch(out,fold,1979,0,1);",
                          f'save(fold,"{forbidden}");', "validate(fold);", "merge(out,fold);", "fitch(out,fold);",
                          "extract(out,fold,1);", "clades(fold,0,2,8,32,4);", "rs_fold(other,fold);")
            for operation in operations:
                actual = self.invoke(f'load(source,"{fixture}");rs_fold(fold,source);drop(source);'
                                     f'{operation}load(suffix,"{fixture}");')
                with self.subTest(operation=operation):
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn("committed_commands=3;", actual.stderr)
                    self.assertNotIn("loaded suffix ", actual.stdout)
                    self.assertFalse(forbidden.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)

    def test_check_shapes_and_atomic_bounded_creation(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-fold-failure-cli-") as temporary:
            root = Path(temporary)
            script = root / "query.l3"
            script.write_text("rs_fold(fold,absent);rs_fold_stats(fold);rs_score(fold);rs_drop(fold);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for malformed in ("rs_fold();", "rs_fold(a);", "rs_fold(a,b,c);", "rs_fold((a),b);", "rs_fold(a,1);",
                              "rs_fold_stats(a,b);", "rs_fold_stats();", "rs_drop();", "rs_drop(a,b);"):
                script.write_text("help;" + malformed, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
            fixture = root / "source.pb"
            fixture.write_bytes(star_fixture())
            for flags in (("--output-bytes", "64"), ("--max-node-site-work", "1"), ("--aggregate-bytes", str(70 << 20))):
                actual = self.invoke(f'load(source,"{fixture}");rs_fold(fold,source);load(suffix,"{fixture}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertIn("committed_commands=1;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_fold "), [])
                self.assertNotIn("loaded suffix ", actual.stdout)
                self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
