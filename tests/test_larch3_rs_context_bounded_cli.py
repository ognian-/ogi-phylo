#!/usr/bin/env python3
"""Bounded contextual candidate prefixes, verified identity and full improvers."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_context_joint_cli import prefix, assert_context_counts
from test_larch3_rs_joint_profiles_cli import encoded, inside, objective

LEFT = ((("a", "b"), "c"), (("a", "c"), "b"))
RIGHT = (("d", "e"), "f")


def fixture_data(late=False):
    columns = ([(1,) * 6, (3, 1, 1, 1, 1, 1), (1, 2, 1, 2, 2, 2)] if late else
               [(1, 2, 1, 1, 1, 1), (1,) * 6, (15, 1, 1, 1, 1, 1)])
    return "AAC" if late else "AAA", [[column[leaf] for column in columns] for leaf in range(6)]


def full_splices(reference, masks):
    """Full endpoint assignments plus a separate raw-I + edge-inclusive D join."""
    trees = (LEFT[0], LEFT[0], LEFT[1])  # Identity, listed duplicate, listed other.
    totals = [objective((tree, RIGHT), reference, masks) for tree in trees]
    columns = [(ref, tuple(row[site] for row in masks)) for site, ref in enumerate(reference)]
    classes = list(dict.fromkeys(columns)); rows = []
    for tree in trees:
        costs = []
        for ref, column in classes:
            right = inside(RIGHT, column)
            sibling = [min(value + (parent != child) for child, value in enumerate(right)) for parent in range(4)]
            incoming = [min(sibling[parent] + (parent != "ACGT".index(ref)) + (parent != child)
                            for parent in range(4)) for child in range(4)]
            raw = inside(tree, column)
            joined = min(value + incoming[state] for state, value in enumerate(raw))
            direct = objective((tree, RIGHT), ref, [[mask] for mask in column])[0]
            if joined != direct:
                raise AssertionError((tree, ref, column, raw, incoming, joined, direct))
            costs.append(columns.count((ref, column)) * direct)
        rows.append(costs)
    # Uniform part: raw inside at C is2 while its edge transform is1.
    # They are distinct objects; the actual contextual join above consumes raw I.
    raw = inside(LEFT[0], (1,) * 6)
    if raw[1] != 2 or min(value + (child != 1) for child, value in enumerate(raw)) != 1:
        raise AssertionError(raw)
    return totals, rows


class RsContextBoundedCli(unittest.TestCase):
    def invoke(self, script, flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def successful_and_retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key]
                               for key in ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")),
                         ("0", "0", "0", "0"))

    def test_positive_tail_rejections_leave_feasible_identity_and_retired_checkpoint(self):
        reference, masks = fixture_data(); totals, rows = full_splices(reference, masks)
        self.assertEqual(totals, [(1, 0)] * 3)
        self.assertEqual(rows, [[1, 0, 0]] * 3)
        with tempfile.TemporaryDirectory(prefix="ogi-context-bounded-identity-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT), reference, masks)); b.write_bytes(encoded((LEFT[1], RIGHT), reference, masks))
            for tile in (1, 2):
                with self.subTest(tile=tile):
                    output = root / f"identity-{tile}.pb"; flags = ("--tile-sites", str(tile))
                    actual = self.invoke(prefix(a, b) + 'rs_context_envelopes(carrier,7,grammar,0,0);'
                        'rs_context_optimize(winner,carrier,7,grammar,0,0);rs_context_envelopes(carrier,7,grammar,0,0);'
                        f'rs_drop(carrier);rs_drop(grammar);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                    self.successful_and_retired(actual); row = self.rows(actual, "rs_context_optimize ")[0]
                    trace = {"status": "complete", "completed": "1", "verified": "1", "published": "1", "scoped_optimal": "1",
                             "baseline_total": "1", "total": "1", "ua": "0", "verified_total": "1", "verified_ua": "0",
                             "identity_ordinal": "0", "selected_candidate": "0", "selected_identity": "1", "improved": "0",
                             "listed_alternatives": "2", "candidates": "3", "candidates_scored": "1", "candidates_rejected": "2",
                             "classes": "3", "sites": "3", "batch_capacity": "2", "batches": "1", "tiles": "1",
                             "candidate_completion_tiles": "2", "candidate_checks": "2", "incumbent_attempts": "0", "incumbents_verified": "0"}
                    self.assertEqual({key: row[key] for key in trace}, trace)
                    self.assertEqual(tuple(int(row[key]) for key in ("classes_completed", "class_candidate_cells", "candidate_rejected_class_cells",
                                                                   "candidate_skipped_classes", "candidate_skipped_tiles")),
                                     (tile, 2 * tile, 2 * tile, 2 * (3 - tile), 4 if tile == 1 else 2))
                    assert_context_counts(self, row)
                    self.assertEqual([r["contextual_relaxation"] for r in self.rows(actual, "rs_context_envelopes ")], ["1", "1"])
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("1", "0")])
                    checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                    self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")), ("1", "1", "1", "1", "0"))
                    fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);rs_score(restored);rs_drop(restored);objects;', flags)
                    self.successful_and_retired(fresh)
                    self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("1", "0")])
                    self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])
                    self.assertTrue(all(key not in row for key in ("all_optimal", "global_optimal", "converged", "no_winner")))

    def test_only_last_class_strict_improver_finishes_and_is_independently_verified(self):
        reference, masks = fixture_data(True); totals, rows = full_splices(reference, masks)
        self.assertEqual(totals, [(2, 0), (2, 0), (1, 0)])
        self.assertEqual(rows, [[0, 0, 2], [0, 0, 2], [0, 0, 1]])
        self.assertTrue(all(sum(rows[2][:end]) < totals[0][0] for end in (1, 2)))
        with tempfile.TemporaryDirectory(prefix="ogi-context-bounded-improver-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((LEFT[0], RIGHT), reference, masks)); b.write_bytes(encoded((LEFT[1], RIGHT), reference, masks))
            for tile in (1, 2):
                actual = self.invoke(prefix(a, b) + 'rs_context_envelopes(carrier,7,grammar,0,0);'
                    'rs_context_optimize(winner,carrier,7,grammar,0,0);rs_drop(carrier);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;',
                    ("--tile-sites", str(tile)))
                self.successful_and_retired(actual); row = self.rows(actual, "rs_context_optimize ")[0]
                trace = {"baseline_total": "2", "total": "1", "ua": "0", "verified_total": "1", "verified_ua": "0",
                         "selected_candidate": "2", "selected_identity": "0", "improved": "1", "candidates": "3", "candidates_scored": "3",
                         "candidates_rejected": "0", "classes": "3", "classes_completed": "3", "class_candidate_cells": "6",
                         "incumbent_attempts": "1", "incumbents_verified": "1", "incumbent_materialized_nodes": "11"}
                self.assertEqual({key: row[key] for key in trace}, trace)
                self.assertEqual(tuple(int(row[key]) for key in ("tiles", "candidate_completion_tiles", "candidate_checks")),
                                 (3 if tile == 1 else 2, 6 if tile == 1 else 4, 4 if tile == 1 else 2))
                assert_context_counts(self, row)
                self.assertEqual([r["contextual_relaxation"] for r in self.rows(actual, "rs_context_envelopes ")], ["1"])
                self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("1", "0")])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
