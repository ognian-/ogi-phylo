#!/usr/bin/env python3
"""Tile-prefix pruning retains weighted classes and owned whole witnesses."""
import argparse
from functools import lru_cache
from itertools import product
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded
from test_larch3_rs_part_display_cli import data, display
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_spr_sweep_cli import named

WORK = 1000000000
EARLY = "rs_part_bnb_cached_early"
OLD = ("rs_part_joint", "rs_part_bnb", "rs_part_bnb_cached")
FIELDS = ("bound_early_cut_requested", "bound_class_cells", "bound_tiles", "bound_checks",
          "bound_early_cuts", "bound_skipped_classes", "bound_skipped_tiles", "bound_tail_lower_bound")


def strict_tail():
    reference, masks = data()
    return reference[:6] + "CG", [values[:6] + [15, 15] for values in masks]


def tail_data(late=False):
    original = tuple(values[0] for values in data()[1])
    positive = [1 <= site <= 5 if late else site < 6 for site in range(8)]
    reference = "".join("A" if present else "G" if site == 7 else "C"
                        for site, present in enumerate(positive))
    return reference, [[original[leaf] if present else 15 for present in positive] for leaf in range(8)]


@lru_cache(maxsize=None)
def raw_objective(tree, column):
    # Enumerate only free internal endpoints. A terminal's minimum edge cost
    # is zero exactly when its allowed mask contains the parent's state.
    # This is independent of shipped Fitch/context/cache rows and avoids
    # expanding every allowed terminal state for all-ambiguous columns.
    internal_edges, terminals = [], []
    count = 0

    def visit(part, parent=None):
        nonlocal count
        if isinstance(part, str):
            terminals.append((parent, column[ord(part) - ord("a")]))
            return
        node = count; count += 1
        if parent is not None:
            internal_edges.append((node, parent))
        for child in part:
            visit(child, node)

    visit(tree)
    best, roots = 1000000, 0
    for states in product(range(4), repeat=count):
        cost = sum(states[child] != states[parent] for child, parent in internal_edges)
        cost += sum(not (mask & (1 << states[parent])) for parent, mask in terminals)
        if cost < best:
            best, roots = cost, 1 << states[0]
        elif cost == best:
            roots |= 1 << states[0]
    return best, roots


@lru_cache(maxsize=None)
def direct(tree, reference, masks):
    total = ua = 0
    for site, ref in enumerate(reference):
        cost, roots = raw_objective(tree, tuple(row[site] for row in masks))
        closure = not (roots & (1 << "ACGT".index(ref)))
        total += cost + closure; ua += closure
    return total, ua


def oracle(domain, swapped=False, width=1):
    reference, masks = domain; masks = tuple(map(tuple, masks))
    columns = [(ref, tuple(row[site] for row in masks)) for site, ref in enumerate(reference)]
    classes = list(dict.fromkeys(columns)); weights = [columns.count(key) for key in classes]
    trees = [display(left, right ^ swapped) for left in range(3) for right in range(2)]
    scores = [direct(tree, reference, masks) for tree in trees]
    per_class = [[direct(tree, ref, tuple((value,) for value in column))[0]
                  for ref, column in classes] for tree in trees]
    upper = scores[0][0]
    out = dict(bound_early_cut_requested=1, bound_class_cells=0, bound_tiles=0, bound_checks=0,
               bound_early_cuts=0, bound_skipped_classes=0, bound_skipped_tiles=0, bound_tail_lower_bound=0)
    out.update(candidates_scored=1, covered_derivations=0, pruned_prefixes=0, gains=0, continued=0)
    tiles = (len(classes) + width - 1) // width
    for left in range(3):
        lower = first = 0
        while first < len(classes):
            end = min(first + width, len(classes)); out["bound_tiles"] += 1
            for c in range(first, end):
                lower += min(per_class[2 * left][c], per_class[2 * left + 1][c]) * weights[c]
                out["bound_class_cells"] += 1
            first = end
            if first < len(classes):
                out["bound_checks"] += 1
                if lower >= upper:
                    out["bound_early_cuts"] += 1; out["bound_skipped_classes"] += len(classes) - first
                    break
                out["continued"] += 1
        if lower >= upper:
            out["pruned_prefixes"] += 1; out["covered_derivations"] += 2 - (left == 0)
            continue
        for right in range(2):
            if left == right == 0:
                continue
            out["candidates_scored"] += 1
            if scores[2 * left + right][0] < upper:
                upper = scores[2 * left + right][0]; out["gains"] += 1
    out["bound_skipped_tiles"] = 3 * tiles - out["bound_tiles"]
    return scores, min(range(6), key=lambda i: scores[i][0]), classes, out


