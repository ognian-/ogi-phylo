#!/usr/bin/env python3
"""Exact complete-profile reduction controls; bounded batches are native tested."""
import argparse
import itertools
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import native_tree
from test_larch3_rs_joint_cli import fixture as old_fixture, prefix, root_passes, assert_default_response_cache

Q0, Q1 = (("a", "b"), ("c", "d")), (("a", "c"), ("b", "d"))
PAIR = ("e", "f")
TRIPLE0, TRIPLE1 = (("a", "b"), "c"), ("a", ("b", "c"))
RIGHT0, RIGHT1 = (("d", "e"), "f"), ("d", ("e", "f"))


def inside(tree, column):
    """Direct endpoint assignment enumeration, without a reused DP/message row."""
    nodes = []
    def visit(part):
        if isinstance(part, str):
            nodes.append((-1, -1, ord(part) - ord("a")))
        else:
            left = visit(part[0]); right = visit(part[1]); nodes.append((left, right, -1))
        return len(nodes) - 1
    root = visit(tree); costs = [None] * 4
    allowed = [range(4) if leaf < 0 else tuple(state for state in range(4) if column[leaf] & (1 << state))
               for left, right, leaf in nodes]
    for states in itertools.product(*allowed):
        cost = sum((states[node] != states[left]) + (states[node] != states[right])
                   for node, (left, right, leaf) in enumerate(nodes) if leaf < 0)
        at = states[root]
        if costs[at] is None or cost < costs[at]:
            costs[at] = cost
    return costs


def objective(tree, reference, rows):
    total = ua = 0
    for site, ref in enumerate(reference):
        row = inside(tree, tuple(masks[site] for masks in rows)); minimum = min(row)
        closure = row["ACGT".index(ref)] != minimum
        total += minimum + closure; ua += closure
    return total, ua


def oracle(left, right, reference, rows):
    columns = [(ref, tuple(row[site] for row in rows)) for site, ref in enumerate(reference)]
    classes = list(dict.fromkeys(columns)); weights = [columns.count(key) for key in classes]
    groups, profile_retained, retained, dominance_removed = 0, 1, 1, 0
    survivors = []
    for choices in (left, right):
        profiles = []
        for tree in choices:
            baseline, masks, attached = 0, [], []
            for (_, column), weight in zip(classes, weights):
                values = inside(tree, column); minimum = min(values)
                masks.append(sum(1 << state for state, cost in enumerate(values) if cost == minimum))
                baseline += weight * minimum
                # Attach the child endpoint to EACH parent state explicitly.
                # Comparing raw inside rows would prove a different relation.
                attached.append(tuple(min(cost + (parent != child) for child, cost in enumerate(values))
                                      for parent in range(4)))
            profiles.append((tuple(masks), baseline, attached))
        selected = {}
        for ordinal, (mask, baseline, _) in enumerate(profiles):
            if mask not in selected or baseline < selected[mask][0]:
                selected[mask] = baseline, ordinal
        equal = sorted(value[1] for value in selected.values()); kept = []
        for ordinal in equal:
            # Literal four-state/class inequality, with one fixed earlier
            # alternative across all classes. No minimum/subset shortcut.
            if any(all(a <= b for left_row, right_row in zip(profiles[earlier][2], profiles[ordinal][2])
                       for a, b in zip(left_row, right_row)) for earlier in kept):
                dominance_removed += 1
            else:
                kept.append(ordinal)
        groups += len(selected); profile_retained *= len(selected); retained *= len(kept)
        survivors.append(tuple(kept))
    scores = [objective((a, b), reference, rows) for a in left for b in right]
    ordinal = min(range(len(scores)), key=lambda index: scores[index][0])
    relaxed = sum(min(objective((a, b), ref, [[row[site]] for row in rows])[0]
                      for a in left for b in right) for site, ref in enumerate(reference))
    return {"total": scores[ordinal][0], "ua": scores[ordinal][1], "ordinal": ordinal,
            "classes": len(classes), "sites": len(reference), "raw": len(scores),
            "retained": retained, "profile_retained": profile_retained, "dominance_removed": dominance_removed,
            "survivors": tuple(survivors), "alternatives": len(left) + len(right),
            "groups": groups, "removed": len(left) + len(right) - groups, "relaxed": relaxed,
            "raw_scores": scores}


