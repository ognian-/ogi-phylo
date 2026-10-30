#!/usr/bin/env python3
"""Fixed part-family tuples retain the carrier context and full observations."""
import argparse
from functools import lru_cache
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded, objective
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_spr_sweep_cli import clades, named

LEFT = ((("a", "b"), "c"), (("a", "c"), "b"), ("a", ("b", "c")))
RIGHT = ((("d", "e"), "f"), (("d", "f"), "e"))
WORK = 1000000000


def display(left, right, donor=False):
    anchor = (LEFT[left], RIGHT[right])
    return (anchor, ("g", "h")) if donor else ((anchor, "g"), "h")


def data():
    # Duplicate columns have weights two. Ambiguous masks and the reference
    # closure distinguish the carrier context from compatible donor contexts.
    columns = ([(2, 2, 1, 2, 2, 1, 1, 1)] * 2 +
               [(2, 1, 2, 2, 1, 2, 1, 1)] * 2 +
               [(1, 2, 2, 1, 2, 2, 1, 1), (1, 1, 1, 1, 1, 1, 2, 2),
                (2, 2, 2, 2, 2, 2, 2, 2), (3, 1, 2, 4, 15, 2, 4, 8)])
    return "AAAAAAAT", [[column[leaf] for column in columns] for leaf in range(8)]


@lru_cache(maxsize=None)
def independent_score(tree):
    # Pure helper enumerates complete allowed states, without shipped rows.
    return objective(tree, *data())


def prefix(paths):
    return "".join(f'load(raw_{name},"{path}");rs_fold_input({name},raw_{name});drop(raw_{name});'
                   for name, path in zip(("carrier", "s0", "s1"), paths))


class RsPartDisplayCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS,
                               "--max-node-site-work", str(WORK), "--tile-sites", "4", *flags],
                              input=script, text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def row(self, actual, tag):
        rows = self.rows(actual, tag)
        self.assertEqual(len(rows), 1, actual.stdout)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root):
        reference, masks = data()
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb"))
        for path, tree in zip(paths, (display(0, 0), display(1, 0, True), display(2, 1, True))):
            path.write_bytes(encoded(tree, reference, masks))
        return paths

    def full_score(self, actual, tag, total, ua):
        row = self.row(actual, tag)
        reference, masks = data()
        payloads = set(map(tuple, masks))
        entries = sum(mask != 1 << "ACGT".index(reference[site])
                      for values in payloads for site, mask in enumerate(values))
        classes = len({(reference[site], tuple(values[site] for values in masks))
                       for site in range(len(reference))})
        self.assertEqual((len(payloads), entries, classes), (7, 32, 6))
        wanted = {"status": "complete", "completed": "1", "total": str(total), "ua": str(ua),
                  "classes": str(classes), "sites": str(len(reference)), "logical_leaves": "8",
                  "physical_leaves": "8", "payloads": str(len(payloads)), "observation_entries": str(entries)}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        return row

    def checkpoint(self, actual, path, total, ua, tree):
        row = self.row(actual, "rs_checkpoint winner ")
        wanted = {"status": "complete", "completed": "1", "verified": "1", "published": "1",
                  "total": str(total), "ua": str(ua), "verified_total": str(total), "verified_ua": str(ua),
                  "source_score_completed": "1", "reload_score_completed": "1", "compatibility_completed": "1",
                  "observations_compatible": "1", "topology": "explicit_binary", "normalization": "explicit_binary",
                  "reload_normalization": "input_order_left_comb", "writer_peak_bytes": "65552",
                  "writer_current_bytes": "0", "reload_graph_current_bytes": "0",
                  "reload_fold_current_bytes": "0", "query_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(row["encoded_bytes"], row["bytes_written"])
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        reference, masks = data()
        ref, identity, observations, topology = wire_checkpoint(path)
        self.assertEqual((ref, identity, observations),
                         (reference.encode(), b"synthetic-rs-stage1",
                          {named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(masks)}))
        self.assertEqual(clades(topology), clades(named(tree)))
        self.assertEqual(topology, named(tree))
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(child) for child in part)
        self.assertEqual(independent_score(unname(topology)), (total, ua))
        return topology

    def fresh_reload(self, path, total, ua):
        actual = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(restored,raw);drop(raw);'
                             'rs_score(restored);rs_drop(restored);objects;')
        self.retired(actual)
        self.full_score(actual, "rs_score raw ", total, ua)
        self.full_score(actual, "rs_score restored ", total, ua)

    def produce(self, paths, left, right, checkpoint=None, flags=(), donors=("s0", "s1"), part=6):
        saved = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return self.invoke(prefix(paths) + 'rs_score(carrier);'
                           f'rs_part_display(winner,carrier,{part},{donors[0]},{donors[1]},{left},{right});'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_score(winner);' +
                           saved + 'rs_drop(winner);objects;', flags)

    def test_six_fixed_tuples_keep_current_outside_and_all_original_observations(self):
        expected = tuple(independent_score(display(left, right)) for left in range(3) for right in range(2))
        self.assertEqual(expected, ((20, 2), (22, 2), (22, 2), (20, 2), (22, 2), (22, 2)))
        # Exact donors carry a different outside topology. Their complete
        # scores must not replace the current scaffold's contextual TOTAL/UA.
        self.assertEqual(independent_score(display(1, 0, True)), (21, 1))
        self.assertEqual(independent_score(display(2, 1, True)), (21, 1))
        with tempfile.TemporaryDirectory(prefix="ogi-part-display-tuples-") as temporary:
            root = Path(temporary); paths = self.inputs(root)
            for left in range(3):
                for right in range(2):
                    with self.subTest(left=left, right=right):
                        tree = display(left, right); total, ua = expected[left * 2 + right]
                        checkpoint = root / f"tuple-{left}-{right}.pb"
                        cap = 1000000000000 if (left, right) == (2, 1) else WORK
                        flags = (("--storage", "cdra", "--workers", "4", "--max-node-site-work", str(cap))
                                 if (left, right) == (2, 1) else ())
                        actual = (self.produce(paths, "1+1", "2-1", checkpoint, flags, part="2*3")
                                  if (left, right) == (2, 1) else self.produce(paths, left, right, checkpoint, flags))
                        self.retired(actual)
                        self.display_row(actual, left, right, total, ua, cap=cap)
                        self.full_score(actual, "rs_score carrier ", 20, 2)
                        self.full_score(actual, "rs_score winner ", total, ua)
                        self.checkpoint(actual, checkpoint, total, ua, tree)
                        for source, remaining in (("carrier", "3"), ("s0", "2"), ("s1", "1")):
                            row = self.row(actual, "rs_drop " + source + " ")
                            self.assertEqual((row["retained_objects"], row["loads"]), (remaining, "3"))
                        if (left, right) == (2, 1):
                            self.fresh_reload(checkpoint, total, ua)

    def test_source_order_and_exact_duplicates_preserve_first_options(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-display-order-") as temporary:
            root = Path(temporary); paths = self.inputs(root)
            # Swapping donors changes first-seen left options to A0,A2,A1;
            # right remains B0,B1. Tuple11 therefore means A2B1.
            checkpoint = root / "reversed-donors.pb"
            actual = self.produce(paths, 1, 1, checkpoint, donors=("s1", "s0"))
            self.retired(actual)
            self.display_row(actual, 1, 1, 22, 2)
            self.full_score(actual, "rs_score winner ", 22, 2)
            self.checkpoint(actual, checkpoint, 22, 2, display(2, 1))
            self.fresh_reload(checkpoint, 22, 2)
            # A repeated older donor contributes no new topology options.
            actual = self.produce(paths, 1, 0, flags=("--tile-sites", "1"), donors=("s0", "s0"))
            self.retired(actual)
            self.display_row(actual, 1, 0, 22, 2, options=(2, 1), pinned=2, tile=1)
            self.full_score(actual, "rs_score winner ", 22, 2)
            # Child order is part of exact syntax: reversing one cherry is
            # a distinct option even though its Fitch responses are equal.
            reversed_tree = ((((("b", "a"), "c"), RIGHT[0]), "g"), "h")
            reversed_path = root / "ordered-cherry.pb"
            reversed_path.write_bytes(encoded(reversed_tree, *data()))
            checkpoint = root / "ordered-option.pb"
            actual = self.produce((paths[0], reversed_path, paths[0]), 1, 0, checkpoint)
            self.retired(actual)
            self.display_row(actual, 1, 0, 20, 2, options=(2, 1), pinned=2)
            self.full_score(actual, "rs_score winner ", 20, 2)
            self.checkpoint(actual, checkpoint, 20, 2, reversed_tree)

    def display_row(self, actual, left, right, total, ua, options=(3, 2), pinned=3, tile=4, cap=WORK):
        row = self.row(actual, "rs_part_display winner ")
        wanted = {"status": "complete", "scope": "frozen_context_two_slot_tuple", "total": str(total), "ua": str(ua),
                  "contextual_total": str(total), "verified_total": str(total), "verified_ua": str(ua),
                  "seed_total": "20", "seed_ua": "2", "seed_verified": "1", "part_leaves": "6",
                  "left_leaves": "3", "right_leaves": "3", "left_options": str(options[0]), "right_options": str(options[1]),
                  "derivations": str(options[0] * options[1]), "left_choice": str(left), "right_choice": str(right),
                  "selected_derivation": str(left * options[1] + right), "sources_checked": "2", "pinned_sources": str(pinned),
                  "family_prepared": "1", "materialized": "1", "verified": "1", "completed": "1", "published": "1",
                  "classes": "6", "classes_completed": "6", "sites": "8", "logical_leaves": "8",
                  "context_identity_total": "20", "context_baseline_total": "20", "context_baseline_ua": "2",
                  "context_classes_completed": "6", "selector_work": "15", "tiles": str((6 + tile - 1) // tile),
                  "max_tile_classes": str(tile), "node_class_cells": "60", "verification_nodes": "15",
                  "verification_classes": "6", "verification_completed": "1", "materialized_nodes": "15",
                  "max_work": str(cap), "tile_classes": str(tile), "family_current_bytes": "0", "query_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertLess(int(row["anchor_cut"]), 15)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("selector_work", "family_work", "display_work")))
        self.assertLessEqual(int(row["work"]), cap)
        self.assertGreaterEqual(int(row["display_work"]), int(row["verification_work"]))
        for key in ("family_context_work", "family_compatibility_work", "family_dedup_work", "source_copy_bytes",
                    "materialized_clade_members", "topology_copy_bytes", "verification_work", "query_tracked_copy_bytes"):
            self.assertGreater(int(row[key]), 0, key)
        for budget, limit in (("family", 32 << 20), ("output", 32 << 20), ("query", 8 << 20)):
            self.assertEqual(int(row[budget + "_limit_bytes"]), limit)
            self.assertGreater(int(row[budget + "_peak_bytes"]), 0)
            self.assertLessEqual(int(row[budget + "_peak_bytes"]), limit)
            self.assertGreater(int(row[budget + "_allocations"]), 0)
        self.assertGreater(int(row["output_current_bytes"]), 0)
        self.assertLessEqual(int(row["output_current_bytes"]), int(row["output_peak_bytes"]))
        self.assertGreaterEqual(int(row["family_tracked_copy_bytes"]), int(row["source_copy_bytes"]))
        self.assertGreaterEqual(int(row["output_tracked_copy_bytes"]), int(row["topology_copy_bytes"]))
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "scoped_optimal", "converged",
                                                       "plateau", "relaxed_total", "contextual_ua")))
        return row

    def test_invalid_domains_selectors_handles_and_tuple_ranges_publish_nothing(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-display-invalid-") as temporary:
            root = Path(temporary); paths = self.inputs(root)
            suffix = root / "suffix-must-not-run.pb"
            commands = (
                "rs_part_display(winner,missing,6,s0,s1,0,0);",
                "rs_part_display(winner,carrier,6,missing,s1,0,0);",
                "rs_part_display(winner,carrier,6,s0,missing,0,0);",
                "rs_part_display(carrier,carrier,6,s0,s1,0,0);",
                *(f"rs_part_display(winner,carrier,{size},s0,s1,0,0);" for size in (0, 1, 3, 5, 8)),
                "rs_part_display(winner,carrier,6,s0,s1,3,0);",
                "rs_part_display(winner,carrier,6,s0,s1,0,2);",
                "rs_part_display(winner,carrier,6,s0,s1,18446744073709551615,0);",
            )
            for command in commands:
                with self.subTest(command=command):
                    actual = self.invoke(prefix(paths) + command + f'rs_checkpoint(carrier,"{suffix}");')
                    self.failure(actual, 9, suffix)
            # Equal cardinalities do not substitute for named-clade or
            # ordered-child association, and complete observations must agree.
            reference, masks = data()
            changed = [list(values) for values in masks]; changed[0][0] = 1
            incompatible = (
                (display(1, 0, True), reference, changed),
                (display(1, 0, True), "C" + reference[1:], masks),
                (((LEFT[1], (("d", "e"), "g")), ("f", "h")), reference, masks),
                (((RIGHT[0], LEFT[1]), ("g", "h")), reference, masks),
            )
            for index, (tree, ref, rows) in enumerate(incompatible):
                bad = root / f"incompatible-{index}.pb"; bad.write_bytes(encoded(tree, ref, rows))
                with self.subTest(domain=index):
                    actual = self.invoke(prefix((paths[0], bad, paths[2])) +
                                         'rs_part_display(winner,carrier,6,s0,s1,0,0);'
                                         f'rs_checkpoint(carrier,"{suffix}");')
                    self.failure(actual, 9, suffix)
            renamed = root / "renamed.pb"
            renamed.write_bytes(encoded(display(1, 0, True), reference, masks).replace(
                b"h-full-original-profile-name", b"z-full-original-profile-name"))
            actual = self.invoke(prefix((paths[0], renamed, paths[2])) +
                                 'rs_part_display(winner,carrier,6,s0,s1,0,0);'
                                 f'rs_checkpoint(carrier,"{suffix}");')
            self.failure(actual, 9, suffix)
            for carrier, source0, source1 in (("raw", "s0", "s1"), ("carrier", "raw", "s1"),
                                              ("carrier", "s0", "raw")):
                actual = self.invoke(prefix(paths) + f'load(raw,"{paths[0]}");'
                                     f'rs_part_display(winner,{carrier},6,{source0},{source1},0,0);'
                                     f'rs_checkpoint(carrier,"{suffix}");')
                self.failure(actual, 10, suffix)
            actual = self.invoke(prefix(paths) + 'rs_drop(s0);'
                                 'rs_part_display(winner,carrier,6,s0,s1,0,0);'
                                 f'rs_checkpoint(carrier,"{suffix}");')
            self.failure(actual, 10, suffix)

    def failure(self, actual, committed, forbidden):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertEqual(self.rows(actual, "rs_part_display "), [])
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertFalse(forbidden.exists())

    def test_work_family_query_and_reservation_stops_never_publish_a_tuple(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-display-stops-") as temporary:
            root = Path(temporary); paths = self.inputs(root)
            complete = self.produce(paths, 1, 1)
            self.retired(complete)
            baseline = self.display_row(complete, 1, 1, 20, 2)
            work_cap = int(baseline["work"]) - 1
            prefix_rows = [self.row(complete, "rs_fold_input " + name + " ") for name in ("carrier", "s0", "s1")]
            self.assertGreater(work_cap, max(int(row["prepare_work"]) for row in prefix_rows))
            aggregate_cap = int(baseline["reserved_bytes"]) - 1
            self.assertGreater(aggregate_cap, max(int(row["reserved_bytes"]) for row in prefix_rows))
            suffix = root / "unpublished.pb"
            limits = (("--max-node-site-work", str(work_cap)), ("--controller-bytes", "64"),
                      ("--score-bytes", "64"), ("--aggregate-bytes", str(aggregate_cap)))
            for flags in limits:
                with self.subTest(flags=flags):
                    actual = self.invoke(prefix(paths) + 'rs_part_display(winner,carrier,6,s0,s1,1,1);'
                                         f'rs_checkpoint(carrier,"{suffix}");', flags)
                    self.failure(actual, 9, suffix)
                    self.assertTrue(any(text in actual.stderr for text in
                                        ("limit", "budget", "exceeds", "allocation")), actual.stderr)

    def test_authored_seven_argument_syntax_and_submission_atomicity(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-display-syntax-") as temporary:
            root = Path(temporary); script = root / "commands.l3"
            valid = (
                "rs_part_display(out,absent,6,old0,old1,0,1);",
                "const leaves=2*3;const left=1+1;const right=1-1;"
                "rs_part_display(out,absent,leaves,old0,old1,left,right);",
                "rs_part_display(out,absent,0,old0,old1,18446744073709551615,0);",
                "sample_batch(sampled,raw,1979,12,1);"
                "rs_part_display(out,absent,6,old0,old1,0,0);"
                "rs_spr_descent_reuse(descended,out,1,2);",
            )
            for text in valid:
                script.write_text(text, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = (
                "rs_part_display();", "rs_part_display(out,carrier,6,s0,s1,0);",
                "rs_part_display(out,carrier,6,s0,s1,0,0,0);",
                'rs_part_display("out",carrier,6,s0,s1,0,0);',
                "rs_part_display(out,carrier,6,s0,s1,-1,0);",
                "rs_part_display(out,carrier,6,s0,s1,1+,0);",
                "rs_part_display(out,carrier,6,s0,s1,18446744073709551616,0);",
                "rs_part_display(out,carrier,6,s0,s1,0,0) objects;",
            )
            for text in invalid:
                with self.subTest(text=text):
                    script.write_text("help;" + text, encoding="ascii")
                    actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("committed_commands=0;", actual.stderr)
                    self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
