#!/usr/bin/env python3
"""Independent literal Sankoff controls for the ordered three-donor commands."""
import argparse
from functools import lru_cache
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_spr_sweep_cli import named

OFF, EARLY = "rs_part_joint3", "rs_part_bnb_cached_early3"
WORK, CLI_CALLS = 1000000000, 0
LEFT = ((("a", "b"), ("c", "d")), ((("a", "b"), "c"), "d"),
        ((("a", "c"), "b"), "d"), ((("a", "d"), "b"), "c"))
RIGHT = ((("e", "f"), "g"), (("e", "g"), "f"), ("e", ("f", "g")))

def display(left, right, donor=False):
    anchor = LEFT[left], RIGHT[right]
    return (anchor, ("h", "i")) if donor else ((anchor, "h"), "i")

def data():
    cols = [tuple(2 if leaf < 4 and code & (1 << leaf) else 1 for leaf in range(9)) for code in range(16)]
    cols += [tuple(2 if 4 <= leaf < 7 and code & (1 << (leaf - 4)) else 1 for leaf in range(9)) for code in range(8)]
    cols += [(2, 1, 1, 2, 1, 2, 2, 1, 1)] * 4 + [(3, 1, 2, 15, 4, 2, 4, 8, 3), (2,) * 9]
    return "A" * 28 + "TA", tuple(tuple(col[leaf] for col in cols) for leaf in range(9))

@lru_cache(maxsize=None)
def inside(tree, column):
    # Four-state literal Sankoff; ambiguous leaves never expand a state product.
    if isinstance(tree, str):
        return tuple(0 if column[ord(tree)-97] & (1 << state) else 1000000 for state in range(4))
    children = [inside(child, column) for child in tree]
    return tuple(sum(min(cost + (parent != state) for state, cost in enumerate(row)) for row in children)
                 for parent in range(4))

@lru_cache(maxsize=None)
def score(tree, reference, masks):
    total = ua = 0
    for site, ref in enumerate(reference):
        row = inside(tree, tuple(values[site] for values in masks)); minimum = min(row)
        closure = row["ACGT".index(ref)] != minimum
        total += minimum + closure; ua += closure
    return total, ua