def encoded(tree, reference, rows):
    parents, names, overrides = [], {}, {}
    def visit(part, parent):
        node = len(parents) + 1; parents.append(parent)
        if isinstance(part, str):
            rank = ord(part) - ord("a"); names[node] = (f"{part}-full-original-profile-name",)
            for site, mask in enumerate(rows[rank], 1):
                overrides[node, site] = mask
        else:
            visit(part[0], node); visit(part[1], node)
    visit(tree, 0)
    return native_tree(reference, tuple(parents), overrides, names)


def quartet_data(first_weight, second_weight):
    columns = [(1, 1, 2, 2, 1, 1)] * first_weight + [(1, 2, 1, 2, 1, 1)] * second_weight
    return "A" * len(columns), [[column[leaf] for column in columns] for leaf in range(6)]


class RsJointProfilesCli(unittest.TestCase):
    def invoke(self, script, flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def successful(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def metrics(self, row, expected, tile):
        self.assertEqual(tuple(row[key] for key in ("status", "completed", "verified", "scoped_optimal", "published")),
                         ("complete", "1", "1", "1", "1"))
        for field, key in (("total", "total"), ("ua", "ua"), ("selected_derivation", "ordinal"),
                           ("classes", "classes"), ("sites", "sites"), ("derivations", "raw"),
                           ("retained_derivations", "retained"),
                           ("profile_retained_derivations", "profile_retained"), ("dominance_removed", "dominance_removed"),
                           ("profile_alternatives", "alternatives"), ("profile_groups", "groups"), ("profile_removed", "removed")):
            self.assertEqual(int(row[field]), expected[key], (field, row))
        self.assertEqual(int(row["derivations_scored"]) + int(row["derivations_pruned"]), expected["retained"])
        self.assertEqual(int(row["class_derivation_cells"]), expected["classes"] * int(row["derivations_scored"]) + int(row["candidate_rejected_class_cells"]))
        self.assertEqual(int(row["profile_hash_cells"]), expected["classes"] * expected["alternatives"])
        self.assertEqual(int(row["classes_completed"]), expected["classes"])
        self.assertEqual(int(row["max_tile_classes"]), min(expected["classes"], tile))
        assert_default_response_cache(self, row, root_passes(row), occurrences=expected["alternatives"])
        if row["completion_ready"] == "1":
            self.assertEqual(int(row["completion_lower_bound"]), expected["relaxed"])
        self.assertEqual((row["query_current_bytes"], row["verified_total"], row["verified_ua"]),
                         ("0", str(expected["total"]), str(expected["ua"])))

    def retired(self, actual):
        self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))

    def test_opposite_class_baselines_weighted_raw_choice_and_fresh_checkpoint(self):
        with tempfile.TemporaryDirectory(prefix="ogi-joint-profile-weight-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            for first, second in ((1, 1), (1, 2), (2, 1)):
                reference, masks = quartet_data(first, second)
                expected = oracle((Q0, Q1), (PAIR, PAIR), reference, masks)
                self.assertEqual((expected["raw"], expected["retained"], expected["groups"], expected["ordinal"]),
                                 (4, 1, 2, 2 if first < second else 0))
                self.assertEqual((expected["total"], expected["ua"], expected["relaxed"]),
                                 (3 if first == second else 4, 0, first + second))
                a.write_bytes(encoded((Q0, PAIR), reference, masks)); b.write_bytes(encoded((Q1, PAIR), reference, masks))
                for tile, storage, workers in ((1, "chain", "1"), (4, "cdra", "4")):
                    with self.subTest(weights=(first, second), tile=tile):
                        output = root / f"retained-{first}-{second}-{tile}.pb"
                        flags = ("--tile-sites", str(tile), "--storage", storage, "--workers", workers)
                        actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);'
                            f'rs_envelopes(grammar);rs_drop(grammar);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', flags)
                        self.successful(actual); self.metrics(self.rows(actual, "rs_optimize ")[0], expected, tile); self.retired(actual)
                        self.assertEqual([int(row["relaxed_total"]) for row in self.rows(actual, "rs_envelopes ")], [expected["relaxed"]] * 2)
                        self.assertEqual([(int(row["total"]), int(row["ua"])) for row in self.rows(actual, "rs_score ")], [(expected["total"], 0)])
                        checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                        self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")), ("1", "1", "1", str(expected["total"]), "0"))
                        fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);rs_score(restored);rs_drop(restored);objects;', flags)
                        self.successful(fresh); self.retired(fresh)
                        self.assertEqual([(int(row["total"]), int(row["ua"])) for row in self.rows(fresh, "rs_score ")], [(expected["total"], 0)])
                        self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_all_A_nine_raw_derivations_one_profile_and_D1_skips(self):
        reference, masks = "AAAAAAA", [[1] * 7 for _ in range(6)]
        expected = oracle((TRIPLE0, TRIPLE1, TRIPLE0), (RIGHT0, RIGHT1, RIGHT0), reference, masks)
        self.assertEqual((expected["raw"], expected["retained"], expected["groups"], expected["removed"]), (9, 1, 2, 4))
        # The four syntactic trees remain in the grammar despite one response.
        self.assertEqual(len({repr((a, b)) for a in (TRIPLE0, TRIPLE1, TRIPLE0)
                              for b in (RIGHT0, RIGHT1, RIGHT0)}), 4)
        with tempfile.TemporaryDirectory(prefix="ogi-joint-profile-duplicate-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(encoded((TRIPLE0, RIGHT0), reference, masks)); b.write_bytes(encoded((TRIPLE1, RIGHT1), reference, masks))
            script = (f'load(raw_a,"{a}");rs_fold(left,raw_a);drop(raw_a);load(raw_b,"{b}");rs_fold(right,raw_b);drop(raw_b);'
                      f'load(raw_copy,"{a}");rs_fold(copy,raw_copy);drop(raw_copy);'
                      'rs_union(first,left,right);rs_union(grammar,first,copy);rs_drop(first);rs_drop(left);rs_drop(right);rs_drop(copy);'
                      'rs_optimize(winner,grammar);rs_drop(grammar);rs_optimize(second,winner);rs_drop(winner);rs_score(second);rs_drop(second);objects;')
            actual = self.invoke(script); self.successful(actual); self.retired(actual)
            rows = self.rows(actual, "rs_optimize "); self.assertEqual(len(rows), 2)
            self.metrics(rows[0], expected, 16)
            self.assertEqual((rows[1]["derivations"], rows[1]["retained_derivations"], rows[1]["derivations_scored"], rows[1]["total"], rows[1]["ua"]), ("1", "1", "1", "0", "0"))
            for field in ("profile_alternatives", "profile_groups", "profile_removed", "profile_hash_cells", "profile_comparisons", "profile_equality_passes", "profile_work"):
                self.assertEqual(rows[1][field], "0", field)
            assert_default_response_cache(self, rows[1], root_passes(rows[1]))

    def test_gap_mixed_and_TOTAL_tie_default_profiles_preserve_exact_science(self):
        with tempfile.TemporaryDirectory(prefix="ogi-joint-profile-defaults-") as temporary:
            root = Path(temporary); a, b = root / "a.pb", root / "b.pb"
            for mode in ("gap", "mixed", "ua_tie"):
                reference = "A" if mode == "ua_tie" else "AAAAAAA"
                masks = [[((1, 1, 2, 2, 1, 2)[leaf] if mode == "ua_tie" else
                           (2 if (leaf in (0, 1) if site < 2 else leaf in (1, 2)) else 1))
                          for site in range(len(reference))] for leaf in range(6)]
                if mode == "mixed":
                    for leaf in (3, 4, 5):
                        masks[leaf] = [2 if leaf < 5 else 1] * 7
                expected = oracle((TRIPLE0, TRIPLE1), (RIGHT0, RIGHT1), reference, masks)
                if mode == "mixed":
                    self.assertEqual([row[0] for row in expected["raw_scores"]], [19, 21, 16, 21])
                if mode == "gap":
                    self.assertEqual((expected["relaxed"], expected["total"]), (7, 9))
                if mode == "ua_tie":
                    self.assertEqual((expected["raw_scores"][0], expected["raw_scores"][2], expected["ordinal"]), ((3, 1), (3, 0), 0))
                a.write_bytes(old_fixture(mode=mode)); b.write_bytes(old_fixture(True, mode))
                actual = self.invoke(prefix(a, b) + 'rs_envelopes(grammar);rs_optimize(winner,grammar);rs_drop(grammar);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
                self.successful(actual); self.metrics(self.rows(actual, "rs_optimize ")[0], expected, 1); self.retired(actual)
                self.assertEqual(int(self.rows(actual, "rs_envelopes ")[0]["relaxed_total"]), expected["relaxed"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
