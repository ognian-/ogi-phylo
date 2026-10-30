#!/usr/bin/env python3
"""Resident bank commands: literal complete observations and frozen carrier.

The oracle operates on immutable named binary tuples. It never uses native RS
messages, a bank query result, or its reported incumbent to establish a bound.
"""
import argparse
from functools import lru_cache
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import integer, message
from test_larch3_rs_checkpoint_cli import wire_checkpoint

MODES = ("rs_part_bank_joint", "rs_part_bank_bnb", "rs_part_bank_bnb_cached", "rs_part_bank_bnb_cached_early")
WORK, CLI_CALLS = 1000000000, 0
EXPECTED_CLI_CALLS = 90
IDENTITY = b"bank-original-reference-v1"
LEFT = ((("a", "b"), ("c", "d")), ((("a", "b"), "c"), "d"),
        ((("a", "c"), "b"), "d"), ((("a", "d"), "b"), "c"), (("a", "c"), ("b", "d")))
RIGHT = ((("e", "f"), "g"), (("e", "g"), "f"), ("e", ("f", "g")))
PAIRS = ((0, 0), (1, 1), (2, 0), (3, 2), (4, 0))
ROUNDS = ((1, 1), (2, 2), (3, 2), (4, 3), (5, 3))


def name(leaf):
    return f"bank-complete-original-leaf-{leaf}"


def named(tree):
    return name(tree).encode() if isinstance(tree, str) else tuple(named(child) for child in tree)


def display(left, right, donor=False):
    anchor = LEFT[left], RIGHT[right]
    return (anchor, ("h", "i")) if donor else ((anchor, "h"), "i")


def data():
    columns = [tuple(2 if leaf < 4 and code & (1 << leaf) else 1 for leaf in range(9)) for code in range(16)]
    columns += [tuple(2 if 4 <= leaf < 7 and code & (1 << (leaf - 4)) else 1 for leaf in range(9)) for code in range(8)]
    columns += [tuple(2 if leaf in (0, 3, 5, 6) else 1 for leaf in range(9))] * 4
    columns += [(3, 1, 2, 15, 4, 2, 4, 8, 3), (2,) * 9]
    columns += [tuple(2 if leaf in (0, 2, 5, 6) else 1 for leaf in range(9))] * 4
    return "A" * 28 + "TA" + "A" * 4, tuple(tuple(col[leaf] for col in columns) for leaf in range(9))


def encoded(tree, domain, identity=IDENTITY, renamed=None):
    """Independent original edge-mask wire fixture, including full missing masks."""
    reference, masks = domain
    parents, leaves = [], {}

    def visit(part, parent):
        node = len(parents) + 1
        parents.append(parent)
        if isinstance(part, str):
            leaves[node] = part
        else:
            for child in part:
                visit(child, node)
    visit(tree, 0)
    result = message(3, identity) + message(4, reference.encode())
    slots = {}
    for child, parent in enumerate(parents, 1):
        slot = slots.get(parent, 0)
        slots[parent] = slot + 1
        edge = integer(1, child - 1) + integer(2, parent) + integer(3, slot) + integer(4, child)
        if child in leaves:
            leaf = ord(leaves[child]) - 97
            for site, mask in enumerate(masks[leaf], 1):
                change = integer(1, site) + integer(2, "ACGT".index(reference[site - 1]))
                for state in range(4):
                    if mask & (1 << state):
                        change += integer(3, state)
                edge += message(5, change)
        result += message(1, edge)
    for node, leaf in leaves.items():
        full = name(leaf) if renamed is None else renamed.get(leaf, name(leaf))
        result += message(2, integer(1, node) + message(2, full.encode()))
    return result