@lru_cache(maxsize=None)
def oracle(domain, left=(0, 1, 2, 3), right=(0, 1, 2), width=1):
    reference, masks = domain
    cols = [(ref, tuple(row[site] for row in masks)) for site, ref in enumerate(reference)]
    classes = tuple(dict.fromkeys(cols)); weights = [cols.count(col) for col in classes]
    trees = [display(a, b) for a in left for b in right]
    scores = [score(tree, reference, masks) for tree in trees]
    cells = [[score(tree, ref, tuple((value,) for value in col))[0] for ref, col in classes] for tree in trees]
    selected = min(range(len(scores)), key=lambda i: scores[i][0]); upper = scores[0][0]
    e = dict(bound_class_cells=0, bound_tiles=0, bound_checks=0, bound_early_cuts=0,
             bound_skipped_classes=0, candidates_scored=1, covered_derivations=0, pruned_prefixes=0, gains=0)
    prefixes = 0 if len(left) == len(right) == 1 else len(left)
    for a in range(prefixes):
        lower = first = 0
        while first < len(classes):
            end = min(first + width, len(classes)); e["bound_tiles"] += 1
            for c in range(first, end):
                lower += min(cells[a * len(right) + b][c] for b in range(len(right))) * weights[c]
                e["bound_class_cells"] += 1
            first = end
            if first < len(classes):
                e["bound_checks"] += 1
                if lower >= upper:
                    e["bound_early_cuts"] += 1; e["bound_skipped_classes"] += len(classes) - first
                    break
        if lower >= upper:
            e["pruned_prefixes"] += 1; e["covered_derivations"] += len(right) - (a == 0)
            continue
        for b in range(len(right)):
            if a == b == 0: continue
            e["candidates_scored"] += 1
            if scores[a * len(right) + b][0] < upper:
                upper = scores[a * len(right) + b][0]; e["gains"] += 1
    e["bound_skipped_tiles"] = prefixes * ((len(classes) + width - 1) // width) - e["bound_tiles"]
    return scores, selected, classes, e

def prefix(paths):
    return "".join(f'load(raw_{name},"{path}");rs_fold_input({name},raw_{name});drop(raw_{name});'
                   for name, path in zip(("carrier", "s0", "s1", "s2"), paths))

class RsPartThreeCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK), "--tile-sites", "1", *flags],
                              input=script, text=True, capture_output=True, timeout=30)
    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "three-donor-cli", "cli_invocations": CLI_CALLS}, sort_keys=True))
    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]
    def row(self, actual, tag):
        rows = self.rows(actual, tag); self.assertEqual(len(rows), 1, actual.stdout + actual.stderr); return rows[0]
    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[k] for k in ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)
    @staticmethod
    def inputs(root, domain, pairs=((0, 0), (1, 1), (2, 0), (3, 2))):
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb", "s2.pb"))
        for i, (path, pair) in enumerate(zip(paths, pairs)):
            path.write_bytes(encoded(display(*pair, donor=i != 0), *domain))
        return paths
    def produce(self, command, paths, checkpoint=None, donors=("s0", "s1", "s2"), flags=(), expression="7", declarations=""):
        saved = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return self.invoke(prefix(paths) + declarations + f'{command}(winner,carrier,{expression},{",".join(donors)});'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_drop(s2);rs_score(winner);' + saved +
                           'rs_drop(winner);objects;', flags)
    def scientific(self, actual, command, domain, left=(0, 1, 2, 3), right=(0, 1, 2), width=1):
        width = min(width, 16)  # Workspace clamps its existing kernel default down to the CLI cap.
        scores, selected, classes, expected = oracle(domain, left, right, width); total, ua = scores[selected]
        row = self.row(actual, command + " winner "); count = len(left) * len(right)
        self.assertEqual(int(row["tile_classes"]), width)
        wanted = dict(status="complete", scope="frozen_context_two_slot_family", total=str(total), ua=str(ua),
                      verified_total=str(total), verified_ua=str(ua), seed_total=str(scores[0][0]), seed_ua=str(scores[0][1]),
                      seed_verified="1", part_leaves="7", left_leaves="4", right_leaves="3", left_options=str(len(left)),
                      right_options=str(len(right)), derivations=str(count), selected_derivation=str(selected),
                      left_choice=str(selected // len(right)), right_choice=str(selected % len(right)), classes=str(len(classes)),
                      sites=str(len(domain[0])), logical_leaves="9", source_count="3", sources_checked="3", identity_verifications="1",
                      selector_work="17", verification_nodes="17", verification_classes=str(len(classes)), materialized_nodes="17",
                      prepared="1", optimal="1", materialized="1", verified="1", completed="1", published="1",
                      family_current_bytes="0", query_current_bytes="0", output_baseline_bytes="0")
        self.assertEqual({k: row[k] for k in wanted}, wanted)
        if command == EARLY:
            for k in ("bound_class_cells", "bound_tiles", "bound_checks", "bound_early_cuts", "bound_skipped_classes",
                      "bound_skipped_tiles", "candidates_scored", "covered_derivations", "pruned_prefixes"):
                self.assertEqual(int(row[k]), expected[k], k)
            self.assertEqual((row["bnb"], row["cache_requested"], row["bound_early_cut_requested"], row["bound_tail_lower_bound"]), ("1", "1", "1", "0"))
            for k in ("incumbents_verified", "provisional_gains", "temporary_restorations"): self.assertEqual(int(row[k]), expected["gains"])
            self.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), len(left) * len(classes))
            self.assertEqual(int(row["right_cache_lookups"]), 4 * expected["bound_class_cells"])
            self.assertEqual(int(row["right_topologies_prepared"]), len(right))
        else:
            self.assertEqual((row["bnb"], row["candidates_scored"], row["covered_derivations"]), ("0", str(count), "0"))
            self.assertNotIn("bound_early_cut_requested", row)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), count)
        self.assertEqual(int(row["work"]), sum(int(row[k]) for k in ("selector_work", "family_work", "optimization_work")))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertTrue(all(k not in row for k in ("global_optimal", "all_optimal", "converged", "plateau", "contextual_ua")))
        scored = self.row(actual, "rs_score winner ")
        self.assertEqual((scored["total"], scored["ua"], scored["classes"], scored["sites"], scored["logical_leaves"]),
                         (str(total), str(ua), str(len(classes)), str(len(domain[0])), "9"))
        for source, retained in (("carrier", "4"), ("s0", "3"), ("s1", "2"), ("s2", "1")):
            dropped = self.row(actual, "rs_drop " + source + " "); self.assertEqual((dropped["retained_objects"], dropped["loads"]), (retained, "4"))
        return row
    def checkpoint(self, actual, path, domain, left=(0, 1, 2, 3), right=(0, 1, 2)):
        scores, selected, _, _ = oracle(domain, left, right); row = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(row[k] for k in ("status", "completed", "verified", "published")), ("complete", "1", "1", "1"))
        reference, identity, observed, topology = wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(observed, {named(chr(97 + leaf)): values for leaf, values in enumerate(domain[1])})
        self.assertEqual(topology, named(display(left[selected // len(right)], right[selected % len(right)])))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size); self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        # Fresh independent process after sources/family have retired.
        actual = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(fresh,raw);drop(raw);rs_score(fresh);rs_drop(fresh);objects;')
        self.retired(actual)
        for tag in ("rs_score raw ", "rs_score fresh "):
            row = self.row(actual, tag); self.assertEqual((row["total"], row["ua"]), tuple(map(str, scores[selected])))
        return topology
    def test_twelve_displays_new_profiles_all_patterns_and_owned_checkpoints(self):
        domain = data(); scores, selected, classes, _ = oracle(domain)
        self.assertEqual((len(scores), len(domain[0])), (12, 30)); self.assertLess(scores[selected][0], scores[0][0])
        for alternatives in (LEFT, RIGHT):
            profiles = [tuple(inside(tree, tuple(row[site] for row in domain[1])) for site in range(len(domain[0]))) for tree in alternatives]
            attached = [tuple(tuple(min(cost + (parent != state) for state, cost in enumerate(row)) for parent in range(4))
                              for row in profile) for profile in profiles]
            self.assertEqual(len(set(attached)), len(alternatives))
        with tempfile.TemporaryDirectory(prefix="ogi-three-all-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain); outputs = []
            for command in (OFF, EARLY):
                path = root / (command + ".pb"); actual = self.produce(command, paths, path)
                self.retired(actual); self.scientific(actual, command, domain); outputs.append(self.checkpoint(actual, path, domain))
            self.assertEqual(outputs[0], outputs[1])
            for width in (5, len(classes)):
                actual = self.produce(EARLY, paths, flags=("--tile-sites", str(width), "--storage", "cdra", "--workers", "4"),
                                      expression="leaves", declarations="const leaves=1+2*3;")
                self.retired(actual); self.scientific(actual, EARLY, domain, width=width)
    def test_source_order_duplicates_and_single_tuple(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-three-order-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain)
            cases = ((("s2", "s1", "s0"), (0, 3, 2, 1), (0, 2, 1)), (("s0", "s0", "s2"), (0, 1, 3), (0, 1, 2)))
            for donors, left, right in cases:
                for command in (OFF, EARLY):
                    path = root / (command + donors[0] + str(len(left)) + ".pb")
                    actual = self.produce(command, paths, path, donors=donors)
                    self.retired(actual); self.scientific(actual, command, domain, left, right); self.checkpoint(actual, path, domain, left, right)
            actual = self.produce(OFF, paths, donors=("carrier",) * 3)
            self.retired(actual); row = self.scientific(actual, OFF, domain, (0,), (0,))
            self.assertEqual((row["pinned_sources"], row["selected_identity"], row["improved"]), ("1", "1", "0"))
    def test_positive_early_bound_cuts_retain_full_class_tail(self):
        domain = "ACG", ((2, 15, 15),) * 9
        scores, _, classes, expected = oracle(domain)
        self.assertEqual((scores[0], len(classes), expected["bound_early_cuts"], expected["bound_skipped_classes"]), ((1, 1), 3, 4, 8))
        with tempfile.TemporaryDirectory(prefix="ogi-three-tail-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain)
            for width in (1, 2, 3):
                for command in (OFF, EARLY):
                    actual = self.produce(command, paths, flags=("--tile-sites", str(width)))
                    self.retired(actual); self.scientific(actual, command, domain, width=width)
            path = root / "positive-bound.pb"; actual = self.produce(EARLY, paths, path)
            self.retired(actual); self.scientific(actual, EARLY, domain); self.checkpoint(actual, path, domain)
    def test_total_tie_keeps_first_identity_even_with_lower_later_ua(self):
        domain = "A", tuple((mask,) for mask in (1, 1, 2, 15, 1, 2, 2, 1, 2)); left, right = (0, 1, 2, 3), (0, 1)
        scores, selected, _, _ = oracle(domain, left, right)
        self.assertEqual((selected, scores[0]), (0, (4, 1))); self.assertTrue(any(total == 4 and ua == 0 for total, ua in scores[1:]))
        with tempfile.TemporaryDirectory(prefix="ogi-three-ua-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain, ((0, 0), (1, 1), (2, 0), (3, 0)))
            for command in (OFF, EARLY):
                path = root / (command + ".pb"); actual = self.produce(command, paths, path)
                self.retired(actual); row = self.scientific(actual, command, domain, left, right)
                self.assertEqual((row["selected_identity"], row["improved"], row["incumbents_verified"]), ("1", "0", "0"))
                self.checkpoint(actual, path, domain, left, right)
    def failure(self, actual, forbidden):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertEqual(self.rows(actual, OFF + " ") + self.rows(actual, EARLY + " "), [])
        self.assertIn("committed_commands=12;", actual.stderr); self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertFalse(forbidden.exists())
    def test_runtime_atomicity_third_source_compatibility_and_resource_limits(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-three-guards-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain); forbidden = root / "must-not-run.pb"
            actual = self.produce(EARLY, paths); self.retired(actual); baseline = self.scientific(actual, EARLY, domain)
            for flags in (("--max-node-site-work", str(int(baseline["work"]) - 1)), ("--controller-bytes", "64"),
                          ("--score-bytes", "64"), ("--aggregate-bytes", str(int(baseline["reserved_bytes"]) - 1))):
                actual = self.invoke(prefix(paths) + f'{EARLY}(winner,carrier,7,s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");', flags)
                self.failure(actual, forbidden)
            for args in ("winner,missing,7,s0,s1,s2", "winner,carrier,7,s0,s1,missing", "carrier,carrier,7,s0,s1,s2",
                         "winner,carrier,0,s0,s1,s2", "winner,carrier,3,s0,s1,s2", "winner,carrier,9,s0,s1,s2"):
                actual = self.invoke(prefix(paths) + f'{OFF}({args});rs_checkpoint(carrier,"{forbidden}");')
                if args == "winner,carrier,3,s0,s1,s2":
                    from rs_part_three_partition_advance_oracle import assert_three_leaf_partition_call
                    assert_three_leaf_partition_call(self, actual, OFF, domain, forbidden,
                                                     display, inside, wire_checkpoint, named)
                else:
                    self.failure(actual, forbidden)
            changed = [list(row) for row in domain[1]]; changed[0][0] = 2
            for pair in ((3, 2), (0, 0)):
                bad = root / "incompatible-third.pb"; bad.write_bytes(encoded(display(*pair, donor=True), domain[0], changed))
                actual = self.invoke(prefix((*paths[:3], bad)) + f'{EARLY}(winner,carrier,7,s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");')
                self.failure(actual, forbidden)
    def test_authored_binding_expressions_and_submission_atomicity(self):
        with tempfile.TemporaryDirectory(prefix="ogi-three-syntax-") as temporary:
            script = Path(temporary) / "commands.l3"
            valid = (f'{OFF}(out,missing,7,s0,s1,s2);', f'const n=1+2*3;{EARLY}(out,missing,n,s0,s1,s2)',
                     f'{EARLY}(out,missing,18446744073709551615,s0,s1,s2);',
                     f'rs_part_joint(old,missing,6,s0,s1);{OFF}(out,missing,7,s0,s1,s2);'
                     f'rs_part_bnb_cached_early(old2,missing,6,s0,s1);{EARLY}(out2,missing,7,s0,s1,s2);')
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for command in (OFF, EARLY):
                invalid = (f'{command}();', f'{command}(out,carrier,7,s0,s1);', f'{command}(out,carrier,7,s0,s1,s2,extra);',
                           f'{command}("out",carrier,7,s0,s1,s2);', f'{command}(out,carrier,-1,s0,s1,s2);',
                           f'{command}(out,carrier,1+,s0,s1,s2);', f'{command}(out,carrier,18446744073709551616,s0,s1,s2);',
                           f'{command}(out,carrier,7,s0,s1,s2) objects;')
                for source in invalid:
                    script.write_text("help;" + source, encoding="ascii")
                    actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((actual.returncode, actual.stdout), (1, "")); self.assertIn("committed_commands=0;", actual.stderr)
                    self.assertNotIn("ownership imbalance", actual.stderr)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(); parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args(); unittest.main(argv=[sys.argv[0], *remaining])
