#!/usr/bin/env python3
"""Ordered part partitions share one original whole-tree frozen context."""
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
from test_larch3_rs_part_display_cli import data as original_data
from test_larch3_rs_part_cache_early_cli import raw_objective
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_part_bank_checkpoint_cli import wire_bank
from test_larch3_rs_spr_sweep_cli import named

MODES = ("rs_part_joint", "rs_part_bnb", "rs_part_bnb_cached", "rs_part_bnb_cached_early")
# Scientific owned/fresh/reversed/tile controls18; dedup/ordered/ties13;
# exact work/resources/all-source validation14; strict legacy/bank controls8.
WORK, CLI_CALLS, EXPECTED_CLI_CALLS = 1000000000, 0, 53
ANCHOR = 'clade("a-full-original-profile-name",6)'
LEFT = ((("a", "d"), "b"), (("a", "b"), "d"))
RIGHT = ((("c", "f"), "e"), (("c", "e"), "f"))


def carrier():
    return ((((("a", "b"), "c"), (("d", "e"), "f")), "g"), "h")


def display(left, right, donor=False, rotated=False):
    children = (LEFT[left], RIGHT[right])
    anchor = tuple(reversed(children)) if rotated else children
    return (anchor, ("g", "h")) if donor else ((anchor, "g"), "h")


def data():
    reference, masks = original_data()
    order = (0, 1, 2, 3, 4, 5, 7, 6)
    return "".join(reference[i] for i in order), tuple(tuple(row[i] for i in order) for row in masks)


@lru_cache(maxsize=None)
def score(tree, reference, masks):
    # The historical independent helper exhausts internal state assignments;
    # every terminal retains its complete original allowed-state mask.
    total = ua = 0
    for site, ref in enumerate(reference):
        cost, roots = raw_objective(tree, tuple(row[site] for row in masks))
        closure = not (roots & (1 << "ACGT".index(ref)))
        total += cost + closure
        ua += closure
    return total, ua


def partitions(reverse=False, duplicate=False, ordered=False):
    if ordered:
        return (((carrier(),),), ((display(0, 0),),), ((display(0, 0, rotated=True),),))
    choices = (1, 0) if reverse else (0, 1)
    if duplicate:
        choices = (0,)
    return (((carrier(),),), tuple(tuple(display(a, b) for b in choices) for a in choices))


def oracle(domain, groups, bounded=False, early=False, width=1):
    reference, masks = domain
    columns = [(ref, tuple(row[site] for row in masks)) for site, ref in enumerate(reference)]
    classes = list(dict.fromkeys(columns))
    weights = [columns.count(column) for column in classes]
    trees = [tree for partition in groups for row in partition for tree in row]
    values = [score(tree, reference, masks) for tree in trees]
    selected = min(range(len(values)), key=lambda ordinal: values[ordinal][0])
    bound_rows = []
    expected = dict(candidates_scored=1, covered_derivations=0, pruned_prefixes=0, gains=0,
                    bound_class_cells=0, bound_tiles=0, bound_checks=0, bound_early_cuts=0,
                    bound_skipped_classes=0, bound_skipped_tiles=0, bound_tail_lower_bound=0)
    upper, offset = values[0][0], 0
    for p, partition in enumerate(groups):
        for left, alternatives in enumerate(partition):
            contributions = []
            for (ref, column), weight in zip(classes, weights):
                contributions.append(min(score(tree, ref, tuple((mask,) for mask in column))[0]
                                         for tree in alternatives) * weight)
            bound_rows.append(tuple(contributions))
            # Original p0 is already independently full-scored on entry.
            if bounded and p == 0 and len(partition) == len(alternatives) == 1:
                continue
            lower = 0
            if bounded:
                for start in range(0, len(classes), width):
                    end = min(start + width, len(classes))
                    lower += sum(contributions[start:end])
                    if early:
                        expected["bound_tiles"] += 1
                        expected["bound_class_cells"] += end - start
                    if early and end < len(classes):
                        expected["bound_checks"] += 1
                        if lower >= upper:
                            expected["bound_early_cuts"] += 1
                            expected["bound_skipped_classes"] += len(classes) - end
                            expected["bound_skipped_tiles"] += (len(classes) - end + width - 1) // width
                            break
                if lower >= upper:
                    expected["pruned_prefixes"] += 1
                    expected["covered_derivations"] += len(alternatives) - (p == left == 0)
                    continue
            for right, _ in enumerate(alternatives):
                if p == left == right == 0:
                    continue
                ordinal = offset + left * len(alternatives) + right
                expected["candidates_scored"] += 1
                if values[ordinal][0] < upper:
                    upper = values[ordinal][0]
                    expected["gains"] += 1
        offset += sum(map(len, partition))
    return values, selected, classes, bound_rows, expected