@lru_cache(maxsize=None)
def literal_costs(tree, column):
    # Four explicit endpoint states and one edge per child. No terminal-state
    # Cartesian expansion, native Fitch row, or bank cache enters the oracle.
    if isinstance(tree, str):
        return tuple(0 if column[ord(tree) - 97] & (1 << state) else 1000000 for state in range(4))
    children = [literal_costs(child, column) for child in tree]
    return tuple(sum(min(cost + (state != parent) for state, cost in enumerate(child)) for child in children)
                 for parent in range(4))


@lru_cache(maxsize=None)
def score(tree, domain):
    reference, masks = domain
    total = ua = 0
    for site, ref in enumerate(reference):
        costs = literal_costs(tree, tuple(row[site] for row in masks))
        minimum = min(costs)
        closure = costs["ACGT".index(ref)] != minimum
        total += minimum + closure
        ua += closure
    return total, ua


@lru_cache(maxsize=None)
def oracle(domain, left=(0, 1, 2, 3, 4), right=(0, 1, 2), width=1, early=False):
    reference, masks = domain
    columns = [(ref, tuple(row[site] for row in masks)) for site, ref in enumerate(reference)]
    classes = tuple(dict.fromkeys(columns))
    weights = tuple(columns.count(column) for column in classes)
    trees = [display(a, b) for a in left for b in right]
    values = tuple(score(tree, domain) for tree in trees)
    cells = [[score(tree, (ref, tuple((mask,) for mask in column)))[0] for ref, column in classes] for tree in trees]
    selected = min(range(len(values)), key=lambda index: values[index][0])
    upper = values[0][0]
    expected = dict(bound_class_cells=0, bound_tiles=0, bound_checks=0, bound_early_cuts=0,
                    bound_skipped_classes=0, candidates_scored=1, covered_derivations=0,
                    pruned_prefixes=0, gains=0)
    prefixes = 0 if len(left) == len(right) == 1 else len(left)
    for a in range(prefixes):
        lower = first = 0
        while first < len(classes):
            end = min(first + width, len(classes))
            expected["bound_tiles"] += 1
            for c in range(first, end):
                # One complete coherent right tree is chosen per class for a
                # lower bound only. Whole-display candidates remain coherent.
                lower += min(cells[a * len(right) + b][c] for b in range(len(right))) * weights[c]
                expected["bound_class_cells"] += 1
            first = end
            if early and first < len(classes):
                expected["bound_checks"] += 1
                if lower >= upper:
                    expected["bound_early_cuts"] += 1
                    expected["bound_skipped_classes"] += len(classes) - first
                    break
        if lower >= upper:
            expected["pruned_prefixes"] += 1
            expected["covered_derivations"] += len(right) - (a == 0)
            continue
        for b in range(len(right)):
            if a == b == 0:
                continue
            expected["candidates_scored"] += 1
            if values[a * len(right) + b][0] < upper:
                upper = values[a * len(right) + b][0]
                expected["gains"] += 1
    expected["bound_skipped_tiles"] = prefixes * ((len(classes) + width - 1) // width) - expected["bound_tiles"]
    return values, selected, classes, expected


def load(path, target):
    return f'load(raw,"{path}");rs_fold_input({target},raw);drop(raw);'


def anchor(count="7"):
    return f'clade("{name("a")}",{count})'


class RsPartBankCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK),
                               "--tile-sites", "1", *flags], input=source, text=True, capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "part-bank-cli", "cli_invocations": CLI_CALLS,
                          "expected_cli_invocations": EXPECTED_CLI_CALLS}, sort_keys=True))

    @staticmethod
    def rows(actual, prefix):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def row(self, actual, prefix):
        rows = self.rows(actual, prefix)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def successful(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def retired(self, actual):
        self.successful(actual)
        row = self.rows(actual, "objects ")[-1]
        self.assertEqual(tuple(row[key] for key in ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root, domain, pairs=PAIRS):
        paths = tuple(root / f"source-{i}.pb" for i in range(len(pairs)))
        for i, (path, pair) in enumerate(zip(paths, pairs)):
            path.write_bytes(encoded(display(*pair, donor=i != 0), domain))
        return paths

    def bank_fields(self, row, domain, version, left, right, donors=None):
        values, _, classes, _ = oracle(domain, left, right)
        expected = dict(bank_version=str(version), donor_count=str(version - 1 if donors is None else donors),
                        part_leaves="7", left_leaves="4", right_leaves="3", left_options=str(len(left)),
                        right_options=str(len(right)), derivations=str(len(left) * len(right)), classes=str(len(classes)),
                        sites=str(len(domain[0])), logical_leaves="9", seed_total=str(values[0][0]), seed_ua=str(values[0][1]), prepared="1")
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertGreater(int(row["bank_generation"]), 0)
        self.assertGreater(int(row["owned_bytes"]), 0)
        self.assertLessEqual(int(row["controller_current_bytes"]), int(row["controller_peak_bytes"]))
        self.assertLessEqual(int(row["controller_peak_bytes"]), int(row["controller_limit_bytes"]))
        return values

    def scientific(self, row, command, domain, version, left, right, width=1):
        width = min(width, 16)
        values, selected, classes, expected = oracle(domain, left, right, width, command == MODES[3])
        self.bank_fields(row, domain, version, left, right)
        total, ua = values[selected]
        wanted = dict(status="complete", scope="frozen_context_two_slot_product", total=str(total), ua=str(ua),
                      verified_total=str(total), verified_ua=str(ua), selected_derivation=str(selected),
                      left_choice=str(selected // len(right)), right_choice=str(selected % len(right)),
                      identity_verifications="1", seed_verified="1", optimal="1", materialized="1", verified="1", completed="1", published="1",
                      query_current_bytes="0", materialized_nodes="17", verification_nodes="17", verification_classes=str(len(classes)))
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["tile_classes"]), width)
        count = len(left) * len(right)
        prefixes = 0 if count == 1 else len(left)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), count)
        if command == MODES[0]:
            self.assertEqual((row["bnb"], row["candidates_scored"], row["bounds"], row["covered_derivations"]), ("0", str(count), "0", "0"))
        else:
            self.assertEqual((row["bnb"], row["bounds"], row["left_branches"]), ("1", str(prefixes), str(prefixes)))
            for key in ("candidates_scored", "covered_derivations", "pruned_prefixes"):
                self.assertEqual(int(row[key]), expected[key], (key, domain, left, right, width))
            for key in ("incumbents_verified", "provisional_gains", "temporary_restorations"):
                self.assertEqual(int(row[key]), expected["gains"])
        if command in MODES[2:]:
            self.assertEqual((row["cache_requested"], row["cache_prepared"], row["right_topologies_prepared"]), ("1", str(int(count != 1)), str(len(right) if count != 1 else 0)))
        if command == MODES[3]:
            for key in ("bound_class_cells", "bound_tiles", "bound_checks", "bound_early_cuts", "bound_skipped_classes", "bound_skipped_tiles"):
                self.assertEqual(int(row[key]), expected[key], key)
            self.assertEqual(row["bound_tail_lower_bound"], "0")
            self.assertEqual(int(row["right_cache_lookups"]), 4 * expected["bound_class_cells"])
        self.assertEqual(int(row["work"]), int(row["optimization_work"]))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "converged", "plateau", "contextual_ua")))
        return values[selected], display(left[selected // len(right)], right[selected % len(right)])

    def checkpoint(self, actual, path, domain, tree, fresh=False):
        row = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(row[key] for key in ("completed", "verified", "published")), ("1",) * 3)
        reference, identity, masks, topology = wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), IDENTITY))
        self.assertEqual(masks, {name(chr(97 + leaf)).encode(): values for leaf, values in enumerate(domain[1])})
        self.assertEqual(topology, named(tree))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        if fresh:
            reloaded = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(restored,raw);drop(raw);rs_score(restored);rs_drop(restored);objects;')
            self.retired(reloaded)
            expected = tuple(map(str, score(tree, domain)))
            for tag in ("rs_score raw ", "rs_score restored "):
                row = self.row(reloaded, tag)
                self.assertEqual((row["total"], row["ua"]), expected)

    def rounds_script(self, paths, checkpoint, order=(1, 2, 3, 4)):
        source = load(paths[0], "carrier") + f'rs_part_bank_begin(bank,carrier,{anchor("leaves")});rs_drop(carrier);'
        source = "const leaves=1+2*3;" + source
        source += 'rs_part_bank_stats(bank);objects;'
        for round_index in range(5):
            if round_index:
                source += load(paths[order[round_index - 1]], "donor") + 'rs_part_bank_add(bank,donor);rs_drop(donor);rs_part_bank_stats(bank);objects;'
            for index, mode in enumerate(MODES):
                source += f'{mode}(winner,bank);rs_score(winner);'
                if round_index != 4 or index != 3:
                    source += 'rs_drop(winner);'
        source += f'rs_part_bank_retire(bank);objects;rs_score(winner);rs_checkpoint(winner,"{checkpoint}");rs_drop(winner);objects;'
        return source

    def assert_rounds(self, actual, domain, order=(1, 2, 3, 4), width=1):
        self.retired(actual)
        stats = self.rows(actual, "rs_part_bank_stats bank ")
        self.assertEqual(len(stats), 5)
        left, right = [0], [0]
        answers = []
        for round_index in range(5):
            if round_index:
                a, b = PAIRS[order[round_index - 1]]
                if a not in left:
                    left.append(a)
                if b not in right:
                    right.append(b)
            self.bank_fields(stats[round_index], domain, round_index + 1, tuple(left), tuple(right))
            self.assertEqual(len({row["bank_generation"] for row in stats}), 1)
            for mode in MODES:
                rows = self.rows(actual, mode + " winner ")
                self.assertEqual(len(rows), 5)
                answers.append(self.scientific(rows[round_index], mode, domain, round_index + 1, tuple(left), tuple(right), width))
                for key in ("bank_generation", "bank_version", "donor_count", "anchor_cut", "owned_bytes", "controller_current_bytes"):
                    self.assertEqual(rows[round_index][key], stats[round_index][key], key)
            # Reports keep the same committed family while every query creates
            # an independent output. A better winner cannot rebase its seed.
            self.assertEqual(tuple(int(stats[round_index][key]) for key in ("seed_total", "seed_ua")), score(display(0, 0), domain))
        scored = self.rows(actual, "rs_score winner ")
        self.assertEqual(len(scored), 21)
        self.assertEqual([(int(row["total"]), int(row["ua"])) for row in scored], [answer[0] for answer in answers] + [answers[-1][0]])
        begun = self.row(actual, "rs_part_bank_begin bank ")
        self.assertEqual(tuple(begun[key] for key in ("before_version", "bank_version", "donor_count", "published", "changed", "completed")), ("0", "1", "0", "1", "1", "1"))
        self.assertGreater(int(begun["selector_work"]), 0)
        self.assertGreaterEqual(int(begun["work"]), int(begun["selector_work"]) + int(begun["family_work"]))
        for index, row in enumerate(self.rows(actual, "rs_part_bank_add bank ")):
            self.assertEqual(tuple(row[key] for key in ("before_version", "bank_version", "donor_count", "published", "changed", "completed", "selector_work")),
                             (str(index + 1), str(index + 2), str(index + 1), "1", "1", "1", "0"))
            self.assertGreaterEqual(int(row["work"]), int(row["family_work"]))
            self.assertGreater(int(row["source_copy_bytes"]), 0)
            self.assertGreater(int(row["controller_peak_bytes"]), int(row["controller_current_bytes"]))
            self.assertEqual(row["query_current_bytes"], "0")
        inventories = self.rows(actual, "objects ")
        self.assertEqual([(row["graphs"], row["folds"]) for row in inventories], [("0", "0")] * 5 + [("0", "1"), ("0", "0")])
        self.assertEqual([row["has_part_bank"] for row in inventories], ["1"] * 5 + ["0", "0"])
        bank_inventory = self.rows(actual, "rs_part_bank bank ")
        self.assertEqual(len(bank_inventory), 5)
        for listed, current in zip(bank_inventory, stats):
            for key in ("bank_generation", "bank_version", "donor_count", "anchor_cut", "left_options", "right_options", "derivations", "owned_bytes", "reserved_bytes"):
                self.assertEqual(listed[key], current[key], key)
        for inventory in inventories[:5]:
            self.assertGreater(int(inventory["private_owned_bytes"]), 0)
        retired = self.row(actual, "rs_part_bank_retire bank ")
        self.assertEqual((retired["bank_version"], retired["donor_count"]), ("5", "4"))
        return answers[-1][1]

    def test_four_contributing_rounds_all_modes_pinned_sources_frozen_output(self):
        domain = data()
        values, selected, classes, _ = oracle(domain)
        self.assertEqual((len(values), len(domain[0])), (15, 34))
        self.assertEqual((selected, len(classes)), (8, 27))
        self.assertEqual(values, tuple((total, 2) for total in
                                      (70, 69, 62, 70, 69, 62, 66, 65, 58, 66, 65, 58, 66, 65, 58)))
        self.assertLess(values[selected][0], values[0][0])
        for choices in (LEFT, RIGHT):
            profiles = []
            for tree in choices:
                profile = []
                for c in range(len(domain[0])):
                    costs = literal_costs(tree, tuple(row[c] for row in domain[1]))
                    profile.append(tuple(min(cost + (state != parent) for state, cost in enumerate(costs)) for parent in range(4)))
                profiles.append(tuple(profile))
            self.assertEqual(len(set(profiles)), len(choices))
        with tempfile.TemporaryDirectory(prefix="ogi-bank-rounds-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            for width, storage, workers in ((1, "chain", "1"), (5, "cdra", "4"), (len(classes), "chain", "1")):
                checkpoint = root / f"winner-{width}.pb"
                actual = self.invoke(self.rounds_script(paths, checkpoint), ("--tile-sites", str(width), "--storage", storage, "--workers", workers))
                tree = self.assert_rounds(actual, domain, width=width)
                self.checkpoint(actual, checkpoint, domain, tree, fresh=True)

    def test_fifteen_literal_displays_all_patterns_and_frozen_outside(self):
        domain = data()
        values, _, _, _ = oracle(domain)
        self.assertEqual(len({repr(display(a, b)) for a in range(5) for b in range(3)}), 15)
        with tempfile.TemporaryDirectory(prefix="ogi-bank-literals-") as temporary:
            root = Path(temporary)
            for a in range(5):
                for b in range(3):
                    source, checkpoint = root / "literal.pb", root / f"fixed-{a}-{b}.pb"
                    source.write_bytes(encoded(display(a, b), domain))
                    script = load(source, "carrier") + f'rs_part_bank_begin(bank,carrier,{anchor()});rs_drop(carrier);'
                    script += f'{MODES[0]}(winner,bank);rs_part_bank_retire(bank);rs_score(winner);rs_checkpoint(winner,"{checkpoint}");rs_drop(winner);objects;'
                    actual = self.invoke(script)
                    self.retired(actual)
                    row = self.row(actual, MODES[0] + " winner ")
                    self.scientific(row, MODES[0], domain, 1, (a,), (b,))
                    self.assertEqual((int(row["total"]), int(row["ua"])), values[a * 3 + b])
                    self.checkpoint(actual, checkpoint, domain, display(a, b))

    def test_validated_noops_retain_versions_first_contributor_order_and_total_ties(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-bank-order-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            # This fifth donor is a different complete source graph, with the
            # carrier options and donor outside topology. No option grows.
            duplicate = root / "duplicate.pb"
            duplicate.write_bytes(encoded(display(0, 0, donor=True), domain))
            script = load(paths[0], "carrier") + f'rs_part_bank_begin(bank,carrier,{anchor()});rs_drop(carrier);'
            script += load(paths[1], "donor") + 'rs_part_bank_add(bank,donor);rs_part_bank_stats(bank);'
            script += 'rs_part_bank_add(bank,donor);rs_drop(donor);rs_part_bank_stats(bank);'
            script += load(duplicate, "duplicate") + 'rs_part_bank_add(bank,duplicate);rs_drop(duplicate);rs_part_bank_stats(bank);'
            script += f'{MODES[3]}(winner,bank);rs_part_bank_retire(bank);rs_drop(winner);objects;'
            actual = self.invoke(script)
            self.retired(actual)
            rows = self.rows(actual, "rs_part_bank_add bank ")
            self.assertEqual(len(rows), 3)
            for row in rows[1:]:
                self.assertEqual(tuple(row[key] for key in ("before_version", "bank_version", "donor_count", "completed", "changed", "published")), ("2", "2", "1", "1", "0", "0"))
                self.assertGreater(int(row["family_work"]), 0)
                self.assertGreater(int(row["family_compatibility_work"]), 0)
                self.assertEqual(row["query_current_bytes"], "0")
            stats = self.rows(actual, "rs_part_bank_stats bank ")
            for row in stats:
                self.bank_fields(row, domain, 2, (0, 1), (0, 1))
            for key in ("bank_generation", "bank_version", "donor_count", "owned_bytes", "reserved_bytes", "controller_current_bytes"):
                self.assertEqual(len({row[key] for row in stats}), 1, key)
            self.scientific(self.row(actual, MODES[3] + " winner "), MODES[3], domain, 2, (0, 1), (0, 1))

            # Reverse contributing order changes option ordinals, including
            # RIGHT first-contributor order. The frozen carrier stays first.
            checkpoint = root / "reverse.pb"
            reverse = self.invoke(self.rounds_script(paths, checkpoint, (4, 3, 2, 1)))
            tree = self.assert_rounds(reverse, domain, (4, 3, 2, 1))
            self.assertEqual(tree, display(4, 2))
            self.checkpoint(reverse, checkpoint, domain, tree)

            tied = "A", tuple((mask,) for mask in (1, 1, 2, 2, 1, 1, 2, 2, 15))
            values, selected, _, _ = oracle(tied)
            self.assertEqual((selected, values[0]), (0, (3, 1)))
            self.assertTrue(any(total == 3 and ua == 0 for total, ua in values[1:]))
            tied_paths = self.inputs(root, tied)
            checkpoint = root / "total-tie.pb"
            tie = self.invoke(self.rounds_script(tied_paths, checkpoint))
            tree = self.assert_rounds(tie, tied)
            for mode in MODES:
                for row in self.rows(tie, mode + " winner "):
                    self.assertEqual((row["selected_identity"], row["improved"], row["incumbents_verified"]), ("1", "0", "0"))
            self.checkpoint(tie, checkpoint, tied, tree)

    def test_positive_early_bounds_and_zero_tail_are_predicted_per_domain(self):
        domain = "ACG", ((2, 15, 15),) * 9
        values, _, classes, expected = oracle(domain, width=1, early=True)
        self.assertEqual((values[0], len(classes), expected["bound_early_cuts"], expected["bound_skipped_classes"]), ((1, 1), 3, 5, 10))
        with tempfile.TemporaryDirectory(prefix="ogi-bank-tail-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            for width in (1, 2, 3):
                checkpoint = root / f"tail-{width}.pb"
                actual = self.invoke(self.rounds_script(paths, checkpoint), ("--tile-sites", str(width)))
                tree = self.assert_rounds(actual, domain, width=width)
                self.checkpoint(actual, checkpoint, domain, tree)

    def denied(self, actual, forbidden, committed, forbidden_tags=()):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        for tag in forbidden_tags:
            self.assertEqual(self.rows(actual, tag), [], tag)
        self.assertFalse(forbidden.exists())

    def test_names_retirement_namespace_and_anchor_failures_stop_suffix(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-bank-names-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            forbidden = root / "must-not-run.pb"
            loaded = load(paths[0], "carrier")
            begun = loaded + f'rs_part_bank_begin(bank,carrier,{anchor()});'
            after = begun + 'rs_part_bank_retire(bank);'
            cases = [(loaded, f'rs_part_bank_begin(bank,missing,{anchor()});'),
                     (loaded, f'rs_part_bank_begin(carrier,carrier,{anchor()});'),
                     (begun, f'rs_part_bank_begin(second,carrier,{anchor()});'),
                     (begun, f'{MODES[0]}(bank,bank);'),
                     (begun, 'rs_part_bank_add(bank,missing);'),
                     (begun, 'rs_part_bank_stats(missing);'),
                     (begun, 'rs_part_bank_retire(missing);'),
                     (after, 'rs_part_bank_stats(bank);'),
                     (after, 'rs_part_bank_add(bank,carrier);'),
                     (after, 'rs_part_bank_retire(bank);'),
                     (after, f'{MODES[3]}(winner,bank);')]
            for selected in (anchor("0"), anchor("1"), anchor("6"), anchor("9"), 'clade("missing-original-name",7)', 'clade("bank-complete-original-leaf-",7)'):
                cases.append((loaded, f'rs_part_bank_begin(bank,carrier,{selected});'))
            for setup, failing in cases:
                actual = self.invoke(setup + failing + f'rs_checkpoint(carrier,"{forbidden}");')
                self.denied(actual, forbidden, setup.count(";"))

    def test_incompatible_unused_donors_validate_complete_identity_before_noop(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-bank-compat-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            forbidden = root / "must-not-run.pb"
            changed = [list(row) for row in domain[1]]
            changed[0][0] = 4
            changed = domain[0], tuple(tuple(row) for row in changed)
            reference = "C" + domain[0][1:], domain[1]
            original = display(0, 0, donor=True)

            def swapped(part):
                # Move full named observations in the topology. Each name
                # still receives its original row, so this case isolates
                # membership rejection after complete compatibility succeeds.
                return {"b": "h", "h": "b"}.get(part, part) if isinstance(part, str) else tuple(swapped(child) for child in part)

            variants = [(changed, IDENTITY, None, original), (reference, IDENTITY, None, original),
                        (domain, b"foreign-bank-reference-v1", None, original),
                        (domain, IDENTITY, None, swapped(original)),
                        (domain, IDENTITY, {"i": "same-prefix-but-different-complete-name"}, original)]
            setup = load(paths[0], "carrier") + f'rs_part_bank_begin(bank,carrier,{anchor()});rs_drop(carrier);'
            for altered, identity, renamed, tree in variants:
                bad = root / "bad.pb"
                # Invalid observation identities must be checked even for
                # duplicate carrier options; the swapped topology separately
                # checks exact part membership with compatible observations.
                bad.write_bytes(encoded(tree, altered, identity, renamed))
                script = setup + load(bad, "bad")
                actual = self.invoke(script + f'rs_part_bank_add(bank,bad);rs_checkpoint(bad,"{forbidden}");')
                self.denied(actual, forbidden, script.count(";"), ("rs_part_bank_add bank ",))

    def test_resource_censors_stop_add_and_query_without_publishing_suffix(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-bank-censors-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            forbidden = root / "must-not-run.pb"
            setup = load(paths[0], "carrier") + f'rs_part_bank_begin(bank,carrier,{anchor()});rs_drop(carrier);' + load(paths[1], "donor")
            added = setup + 'rs_part_bank_add(bank,donor);rs_drop(donor);'
            for path in paths[2:]:
                added += load(path, "donor") + 'rs_part_bank_add(bank,donor);rs_drop(donor);'
            baseline = self.invoke(added + f'{MODES[3]}(winner,bank);rs_part_bank_retire(bank);rs_drop(winner);objects;')
            self.retired(baseline)
            adds = self.rows(baseline, "rs_part_bank_add bank ")
            self.assertEqual(len(adds), 4)
            add = adds[0]
            query = self.row(baseline, MODES[3] + " winner ")
            begin = self.row(baseline, "rs_part_bank_begin bank ")
            self.assertGreater(int(add["controller_peak_bytes"]), int(begin["controller_peak_bytes"]))
            # Hold begin successfully, then deny the actual OLD+STAGED peak.
            controller = int(add["controller_peak_bytes"]) - 1
            self.assertGreaterEqual(controller, int(begin["controller_peak_bytes"]))
            actual = self.invoke(setup + f'rs_part_bank_add(bank,donor);rs_checkpoint(donor,"{forbidden}");', ("--controller-bytes", str(controller)))
            self.denied(actual, forbidden, setup.count(";"), ("rs_part_bank_add bank ",))
            for flags in (("--score-bytes", "64"), ("--controller-bytes", "64")):
                actual = self.invoke(load(paths[0], "carrier") + f'rs_part_bank_begin(bank,carrier,{anchor()});rs_checkpoint(carrier,"{forbidden}");', flags)
                self.denied(actual, forbidden, 3, ("rs_part_bank_begin bank ",))
            # The runtime work cap is per operation. Query performs no selector
            # or preparation, so its exact reported work is the boundary.
            self.assertGreater(int(query["work"]), max(int(row["work"]) for row in [begin, *adds]))
            actual = self.invoke(added + f'{MODES[3]}(winner,bank);rs_checkpoint(donor,"{forbidden}");',
                                 ("--max-node-site-work", str(int(query["work"]) - 1)))
            self.denied(actual, forbidden, added.count(";"), (MODES[3] + " winner ",))
            self.assertEqual(len(self.rows(actual, "rs_part_bank_begin bank ")), 1)
            self.assertEqual(len(self.rows(actual, "rs_part_bank_add bank ")), 4)
            self.assertEqual(self.rows(actual, "rs_part_bank_add bank ")[-1]["bank_version"], "5")

    def test_authored_eight_forms_exact_named_selector_and_submission_atomicity(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-syntax-") as temporary:
            script = Path(temporary) / "commands.l3"
            valid = (f'rs_part_bank_begin(bank,carrier,{anchor()});',
                     f'const n=(1+2)*2+1;rs_part_bank_begin(bank,carrier,{anchor("n")});',
                     'rs_part_bank_add(bank,donor);' + ''.join(f'{mode}(winner,bank);' for mode in MODES) + 'rs_part_bank_stats(bank);rs_part_bank_retire(bank);')
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ['rs_part_bank_begin();', 'rs_part_bank_begin(b,c,7);', 'rs_part_bank_begin(b,c,clade);',
                       'rs_part_bank_begin(b,c,clade("a"));', 'rs_part_bank_begin(b,c,clade(a,7));',
                       'rs_part_bank_begin(b,c,clade("",7));', 'rs_part_bank_begin(b,c,clade("a",-1));',
                       'rs_part_bank_begin(b,c,clade("a",1+));', 'rs_part_bank_begin(b,c,clade("a",18446744073709551616));',
                       'rs_part_bank_begin(b,c,clade("a",7,8));', 'rs_part_bank_add(b);', 'rs_part_bank_add(b,c,d);',
                       'rs_part_bank_add("b",c);', 'rs_part_bank_stats();', 'rs_part_bank_stats(b,c);',
                       'rs_part_bank_retire();', 'rs_part_bank_retire(b,c);']
            for mode in MODES:
                invalid.extend((f'{mode}(out);', f'{mode}(out,b,extra);', f'{mode}("out",b);', f'{mode}(out,b) objects;'))
            for source in invalid:
                script.write_text("help;" + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
