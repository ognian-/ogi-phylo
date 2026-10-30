#!/usr/bin/env python3
"""Three donors retain four exact ordered products and one frozen scaffold."""
import argparse
from itertools import permutations
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import test_larch3_rs_part_partitions_cli as old

MODES = tuple(mode + "3" for mode in old.MODES)
ORDERS = tuple(permutations((1, 2, 3)))
CLI_CALLS = 0
CALL_MATRIX = {
    "four_partitions_six_orders_four_modes_owned_and_fresh": 48,
    "early_uneven_and_exact_class_tiles": 2,
    "five_displays_duplicate_third_donor_owned_and_fresh": 8,
    "first_total_tie_retains_original_ua": 4,
    "all_source_complete_compatibility": 36,
    "exact_work_and_resource_withdrawal": 6,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


def comb(leaves):
    result = leaves[0]
    for leaf in leaves[1:]:
        result = result, leaf
    return result


def display(partition, donor=False):
    pair = "a", chr(ord("b") + partition)
    rest = tuple(leaf for leaf in "abcdef" if leaf not in pair)
    anchor = pair, comb(rest)
    return (anchor, ("g", "h")) if donor else ((anchor, "g"), "h")


def groups(order=(1, 2, 3)):
    return tuple(((display(partition),),) for partition in (0, *order))


def prefix(paths):
    return "".join(old.load(path, name) for name, path in zip(("carrier", "s0", "s1", "s2"), paths))


class RsPartFourPartitionsCli(unittest.TestCase):
    # Reuse only immutable helper methods, never the historical test methods.
    rows = staticmethod(old.RsPartPartitionsCli.rows)
    row = old.RsPartPartitionsCli.row
    retired = old.RsPartPartitionsCli.retired
    full_score = old.RsPartPartitionsCli.full_score
    denied = old.RsPartPartitionsCli.denied

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-node-site-work", str(old.WORK),
                               "--tile-sites", "1", *flags], input=script, text=True,
                              capture_output=True, timeout=30)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "three-donor-four-partitions-cli", "cli_invocations": CLI_CALLS,
                          "expected_cli_invocations": EXPECTED_CLI_CALLS, "call_matrix": CALL_MATRIX}, sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    @staticmethod
    def inputs(root, domain):
        paths = tuple(root / f"source-{partition}.pb" for partition in range(4))
        for partition, path in enumerate(paths):
            path.write_bytes(old.encoded(display(partition, donor=partition != 0), *domain))
        return paths

    @staticmethod
    def five_inputs(root, domain):
        paths = tuple(root / name for name in ("five-carrier.pb", "five-s0.pb", "five-s1.pb", "five-duplicate.pb"))
        for path, tree in zip(paths, (old.carrier(), old.display(0, 0, donor=True),
                                      old.display(1, 1, donor=True), old.display(0, 0, donor=True))):
            path.write_bytes(old.encoded(tree, *domain))
        return paths

    def produce(self, command, paths, checkpoint=None, flags=(), order=(1, 2, 3), selector=old.ANCHOR):
        donor_names = tuple(f"s{source - 1}" for source in order)
        saved = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return self.invoke(prefix(paths) + f'{command}(winner,carrier,{selector},{",".join(donor_names)});'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_drop(s2);rs_score(winner);' + saved +
                           'rs_drop(winner);objects;', flags)

    def scientific(self, actual, command, domain, partitions, *, width=1, four=True):
        bounded, cached, early = "bnb" in command, "cached" in command, "early" in command
        values, selected, classes, _, expected = old.oracle(domain, partitions, bounded, early, width)
        coordinates = []
        for partition, choices in enumerate(partitions):
            for left, alternatives in enumerate(choices):
                coordinates += [(partition, left, right, left * len(alternatives) + right)
                                for right in range(len(alternatives))]
        selected_partition, left, right, local = coordinates[selected]
        total, ua = values[selected]
        row = self.row(actual, command + " winner ")
        left_leaves, right_leaves, right_nodes = (2, 4, 7) if four else (3, 3, 5)
        wanted = dict(status="complete", scope="frozen_context_root_partition_products", total=str(total), ua=str(ua),
                      verified_total=str(total), verified_ua=str(ua), seed_total=str(values[0][0]), seed_ua=str(values[0][1]),
                      seed_verified="1", sources_checked="3", part_leaves="6", left_leaves=str(left_leaves),
                      right_leaves=str(right_leaves), left_options="1", right_options="1", partition_count=str(len(partitions)),
                      selected_partition=str(selected_partition), selected_partition_derivation=str(local), selected_derivation=str(selected),
                      left_choice=str(left), right_choice=str(right), derivations=str(len(values)), classes=str(len(classes)),
                      sites=str(len(domain[0])), logical_leaves="8", identity_verifications="1", materialized_nodes="15",
                      prepared="1", optimal="1", materialized="1", verified="1", completed="1", published="1",
                      family_current_bytes="0", query_current_bytes="0", selected_identity=str(int(selected == 0)),
                      improved=str(int(total < values[0][0])), partition_branches=str(len(partitions)))
        offset = 0
        for partition, choices in enumerate(partitions):
            wanted.update({f"partition{partition}_left_leaves": str(left_leaves),
                           f"partition{partition}_right_leaves": str(right_leaves),
                           f"partition{partition}_left_options": str(len(choices)),
                           f"partition{partition}_right_options": str(len(choices[0])),
                           f"partition{partition}_derivation_offset": str(offset),
                           f"partition{partition}_derivations": str(sum(map(len, choices)))})
            offset += sum(map(len, choices))
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        for key in ("candidates_scored", "covered_derivations", "pruned_prefixes"):
            self.assertEqual(int(row[key]), expected[key])
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(values))
        for key in ("incumbents_verified", "provisional_gains", "temporary_restorations"):
            self.assertEqual(int(row[key]), expected["gains"])
        searched_partitions = partitions[1:] if bounded and len(partitions[0]) == len(partitions[0][0]) == 1 else partitions
        branches = sum(map(len, searched_partitions))
        self.assertEqual((int(row["left_branches"]), int(row["bounds"])), (branches, branches if bounded else 0))
        if early:
            fields = ("bound_class_cells", "bound_tiles", "bound_checks", "bound_early_cuts",
                      "bound_skipped_classes", "bound_skipped_tiles", "bound_tail_lower_bound")
            self.assertEqual({key: int(row[key]) for key in fields}, {key: expected[key] for key in fields})
            self.assertEqual(row["bound_early_cut_requested"], "1")
            self.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), branches * len(classes))
            self.assertEqual(int(row["bound_tiles"]) + int(row["bound_skipped_tiles"]), branches * ((len(classes) + width - 1) // width))
        if cached:
            right_options = sum(len(choices[0]) for choices in searched_partitions)
            cache = dict(cache_requested=1, cache_prepared=1, right_cache_rows=len(classes),
                         right_cache_payload_bytes=32 * len(classes), right_cache_charge_bytes=16 + 32 * len(classes),
                         right_cache_partitions_prepared=len(searched_partitions), right_topologies_prepared=right_options,
                         right_cache_options_completed=right_options, right_cache_response_updates=4 * len(classes) * right_options,
                         right_cache_node_class_cells=right_nodes * len(classes) * right_options,
                         right_cache_tiles=right_options * ((len(classes) + width - 1) // width),
                         right_cache_lookups=4 * (expected["bound_class_cells"] if early else branches * len(classes)))
            self.assertEqual({key: int(row[key]) for key in cache}, cache)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("selector_work", "family_work", "optimization_work")))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertGreater(int(row["identity_work"]), 0)
        self.assertEqual(row["incumbents_verified"], row["provisional_gains"])
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "plateau", "converged", "contextual_ua")))
        self.full_score(actual, "rs_score winner ", domain, (total, ua))
        flattened = [tree for choices in partitions for alternatives in choices for tree in alternatives]
        return row, flattened[selected]

    def checkpoint(self, actual, path, domain, tree):
        row = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(row[key] for key in ("completed", "verified", "published")), ("1",) * 3)
        reference, identity, masks, topology = old.wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(masks, {old.named(chr(97 + leaf)): values for leaf, values in enumerate(domain[1])})
        self.assertEqual(topology, old.named(tree))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        fresh = self.invoke(old.load(path, "fresh") + 'rs_score(fresh);rs_drop(fresh);objects;')
        self.retired(fresh)
        self.full_score(fresh, "rs_score fresh ", domain, old.score(tree, *domain))

    def test_four_distinct_ordered_partitions_all_six_orders_modes_and_owned_reloads(self):
        domain = old.data()
        self.assertEqual(len(set(zip(domain[0], *domain[1]))), 6)
        self.assertEqual({frozenset(("a", chr(98 + p))) for p in range(4)},
                         {frozenset(pair) for pair in ("ab", "ac", "ad", "ae")})
        with tempfile.TemporaryDirectory(prefix="ogi-four-partitions-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain)
            for order in ORDERS:
                output_bytes = []
                for command in MODES:
                    path = root / f'{command}-{"".join(map(str, order))}.pb'
                    actual = self.produce(command, paths, path, order=order)
                    self.retired(actual)
                    _, tree = self.scientific(actual, command, domain, groups(order))
                    self.checkpoint(actual, path, domain, tree)
                    output_bytes.append(path.read_bytes())
                self.assertEqual(output_bytes, [output_bytes[0]] * 4)
            for width in (4, 6):
                actual = self.produce(MODES[-1], paths, flags=("--tile-sites", str(width), "--storage", "cdra", "--workers", "4"), selector="6")
                self.retired(actual)
                row, _ = self.scientific(actual, MODES[-1], domain, groups(), width=width)
                if width == 6:
                    self.assertEqual(tuple(row[key] for key in ("bound_checks", "bound_early_cuts", "bound_skipped_classes", "bound_skipped_tiles")), ("0",) * 4)

    def test_duplicate_third_donor_preserves_five_displays_and_first_total_tie(self):
        with tempfile.TemporaryDirectory(prefix="ogi-four-partitions-dedup-") as temporary:
            root = Path(temporary); domain = old.data(); paths = self.five_inputs(root, domain)
            # This held oracle belongs to the existing literal display domain.
            values, selected, _, _, _ = old.oracle(domain, old.partitions())
            self.assertEqual((values, selected), ([(20, 2), (17, 2), (19, 2), (18, 2), (18, 2)], 1))
            for command in MODES:
                path = root / (command + "-duplicate-third.pb")
                actual = self.produce(command, paths, path)
                self.retired(actual)
                _, tree = self.scientific(actual, command, domain, old.partitions(), four=False)
                self.checkpoint(actual, path, domain, tree)
            tie = "A", tuple((mask,) for mask in (1, 1, 1, 2, 1, 2, 2, 3))
            paths = self.five_inputs(root, tie)
            values, selected, _, _, _ = old.oracle(tie, old.partitions())
            self.assertEqual((values, selected), ([(3, 1), (3, 0), (3, 0), (3, 0), (3, 1)], 0))
            for command in MODES:
                actual = self.produce(command, paths)
                self.retired(actual)
                row, _ = self.scientific(actual, command, tie, old.partitions(), four=False)
                self.assertEqual((row["selected_identity"], row["improved"], row["ua"]), ("1", "0", "1"))

    def test_every_source_full_domain_and_identity_validate_before_any_result(self):
        domain = old.data()
        with tempfile.TemporaryDirectory(prefix="ogi-four-partitions-compat-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain); bad = root / "bad-source.pb"
            forbidden = root / "compat-suffix-must-not-run.pb"
            changed = [list(row) for row in domain[1]]; changed[0][-1] = 4
            inside = domain[0], tuple(map(tuple, changed))
            for position in range(1, 4):
                bad.write_bytes(old.encoded(display(position, donor=True), *inside))
                inputs = tuple(bad if i == position else path for i, path in enumerate(paths))
                for command in MODES:
                    actual = self.invoke(prefix(inputs) + f'{command}(winner,carrier,{old.ANCHOR},s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");')
                    self.denied(actual, 12, forbidden, (command + " winner ",))
            changed = [list(row) for row in domain[1]]; changed[7][-1] = 4
            outside = domain[0], tuple(map(tuple, changed))
            def swapped(part):
                return {"b": "g", "g": "b"}.get(part, part) if isinstance(part, str) else tuple(map(swapped, part))
            tree = display(3, donor=True)
            variants = [old.encoded(swapped(tree), *domain), old.encoded(tree, *outside),
                        old.encoded(tree, "C" + domain[0][1:], domain[1]),
                        old.encoded(tree, *domain).replace(b"synthetic-rs-stage1", b"synthetic-rs-stage2"),
                        old.encoded(tree, *domain).replace(b"h-full-original-profile-name", b"z-full-original-profile-name")]
            for content in variants:
                bad.write_bytes(content)
                for command in MODES:
                    actual = self.invoke(prefix((*paths[:3], bad)) + f'{command}(winner,carrier,{old.ANCHOR},s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");')
                    self.denied(actual, 12, forbidden, (command + " winner ",))
            # The held five-display case already has its17 winner in s0.
            # An otherwise duplicate third source still must validate its
            # complete outside observation row before publication.
            five_paths = self.five_inputs(root, domain)
            bad.write_bytes(old.encoded(old.display(0, 0, donor=True), *outside))
            for command in MODES:
                actual = self.invoke(prefix((*five_paths[:3], bad)) + f'{command}(winner,carrier,{old.ANCHOR},s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");')
                self.denied(actual, 12, forbidden, (command + " winner ",))

    def test_exact_cumulative_work_and_resource_limits_withdraw_suffix(self):
        domain = old.data()
        with tempfile.TemporaryDirectory(prefix="ogi-four-partitions-resources-") as temporary:
            root = Path(temporary); paths = self.inputs(root, domain); forbidden = root / "resource-suffix-must-not-run.pb"
            actual = self.produce(MODES[-1], paths)
            self.retired(actual); baseline, _ = self.scientific(actual, MODES[-1], domain, groups())
            exact = self.produce(MODES[-1], paths, flags=("--max-node-site-work", baseline["work"]))
            self.retired(exact); same, _ = self.scientific(exact, MODES[-1], domain, groups())
            self.assertEqual(same["work"], baseline["work"])
            prepared = [self.row(actual, "rs_fold_input " + name + " ") for name in ("carrier", "s0", "s1", "s2")]
            self.assertGreater(int(baseline["work"]) - 1, max(int(row["prepare_work"]) for row in prepared))
            self.assertGreater(int(baseline["reserved_bytes"]) - 1, max(int(row["reserved_bytes"]) for row in prepared))
            for flags in (("--max-node-site-work", str(int(baseline["work"]) - 1)), ("--controller-bytes", "64"),
                          ("--score-bytes", "64"), ("--aggregate-bytes", str(int(baseline["reserved_bytes"]) - 1))):
                actual = self.invoke(prefix(paths) + f'{MODES[-1]}(winner,carrier,{old.ANCHOR},s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");', flags)
                self.denied(actual, 12, forbidden, (MODES[-1] + " winner ",))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