def load(path, name):
    return f'load(raw_{name},"{path}");rs_fold_input({name},raw_{name});drop(raw_{name});'


def prefix(paths):
    return "".join(load(path, name) for name, path in zip(("carrier", "s0", "s1"), paths))


class RsPartPartitionsCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK),
                               "--tile-sites", "1", *flags], input=script, text=True,
                              capture_output=True, timeout=30)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "ordered-part-partitions-cli", "cli_invocations": CLI_CALLS,
                          "expected_cli_invocations": EXPECTED_CLI_CALLS}, sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def row(self, actual, tag):
        rows = self.rows(actual, tag)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root, domain, ordered=False):
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb"))
        trees = (carrier(), display(0, 0, donor=True), display(0, 0, donor=True, rotated=True)
                 if ordered else display(1, 1, donor=True))
        for path, tree in zip(paths, trees):
            path.write_bytes(encoded(tree, *domain))
        return paths

    def produce(self, command, paths, checkpoint=None, flags=(), donors=("s0", "s1"), selector=ANCHOR):
        saved = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return self.invoke(prefix(paths) + f'{command}(winner,carrier,{selector},{",".join(donors)});'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_score(winner);' + saved +
                           'rs_drop(winner);objects;', flags)

    def scientific(self, actual, command, domain, groups, width=1):
        bounded, cached, early = "bnb" in command, "cached" in command, command.endswith("early")
        values, selected, classes, _, prediction = oracle(domain, groups, bounded, early, width)
        total, ua = values[selected]
        coordinates, offset = [], 0
        for p, partition in enumerate(groups):
            for left, alternatives in enumerate(partition):
                coordinates += [(p, left, right, offset + left * len(alternatives) + right)
                                for right in range(len(alternatives))]
            offset += sum(map(len, partition))
        p, left, right, _ = coordinates[selected]
        row = self.row(actual, command + " winner ")
        wanted = dict(status="complete", scope="frozen_context_root_partition_products", total=str(total), ua=str(ua),
                      verified_total=str(total), verified_ua=str(ua), seed_total=str(values[0][0]), seed_ua=str(values[0][1]),
                      seed_verified="1", part_leaves="6", left_leaves="3", right_leaves="3", left_options="1", right_options="1",
                      partition_count=str(len(groups)), selected_partition=str(p), selected_partition_derivation=str(left * len(groups[p][0]) + right),
                      selected_derivation=str(selected), left_choice=str(left), right_choice=str(right), derivations=str(len(values)),
                      classes=str(len(classes)), sites=str(len(domain[0])), logical_leaves="8", identity_verifications="1",
                      materialized_nodes="15", prepared="1", optimal="1", materialized="1", verified="1", completed="1", published="1",
                      family_current_bytes="0", query_current_bytes="0", selected_identity=str(int(selected == 0)),
                      improved=str(int(total < values[0][0])), partition_branches=str(len(groups)))
        offset = 0
        for partition, choices in enumerate(groups):
            wanted.update({f"partition{partition}_left_leaves": "3", f"partition{partition}_right_leaves": "3",
                           f"partition{partition}_left_options": str(len(choices)),
                           f"partition{partition}_right_options": str(len(choices[0])),
                           f"partition{partition}_derivation_offset": str(offset),
                           f"partition{partition}_derivations": str(sum(map(len, choices)))})
            offset += sum(map(len, choices))
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        for key in ("candidates_scored", "covered_derivations", "pruned_prefixes"):
            self.assertEqual(int(row[key]), prediction[key])
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(values))
        for key in ("provisional_gains", "incumbents_verified", "temporary_restorations"):
            self.assertEqual(int(row[key]), prediction["gains"])
        searched_groups = groups[1:] if bounded and len(groups[0]) == len(groups[0][0]) == 1 else groups
        prefixes = sum(map(len, searched_groups))
        self.assertEqual((int(row["left_branches"]), int(row["bounds"])), (prefixes, prefixes if bounded else 0))
        if early:
            fields = ("bound_class_cells", "bound_tiles", "bound_checks", "bound_early_cuts",
                      "bound_skipped_classes", "bound_skipped_tiles", "bound_tail_lower_bound")
            self.assertEqual({key: int(row[key]) for key in fields}, {key: prediction[key] for key in fields})
            self.assertEqual(row["bound_early_cut_requested"], "1")
            self.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), prefixes * len(classes))
            self.assertEqual(int(row["bound_tiles"]) + int(row["bound_skipped_tiles"]), prefixes * ((len(classes) + width - 1) // width))
        if cached:
            right_options = sum(len(partition[0]) for partition in searched_groups)
            cache = dict(cache_requested=1, cache_prepared=1, right_cache_rows=len(classes),
                         right_cache_payload_bytes=32 * len(classes), right_cache_charge_bytes=16 + 32 * len(classes),
                         right_cache_partitions_prepared=len(searched_groups), right_topologies_prepared=right_options,
                         right_cache_options_completed=right_options, right_cache_response_updates=4 * len(classes) * right_options,
                         right_cache_node_class_cells=5 * len(classes) * right_options,
                         right_cache_tiles=right_options * ((len(classes) + width - 1) // width),
                         right_cache_lookups=4 * (prediction["bound_class_cells"] if early else prefixes * len(classes)))
            self.assertEqual({key: int(row[key]) for key in cache}, cache)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("selector_work", "family_work", "optimization_work")))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertEqual(row["incumbents_verified"], row["provisional_gains"])
        self.assertGreater(int(row["identity_work"]), 0)
        self.full_score(actual, "rs_score winner ", domain, (total, ua))
        return row, [tree for partition in groups for alternatives in partition for tree in alternatives][selected]

    def full_score(self, actual, tag, domain, value):
        row = self.row(actual, tag)
        classes = len(set(zip(domain[0], *domain[1])))
        payloads = set(domain[1])
        entries = sum(mask != 1 << "ACGT".index(domain[0][site]) for masks in payloads for site, mask in enumerate(masks))
        expected = dict(status="complete", completed="1", total=str(value[0]), ua=str(value[1]),
                        classes=str(classes), sites=str(len(domain[0])), logical_leaves="8", physical_leaves="8",
                        payloads=str(len(payloads)), observation_entries=str(entries))
        self.assertEqual({key: row[key] for key in expected}, expected)

    def checkpoint(self, actual, path, domain, tree):
        row = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(row[key] for key in ("completed", "verified", "published")), ("1",) * 3)
        reference, identity, masks, topology = wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(masks, {named(chr(97 + leaf)): values for leaf, values in enumerate(domain[1])})
        self.assertEqual(topology, named(tree))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        fresh = self.invoke(load(path, "fresh") + 'rs_score(fresh);rs_drop(fresh);objects;')
        self.retired(fresh)
        self.full_score(fresh, "rs_score fresh ", domain, score(tree, *domain))

    def test_complete_domain_all_modes_reverse_sources_owned_checkpoint_and_fresh_load(self):
        domain = data()
        values, selected, classes, bounds, expected = oracle(domain, partitions(), True, True)
        self.assertEqual(values, [(20, 2), (17, 2), (19, 2), (18, 2), (18, 2)])
        self.assertEqual((selected, len(classes), list(map(sum, bounds))), (1, 6, [20, 17, 18]))
        self.assertEqual((expected["candidates_scored"], expected["covered_derivations"], expected["bound_early_cuts"]), (3, 2, 1))
        # Cross-partition left/right splices overlap or omit named leaves.
        self.assertEqual(set("abd") & set("def"), {"d"})
        self.assertEqual(set("abc") & set("cef"), {"c"})
        with tempfile.TemporaryDirectory(prefix="ogi-part-partitions-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain)
            for reverse in (False, True):
                outputs = []
                for command in MODES:
                    path = root / f"{command}-{int(reverse)}.pb"
                    actual = self.produce(command, paths, path, donors=("s1", "s0") if reverse else ("s0", "s1"))
                    self.retired(actual)
                    _, tree = self.scientific(actual, command, domain, partitions(reverse=reverse))
                    self.checkpoint(actual, path, domain, tree)
                    outputs.append(path.read_bytes())
                self.assertEqual(outputs, [outputs[0]] * 4)
            for width in (4, 6):
                actual = self.produce(MODES[-1], paths, flags=("--tile-sites", str(width), "--storage", "cdra", "--workers", "4"), selector="6")
                self.retired(actual); row, _ = self.scientific(actual, MODES[-1], domain, partitions(), width)
                if width == 6:
                    self.assertEqual(tuple(row[key] for key in ("bound_checks", "bound_early_cuts", "bound_skipped_classes", "bound_skipped_tiles")), ("0",) * 4)

    def test_dedup_inside_partition_ordered_child_members_and_total_ties(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-partition-order-") as temporary:
            root = Path(temporary); domain = data(); paths = self.inputs(root, domain)
            for command in MODES:
                actual = self.produce(command, paths, donors=("s0", "s0"))
                self.retired(actual); self.scientific(actual, command, domain, partitions(duplicate=True))
            paths = self.inputs(root, domain, ordered=True)
            for command in MODES:
                actual = self.produce(command, paths)
                self.retired(actual); self.scientific(actual, command, domain, partitions(ordered=True))
            tie = "A", tuple((mask,) for mask in (1, 1, 1, 2, 1, 2, 2, 3))
            values, selected, _, _, _ = oracle(tie, partitions())
            self.assertEqual((values, selected), ([(3, 1), (3, 0), (3, 0), (3, 0), (3, 1)], 0))
            paths = self.inputs(root, tie)
            for command in MODES:
                actual = self.produce(command, paths)
                self.retired(actual); self.scientific(actual, command, tie, partitions())
            zero = "ACG", ((15, 15, 15),) * 8
            paths = self.inputs(root, zero)
            actual = self.produce(MODES[-1], paths)
            self.retired(actual); self.scientific(actual, MODES[-1], zero, partitions())

    def denied(self, actual, committed, forbidden, tags=()):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertFalse(forbidden.exists())
        for tag in tags:
            self.assertEqual(self.rows(actual, tag), [])

    def test_all_sources_validate_before_search_and_exact_cumulative_resource_fences(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-part-partition-fail-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain); forbidden = root / "suffix-must-not-run.pb"
            actual = self.produce(MODES[-1], paths)
            self.retired(actual); baseline, _ = self.scientific(actual, MODES[-1], domain, partitions())
            exact = self.produce(MODES[-1], paths, flags=("--max-node-site-work", baseline["work"]))
            self.retired(exact); same, _ = self.scientific(exact, MODES[-1], domain, partitions())
            self.assertEqual(same["work"], baseline["work"])
            for flags in (("--max-node-site-work", str(int(baseline["work"]) - 1)), ("--controller-bytes", "64"),
                          ("--score-bytes", "64"), ("--aggregate-bytes", str(int(baseline["reserved_bytes"]) - 1))):
                actual = self.invoke(prefix(paths) + f'{MODES[-1]}(winner,carrier,{ANCHOR},s0,s1);rs_checkpoint(carrier,"{forbidden}");', flags)
                self.denied(actual, 9, forbidden, (MODES[-1] + " winner ",))
            changed = [list(row) for row in domain[1]]; changed[7][7] = 4
            mismatched = (domain[0], tuple(map(tuple, changed)))
            def swapped(part):
                return {"b": "g", "g": "b"}.get(part, part) if isinstance(part, str) else tuple(map(swapped, part))
            variants = [encoded(display(1, 1, donor=True), *mismatched),
                        encoded(display(1, 1, donor=True), "C" + domain[0][1:], domain[1]),
                        encoded(swapped(display(1, 1, donor=True)), *domain),
                        encoded(display(1, 1, donor=True), *domain).replace(b"h-full-original-profile-name", b"z-full-original-profile-name"),
                        encoded(display(1, 1, donor=True), *domain).replace(b"synthetic-rs-stage1", b"synthetic-rs-stage2")]
            bad = root / "unselected-bad-source.pb"
            for content in variants:
                bad.write_bytes(content)
                actual = self.invoke(prefix((paths[0], paths[1], bad)) +
                                     f'{MODES[-1]}(winner,carrier,{ANCHOR},s0,s1);rs_checkpoint(carrier,"{forbidden}");')
                self.denied(actual, 9, forbidden, (MODES[-1] + " winner ",))
            # The compatible first donor already supplies the winning17 tree;
            # the second, losing donor must still validate in every mode.
            bad.write_bytes(variants[0])
            for command in MODES[:-1]:
                actual = self.invoke(prefix((paths[0], paths[1], bad)) +
                                     f'{command}(winner,carrier,{ANCHOR},s0,s1);rs_checkpoint(carrier,"{forbidden}");')
                self.denied(actual, 9, forbidden, (command + " winner ",))

    def test_strict_three_donor_display_and_saved_format_one_bank_stay_strict(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-part-partition-strict-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain); forbidden = root / "strict-suffix.pb"
            for command in (mode + "3" for mode in MODES):
                actual = self.invoke(prefix(paths) + f'{command}(winner,carrier,{ANCHOR},s0,s1,s0);'
                                     'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_score(winner);rs_drop(winner);objects;')
                self.retired(actual)
                row = self.row(actual, command + " winner ")
                wanted = dict(sources_checked="3", pinned_sources="3", partition_count="2", derivations="5", selected_partition="1",
                              selected_derivation="1", total="17", ua="2", verified_total="17", verified_ua="2",
                              completed="1", verified="1", published="1", family_current_bytes="0", query_current_bytes="0")
                self.assertEqual({key: row[key] for key in wanted}, wanted)
                _, _, _, _, expected = oracle(domain, partitions(), "bnb" in command, command.endswith("early3"))
                for key in ("candidates_scored", "covered_derivations", "pruned_prefixes"):
                    self.assertEqual(int(row[key]), expected[key])
                self.full_score(actual, "rs_score winner ", domain, (17, 2))
            actual = self.invoke(prefix(paths) + f'rs_part_display(winner,carrier,{ANCHOR},s0,s1,0,0);rs_checkpoint(carrier,"{forbidden}");')
            self.denied(actual, 9, forbidden, ("rs_part_display winner ",))
            setup = prefix(paths) + f'rs_part_bank_begin(bank,carrier,{ANCHOR});'
            actual = self.invoke(setup + f'rs_part_bank_add(bank,s0);rs_checkpoint(carrier,"{forbidden}");')
            self.denied(actual, 10, forbidden, ("rs_part_bank_add bank ",))
            saved = root / "strict-v1.bank"
            actual = self.invoke(setup + f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);'
                                 'rs_drop(carrier);rs_drop(s0);rs_drop(s1);objects;')
            self.retired(actual)
            header, members, frames, _, _ = wire_bank(saved)
            self.assertEqual((header[0], header[2], header[3], len(frames)), (1, 1, 0, 1))
            self.assertEqual(members, tuple(tuple(named(chr(97 + leaf)) for leaf in group)
                                            for group in (range(6), range(3), range(3, 6))))
            script = f'rs_part_bank_restore(restored,"{saved}");' + load(paths[1], "donor")
            actual = self.invoke(script + f'rs_part_bank_add(restored,donor);rs_checkpoint(donor,"{forbidden}");')
            self.denied(actual, 4, forbidden, ("rs_part_bank_add restored ",))
            restored = self.row(actual, "rs_part_bank_restore restored ")
            self.assertEqual((restored["format"], restored["bank_version"], restored["donor_count"]), ("larch3_part_bank_v1", "1", "0"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