def prefix(paths):
    return "".join(f'load(raw_{name},"{path}");rs_fold_input({name},raw_{name});drop(raw_{name});'
                   for name, path in zip(("carrier", "s0", "s1"), paths))


class RsPartEarlyCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK),
                               "--tile-sites", "1", *flags], input=script, text=True,
                              capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def row(self, actual, tag):
        rows = self.rows(actual, tag); self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root, domain, swapped=False):
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb"))
        for path, tree in zip(paths, (display(0, int(swapped)), display(1, 0, True), display(2, 1, True))):
            path.write_bytes(encoded(tree, *domain))
        return paths

    def produce(self, command, paths, checkpoint=None, flags=(), expression="6", declaration=""):
        saved = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return self.invoke(prefix(paths) + declaration + f'{command}(winner,carrier,{expression},s0,s1);'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_score(winner);' + saved +
                           'rs_drop(winner);objects;', flags)

    def scientific_row(self, actual, command, domain, swapped=False, width=1):
        scores, selected, classes, expected = oracle(domain, swapped, width); total, ua = scores[selected]
        row = self.row(actual, command + " winner ")
        wanted = {"status": "complete", "scope": "frozen_context_two_slot_family", "total": str(total), "ua": str(ua),
                  "verified_total": str(total), "verified_ua": str(ua), "seed_total": str(scores[0][0]), "seed_ua": str(scores[0][1]),
                  "seed_verified": "1", "derivations": "6", "selected_derivation": str(selected),
                  "left_choice": str(selected // 2), "right_choice": str(selected % 2),
                  "classes": str(len(classes)), "sites": str(len(domain[0])), "logical_leaves": "8",
                  "identity_verifications": "1", "context_classes_completed": str(len(classes)),
                  "prepared": "1", "optimal": "1", "materialized": "1", "verified": "1", "completed": "1", "published": "1",
                  "query_current_bytes": "0", "family_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        if command == EARLY:
            self.assertEqual({key: int(row[key]) for key in FIELDS}, {key: expected[key] for key in FIELDS})
            self.assertEqual(int(row["right_cache_lookups"]), 4 * expected["bound_class_cells"])
            self.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), 3 * len(classes))
            self.assertEqual(int(row["bound_tiles"]) + int(row["bound_skipped_tiles"]), 3 * ((len(classes) + width - 1) // width))
            for key in ("candidates_scored", "covered_derivations", "pruned_prefixes"):
                self.assertEqual(int(row[key]), expected[key])
            for key in ("incumbents_verified", "provisional_gains", "temporary_restorations"):
                self.assertEqual(int(row[key]), expected["gains"])
        else:
            self.assertTrue(all(key not in row for key in FIELDS), row)
        if command in (OLD[2], EARLY):
            tiles = (len(classes) + width - 1) // width
            cache = dict(cache_requested=1, cache_prepared=1, right_cache_rows=len(classes),
                         right_cache_payload_bytes=32 * len(classes), right_cache_charge_bytes=32 * len(classes) + 16,
                         right_topologies_prepared=2, right_cache_options_completed=2, right_cache_tiles=2 * tiles,
                         right_cache_node_class_cells=10 * len(classes), right_cache_response_updates=8 * len(classes))
            self.assertEqual({key: int(row[key]) for key in cache}, cache)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), 6)
        self.assertGreater(int(row["identity_work"]), 0)
        self.assertGreaterEqual(int(row["final_work"]), int(row["verification_work"]))
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("selector_work", "family_work", "optimization_work")))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        for key in ("global_optimal", "all_optimal", "converged", "plateau", "contextual_ua"):
            self.assertNotIn(key, row)
        scored = self.row(actual, "rs_score winner ")
        self.assertEqual((scored["total"], scored["ua"], scored["classes"], scored["sites"]),
                         (str(total), str(ua), str(len(classes)), str(len(domain[0]))))
        for source, retained in (("carrier", "3"), ("s0", "2"), ("s1", "1")):
            dropped = self.row(actual, "rs_drop " + source + " ")
            self.assertEqual((dropped["retained_objects"], dropped["loads"]), (retained, "3"))
        return row

    def checkpoint(self, actual, path, domain, swapped=False):
        scores, selected, _, _ = oracle(domain, swapped); row = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(row[key] for key in ("status", "completed", "verified", "published")), ("complete", "1", "1", "1"))
        self.assertEqual((row["total"], row["ua"]), tuple(map(str, scores[selected])))
        reference, identity, observations, topology = wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(observations, {named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(domain[1])})
        self.assertEqual(topology, named(display(selected // 2, (selected % 2) ^ swapped)))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        actual = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(fresh,raw);drop(raw);rs_score(fresh);rs_drop(fresh);objects;')
        self.retired(actual)
        for tag in ("rs_score raw ", "rs_score fresh "):
            row = self.row(actual, tag)
            self.assertEqual((row["total"], row["ua"]), tuple(map(str, scores[selected])))

    def test_strict_gain_old_modes_and_uneven_full_tiles(self):
        domain = data(); scores, selected, _, _ = oracle(domain, True)
        self.assertEqual(scores, [(22, 2), (20, 2), (20, 2), (22, 2), (22, 2), (22, 2)])
        self.assertEqual(selected, 1)
        with tempfile.TemporaryDirectory(prefix="ogi-part-early-gain-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain, True); checkpoints = []
            for command in (*OLD, EARLY):
                path = root / (command + ".pb"); actual = self.produce(command, paths, path)
                self.retired(actual); self.scientific_row(actual, command, domain, True)
                self.checkpoint(actual, path, domain, True); checkpoints.append(path.read_bytes())
            self.assertEqual(checkpoints, [checkpoints[0]] * 4)
            for width in (4, 6):
                actual = self.produce(EARLY, paths, flags=("--tile-sites", str(width), "--storage", "cdra", "--workers", "4"),
                                      expression="part", declaration="const part=2*3;")
                self.retired(actual); row = self.scientific_row(actual, EARLY, domain, True, width)
                if width == 6:
                    self.assertEqual([row[key] for key in ("bound_checks", "bound_early_cuts", "bound_skipped_classes", "bound_skipped_tiles")], ["0"] * 4)

            domain = strict_tail(); paths = self.inputs(root, domain, True)
            scores, selected, _, expected = oracle(domain, True)
            self.assertEqual((scores[0][0], scores[selected][0], selected), (17, 15, 1))
            self.assertEqual(expected["gains"], 1)
            self.assertGreater(expected["bound_early_cuts"], 0)
            path = root / "verified-latest-ub.pb"; actual = self.produce(EARLY, paths, path)
            self.retired(actual); self.scientific_row(actual, EARLY, domain, True)
            self.checkpoint(actual, path, domain, True)

    def test_genuine_early_cut_and_weighted_late_continue(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-early-tail-") as temporary:
            root = Path(temporary)
            for late in (False, True):
                domain = tail_data(late); paths = self.inputs(root, domain)
                scores, _, classes, expected = oracle(domain)
                self.assertNotEqual(scores[0], scores[2]); self.assertEqual(len(classes), 3)
                self.assertGreater(expected["bound_early_cuts"], 0)
                self.assertGreater(expected["bound_skipped_classes"], 0)
                if late:
                    self.assertGreater(expected["continued"], 0)
                    self.assertEqual(expected["bound_class_cells"], 6)
                for width in (1, 2, 3):
                    actual = self.produce(EARLY, paths, flags=("--tile-sites", str(width)))
                    self.retired(actual); self.scientific_row(actual, EARLY, domain, width=width)
                path = root / f"late-{late}.pb"; actual = self.produce(EARLY, paths, path)
                self.retired(actual); self.scientific_row(actual, EARLY, domain)
                self.checkpoint(actual, path, domain)

    def test_total_tie_lower_ua_and_zero_keep_first_identity(self):
        tie = ("A", [[value] for value in (1, 1, 2, 1, 2, 2, 1, 2)])
        zero = ("ACG", [[15, 15, 15] for _ in range(8)])
        scores, selected, _, _ = oracle(tie)
        self.assertEqual(scores, [(4, 1), (4, 1), (4, 0), (4, 0), (4, 0), (4, 0)])
        self.assertEqual(selected, 0)
        with tempfile.TemporaryDirectory(prefix="ogi-part-early-tie-") as temporary:
            root = Path(temporary)
            for name, domain in (("ua", tie), ("zero", zero)):
                paths = self.inputs(root, domain); path = root / (name + ".pb")
                actual = self.produce(EARLY, paths, path); self.retired(actual)
                row = self.scientific_row(actual, EARLY, domain)
                self.assertEqual((row["selected_identity"], row["improved"], row["incumbents_verified"]), ("1", "0", "0"))
                self.checkpoint(actual, path, domain)

    def test_authored_binding_atomicity_and_resource_withdrawal(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-early-guards-") as temporary:
            root = Path(temporary); script = root / "commands.l3"
            valid = (f"{EARLY}(out,missing,6,s0,s1);", f"const n=2*3;{EARLY}(out,missing,n,s0,s1)",
                     f"{EARLY}(out,missing,18446744073709551615,s0,s1);",
                     "".join(f"{mode}(out{n},missing,6,s0,s1);" for n, mode in enumerate((*OLD, EARLY))))
            for text in valid:
                script.write_text(text, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = (f"{EARLY}();", f"{EARLY}(out,carrier,6,s0);", f"{EARLY}(out,carrier,6,s0,s1,0);",
                       f'{EARLY}("out",carrier,6,s0,s1);', f"{EARLY}(out,carrier,-1,s0,s1);",
                       f"{EARLY}(out,carrier,1+,s0,s1);", f"{EARLY}(out,carrier,18446744073709551616,s0,s1);",
                       f"{EARLY}(out,carrier,6,s0,s1) objects;")
            for text in invalid:
                script.write_text("help;" + text, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, "")); self.assertIn("committed_commands=0;", actual.stderr)
            domain = tail_data(True); paths = self.inputs(root, domain); actual = self.produce(EARLY, paths)
            self.retired(actual); baseline = self.scientific_row(actual, EARLY, domain)
            forbidden = root / "must-not-run.pb"
            cases = [("winner,carrier,6,s0,s1", ("--max-node-site-work", str(int(baseline["work"]) - 1))),
                     ("winner,carrier,6,s0,s1", ("--controller-bytes", "64")),
                     ("winner,carrier,6,s0,s1", ("--score-bytes", "64")),
                     ("winner,carrier,6,s0,s1", ("--aggregate-bytes", str(int(baseline["reserved_bytes"]) - 1)))]
            cases += [(argument, ()) for argument in ("winner,missing,6,s0,s1", "winner,carrier,6,missing,s1",
                       "carrier,carrier,6,s0,s1", "winner,carrier,0,s0,s1", "winner,carrier,3,s0,s1",
                       "winner,carrier,8,s0,s1", "winner,carrier,18446744073709551615,s0,s1")]
            for arguments, flags in cases:
                actual = self.invoke(prefix(paths) + f'{EARLY}({arguments});rs_checkpoint(carrier,"{forbidden}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                self.assertEqual(self.rows(actual, EARLY + " "), []); self.assertFalse(forbidden.exists())
                self.assertIn("committed_commands=9;", actual.stderr); self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
