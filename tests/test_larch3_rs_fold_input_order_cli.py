#!/usr/bin/env python3
"""Opt-in source child order, unchanged lexical default and exact owned observations."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import native_tree
from test_larch3_rs_joint_profiles_cli import objective
from test_larch3_rs_checkpoint_cli import wire_checkpoint

NAMES = tuple(f"same-prefix-complete-logical-leaf-{letter}" for letter in "abcd")
INPUT_ORDER = (2, 0, 3, 1)


def comb(order):
    tree = chr(ord("a") + order[0])
    for rank in order[1:]:
        tree = tree, chr(ord("a") + rank)
    return tree


def patterns():
    columns = [(2, 2, 1, 1)] * 2 + [(1, 1, 2, 2)]
    columns += [(mask, 2, 1, 4) for mask in range(1, 16)]
    reference = "AAA" + "".join("ACGT"[(mask - 1) % 4] for mask in range(1, 16))
    masks = [[column[rank] for column in columns] for rank in range(4)]
    return reference, masks


def fixture(reference, masks):
    names = {slot + 2: (NAMES[rank],) for slot, rank in enumerate(INPUT_ORDER)}
    overrides = {(slot + 2, site + 1): mask for slot, rank in enumerate(INPUT_ORDER)
                 for site, mask in enumerate(masks[rank])}
    return native_tree(reference, (0, 1, 1, 1, 1), overrides, names)


def clades(tree):
    """All rooted binary clades, allowing harmless left/right display rotations."""
    if isinstance(tree, bytes):
        return frozenset((tree,)), set()
    left, left_clades = clades(tree[0]); right, right_clades = clades(tree[1])
    members = left | right
    return members, left_clades | right_clades | {members}


def named_comb(order):
    tree = NAMES[order[0]].encode()
    for rank in order[1:]:
        tree = tree, NAMES[rank].encode()
    return tree


def star_objective(reference, masks):
    total = ua = 0
    for site, ref in enumerate(reference):
        costs = [sum(not (row[site] & (1 << state)) for row in masks) for state in range(4)]
        minimum = min(costs); closure = costs["ACGT".index(ref)] != minimum
        total += minimum + closure; ua += closure
    return total, ua


class RsFoldInputOrderCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def retired(self, actual):
        row = self.rows(actual, "objects ")[-1]
        self.assertEqual(tuple(row[key] for key in ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0", "0", "0", "0"))

    def test_explicit_input_order_default_lexical_and_all_observations_survive_reload(self):
        reference, masks = patterns()
        lexical = objective(comb((0, 1, 2, 3)), reference, masks)
        input_score = objective(comb(INPUT_ORDER), reference, masks)
        self.assertEqual((lexical, input_score), ((37, 3), (39, 2)))
        self.assertEqual(objective(comb((0, 1, 2, 3)), reference[:3], [row[:3] for row in masks]), (4, 1))
        self.assertEqual(objective(comb(INPUT_ORDER), reference[:3], [row[:3] for row in masks]), (6, 0))
        self.assertEqual(set(masks[0][3:]), set(range(1, 16)))
        expected_masks = {name.encode(): tuple(row) for name, row in zip(NAMES, masks)}
        expected_observations = reference.encode(), b"synthetic-rs-stage1", expected_masks
        with tempfile.TemporaryDirectory(prefix="ogi-fold-input-order-") as temporary:
            root = Path(temporary); source = root / "source.pb"; source.write_bytes(fixture(reference, masks))
            for storage, workers, tile in (("chain", "1", "1"), ("cdra", "4", "4")):
                with self.subTest(storage=storage, workers=workers, tile=tile):
                    lex_path = root / f"lex-{storage}.pb"; input_path = root / f"input-{storage}.pb"; copy_path = root / f"copy-{storage}.pb"
                    flags = ("--storage", storage, "--workers", workers, "--tile-sites", tile)
                    actual = self.invoke(f'load(raw,"{source}");rs_score(raw);rs_fold(lexical,raw);rs_fold_input(ordered,raw);drop(raw);'
                        'rs_fold_stats(lexical);rs_fold_stats(ordered);rs_score(lexical);rs_score(ordered);'
                        f'rs_checkpoint(lexical,"{lex_path}");rs_checkpoint(ordered,"{input_path}");rs_drop(lexical);rs_drop(ordered);objects;', flags)
                    self.success(actual); self.retired(actual)
                    created = self.rows(actual, ("rs_fold ", "rs_fold_input "))
                    stats = self.rows(actual, "rs_fold_stats ")
                    self.assertEqual((len(created), len(stats)), (2, 2))
                    for rows in (created, stats):
                        self.assertEqual(tuple(row["normalization"] for row in rows), ("lexical_left_comb", "input_order_left_comb"))
                        for row in rows:
                            self.assertEqual(tuple(row[key] for key in ("status", "nodes", "logical_leaves", "classes", "auxiliary_nodes", "prepared")),
                                             ("ready", "7", "4", "17", "2", "1"))
                        self.assertEqual(tuple(rows[0][key] for key in ("input_order_nodes", "input_order_children", "input_order_names")), ("0", "0", "0"))
                        self.assertEqual(tuple(rows[1][key] for key in ("input_order_nodes", "input_order_children", "input_order_names")), ("1", "4", "0"))
                    scores = self.rows(actual, "rs_score ")
                    self.assertEqual([row["policy"] for row in scores], ["native_multiway", "canonical_left_comb", "fixed_binary"])
                    self.assertEqual([(int(row["total"]), int(row["ua"])) for row in scores], [star_objective(reference, masks), lexical, input_score])
                    checkpoint = self.rows(actual, "rs_checkpoint ")
                    self.assertEqual([(row["completed"], row["verified"], row["published"], int(row["total"]), int(row["ua"])) for row in checkpoint],
                                     [("1", "1", "1", *lexical), ("1", "1", "1", *input_score)])
                    for path, order in ((lex_path, (0, 1, 2, 3)), (input_path, INPUT_ORDER)):
                        ref, identity, actual_masks, topology = wire_checkpoint(path)
                        self.assertEqual((ref, identity, actual_masks), expected_observations)
                        self.assertEqual(clades(topology), clades(named_comb(order)))
                        self.assertEqual(list(root.glob(path.name + ".tmp.*")), [])
                    # Native wire stores the resolved binary topology, not the
                    # source selector. Default reconstruction may rotate siblings
                    # but must preserve that rooted topology and every observation.
                    fresh = self.invoke(f'load(raw,"{input_path}");rs_score(raw);rs_fold(restored,raw);drop(raw);'
                        f'rs_fold_stats(restored);rs_score(restored);rs_checkpoint(restored,"{copy_path}");rs_drop(restored);objects;', flags)
                    self.success(fresh); self.retired(fresh)
                    self.assertEqual([(row["policy"], int(row["total"]), int(row["ua"])) for row in self.rows(fresh, "rs_score ")],
                                     [("native_multiway", *input_score), ("canonical_left_comb", *input_score)])
                    self.assertEqual(self.rows(fresh, "rs_fold_stats ")[0]["normalization"], "lexical_left_comb")
                    ref, identity, actual_masks, topology = wire_checkpoint(copy_path)
                    self.assertEqual((ref, identity, actual_masks), expected_observations)
                    self.assertEqual(clades(topology), clades(named_comb(INPUT_ORDER)))
                    self.assertEqual(list(root.glob(copy_path.name + ".tmp.*")), [])

    def test_authored_selector_shapes_and_failed_creations_do_not_publish_or_run_suffix(self):
        reference, masks = patterns()
        with tempfile.TemporaryDirectory(prefix="ogi-fold-input-errors-") as temporary:
            root = Path(temporary); script = root / "check.l3"; source = root / "source.pb"
            source.write_bytes(fixture(reference, masks))
            script.write_text("rs_fold_input(fold,absent);rs_fold_stats(fold);rs_drop(fold);", encoding="ascii")
            checked = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((checked.returncode, checked.stdout, checked.stderr), (0, "", ""))
            malformed = ("rs_fold_input();", "rs_fold_input(a);", "rs_fold_input(a,b,c);",
                         'rs_fold_input(a,b,"input_order_left_comb");', "rs_fold_input((a),b);",
                         "rs_fold_input(a,(b));", "rs_fold_input(a,1);", "rs_fold_input a,b;")
            for command in malformed:
                script.write_text("help;" + command, encoding="ascii")
                failed = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(failed.returncode, 1, failed.stderr)
                self.assertEqual(failed.stdout, ""); self.assertIn("committed_commands=0;", failed.stderr)
            failed = self.invoke(f'load(raw,"{source}");rs_fold_input(first,raw);drop(raw);rs_fold_input(second,first);load(suffix,"{source}");')
            self.assertEqual(failed.returncode, 1, failed.stderr); self.assertIn("committed_commands=3;", failed.stderr)
            self.assertEqual(len(self.rows(failed, ("rs_fold ", "rs_fold_input "))), 1)
            self.assertNotIn("loaded suffix ", failed.stdout); self.assertNotIn("ownership imbalance", failed.stderr)
            for flags in (("--output-bytes", "64"), ("--max-node-site-work", "1"), ("--aggregate-bytes", str(70 << 20))):
                failed = self.invoke(f'load(raw,"{source}");rs_fold_input(fold,raw);load(suffix,"{source}");', flags)
                self.assertEqual(failed.returncode, 1, failed.stderr); self.assertIn("committed_commands=1;", failed.stderr)
                self.assertEqual(self.rows(failed, ("rs_fold ", "rs_fold_input ")), [])
                self.assertNotIn("loaded suffix ", failed.stdout); self.assertNotIn("ownership imbalance", failed.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
