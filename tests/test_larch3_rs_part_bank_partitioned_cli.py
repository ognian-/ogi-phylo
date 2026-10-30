#!/usr/bin/env python3
"""Explicit resident partition banks: exact prefixes, ownership and strict v1."""
import argparse
from itertools import permutations
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_partitioned_oracle as literal

old = literal.old
MODES = literal.MODES
CLI_CALLS = 0
CALL_MATRIX = {
    "four_partitions_all_orders_prefixes_owned_and_fresh": 30,
    "five_displays_both_contributor_orders_owned_and_fresh": 10,
    "first_total_tie_keeps_original_ua_owned_and_fresh": 5,
    "explicit_mode_syntax_negatives": 8,
    "partition_checkpoint_version_two_or_foreign_no_replace": 6,
    "every_source_full_domain_compatibility": 5,
    "strict_default_and_format_one_stay_strict": 3,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class RsPartBankPartitionedCli(unittest.TestCase):
    rows = staticmethod(old.RsPartPartitionsCli.rows)
    row = old.RsPartPartitionsCli.row
    full_score = old.RsPartPartitionsCli.full_score

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS,
                               "--max-node-site-work", str(old.WORK), "--tile-sites", "1", *flags],
                              input=script, text=True, capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="resident-partition-bank-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX),
                         sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def retired(self, actual):
        self.success(actual)
        final = self.rows(actual, "objects ")[-1]
        self.assertEqual(tuple(final[key] for key in
                               ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes")),
                         ("0",) * 5)

    def denied(self, actual, forbidden=None, diagnostic=None):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertTrue(actual.stderr)
        for word in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
            self.assertNotIn(word, actual.stderr)
        if diagnostic is not None:
            self.assertIn(diagnostic, actual.stderr)
        if forbidden is not None:
            self.assertFalse(forbidden.exists())
            self.assertEqual(list(forbidden.parent.glob(forbidden.name + ".tmp.*")), [])

    @staticmethod
    def inputs(root, domain, trees):
        paths = tuple(root / f"source-{i}.pb" for i in range(len(trees)))
        for path, tree in zip(paths, trees):
            path.write_bytes(old.encoded(tree, *domain))
        return paths

    def bank_fields(self, row, domain, declared, version, donors, mode="partitioned"):
        groups, rows = declared["groups"], declared["rows"]
        seed = old.score(groups[0][0][0], *domain)
        wanted = dict(topology_mode=mode, bank_version=str(version), donor_count=str(donors),
                      partition_count=str(len(rows)), part_leaves="6", derivations=str(declared["derivations"]),
                      logical_leaves="8", sites=str(len(domain[0])),
                      classes=str(len(set(zip(domain[0], *domain[1])))),
                      seed_total=str(seed[0]), seed_ua=str(seed[1]), prepared="1")
        for key in ("left_leaves", "right_leaves", "left_options", "right_options"):
            wanted[key] = str(rows[0][key])
        for p, part in enumerate(rows):
            wanted.update({f"partition{p}_{key}": str(value) for key, value in part.items()})
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertGreater(int(row["bank_generation"]), 0)
        self.assertGreater(int(row["owned_bytes"]), 0)
        self.assertLessEqual(int(row["controller_current_bytes"]), int(row["controller_peak_bytes"]))
        self.assertLessEqual(int(row["controller_peak_bytes"]), int(row["controller_limit_bytes"]))
        return row

    def scientific(self, row, command, domain, declared, version, donors, mode="partitioned"):
        self.bank_fields(row, domain, declared, version, donors, mode)
        expected = literal.prediction(domain, declared, command)
        total, ua = expected["values"][expected["selected"]]
        p, left, right, local = expected["coordinate"]
        searched = expected["searched"]
        branches = sum(part["left_options"] for part in searched)
        wanted = dict(status="complete", total=str(total), ua=str(ua),
                      verified_total=str(total), verified_ua=str(ua),
                      selected_derivation=str(expected["selected"]), selected_partition=str(p),
                      selected_partition_derivation=str(local), left_choice=str(left), right_choice=str(right),
                      partition_branches=str(len(declared["rows"])), left_branches=str(branches),
                      bounds=str(branches if expected["bounded"] else 0),
                      selected_identity=str(int(expected["selected"] == 0)),
                      improved=str(int(total < expected["values"][0][0])),
                      identity_verifications="1", seed_verified="1", verification_nodes="15",
                      verification_classes=str(len(expected["classes"])), verification_completed="1",
                      prepared="1", optimal="1", materialized="1", verified="1", completed="1",
                      published="1", family_prepared="1", query_current_bytes="0")
        for key in ("candidates_scored", "covered_derivations", "pruned_prefixes"):
            wanted[key] = str(expected["counts"][key])
        for key in ("incumbents_verified", "provisional_gains", "temporary_restorations"):
            wanted[key] = str(expected["counts"]["gains"])
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), declared["derivations"])
        self.assertEqual(int(row["work"]), int(row["optimization_work"]))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertGreater(int(row["identity_work"]), 0)
        self.assertGreater(int(row["final_work"]), 0)
        if expected["counts"]["gains"]:
            self.assertGreater(int(row["incumbent_work"]), 0)
            self.assertGreater(int(row["incumbent_score_work"]), 0)
        count = len(expected["classes"])
        right_options = sum(part["right_options"] for part in searched) if expected["cached"] else 0
        cache_parts = len(searched) if expected["cached"] else 0
        cache = dict(cache_requested=int(expected["cached"]), cache_prepared=int(right_options != 0),
                     right_cache_partitions_prepared=cache_parts, right_topologies_prepared=right_options,
                     right_cache_options_completed=right_options,
                     right_cache_rows=count if right_options else 0,
                     right_cache_payload_bytes=32 * count if right_options else 0,
                     right_cache_charge_bytes=16 + 32 * count if right_options else 0,
                     right_cache_response_updates=4 * count * right_options,
                     right_cache_tiles=count * right_options)
        if expected["cached"]:
            cache["right_cache_node_class_cells"] = count * sum(
                part["right_options"] * (2 * part["right_leaves"] - 1) for part in searched)
            cache["right_cache_lookups"] = 4 * (expected["counts"]["bound_class_cells"]
                                               if expected["early"] else branches * count)
        else:
            cache.update(right_cache_node_class_cells=0, right_cache_lookups=0)
        self.assertEqual({key: int(row[key]) for key in cache}, cache)
        if expected["early"]:
            fields = ("bound_class_cells", "bound_tiles", "bound_checks", "bound_early_cuts",
                      "bound_skipped_classes", "bound_skipped_tiles", "bound_tail_lower_bound")
            self.assertEqual({key: int(row[key]) for key in fields},
                             {key: expected["counts"][key] for key in fields})
        return expected["trees"][expected["selected"]], (total, ua)

    def checkpoint_and_fresh(self, actual, path, name, tree, domain, value):
        checkpoint = self.row(actual, "rs_checkpoint " + name + " ")
        self.assertEqual(tuple(checkpoint[k] for k in ("completed", "verified", "published")), ("1",) * 3)
        reference, identity, masks, topology = old.wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(masks, {old.named(chr(97 + leaf)): column for leaf, column in enumerate(domain[1])})
        self.assertEqual(topology, old.named(tree))
        self.assertEqual(int(checkpoint["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        fresh = self.invoke(old.load(path, "fresh") + "rs_score(fresh);rs_drop(fresh);objects;")
        self.retired(fresh)
        self.full_score(fresh, "rs_score fresh ", domain, value)

    def sequential(self, root, domain, trees, order, label):
        paths = self.inputs(root, domain, trees)
        # Every source wrapper is dropped immediately after its bank operation.
        script = old.load(paths[0], "carrier") + f"rs_part_bank_begin(bank,carrier,{old.ANCHOR},partitioned);rs_drop(carrier);"
        retained = [trees[0]]
        stages = [(literal.family(retained), 1, 0)]
        version, donors = 1, 0
        for source in (*order, order[0]):
            previous = stages[-1][0]
            retained.append(trees[source])
            current = literal.family(retained)
            if current["derivations"] > previous["derivations"]:
                version += 1
                donors += 1
            stages.append((current, version, donors))
        # Interleave each add with all four complete equivalent-domain modes.
        final_paths = tuple(root / f"{label}-final-{mode}.pb" for mode in range(4))
        for stage, (declared, version, donors) in enumerate(stages):
            if stage:
                source = (*order, order[0])[stage - 1]
                script += old.load(paths[source], "donor") + "rs_part_bank_add(bank,donor);rs_drop(donor);"
            script += "rs_part_bank_stats(bank);objects;"
            for mode, command in enumerate(MODES):
                name = f"s{stage}m{mode}" if stage + 1 < len(stages) else f"final{mode}"
                script += f"{command}({name},bank);"
                if stage + 1 < len(stages):
                    script += f"rs_score({name});rs_drop({name});"
        script += "rs_part_bank_retire(bank);objects;"
        for mode, path in enumerate(final_paths):
            script += f'rs_score(final{mode});rs_checkpoint(final{mode},"{path}");rs_drop(final{mode});'
        actual = self.invoke(script + "objects;")
        self.retired(actual)
        stats = self.rows(actual, "rs_part_bank_stats bank ")
        self.assertEqual(len(stats), len(stages))
        for stage, (declared, version, donors) in enumerate(stages):
            self.bank_fields(stats[stage], domain, declared, version, donors)
            for mode, command in enumerate(MODES):
                name = f"s{stage}m{mode}" if stage + 1 < len(stages) else f"final{mode}"
                tree, value = self.scientific(self.row(actual, command + " " + name + " "),
                                              command, domain, declared, version, donors)
                self.full_score(actual, "rs_score " + name + " ", domain, value)
                if stage + 1 == len(stages):
                    self.checkpoint_and_fresh(actual, final_paths[mode], name, tree, domain, value)
        adds = self.rows(actual, "rs_part_bank_add bank ")
        self.assertEqual(len(adds), len(stages) - 1)
        for index, row in enumerate(adds, 1):
            self.bank_fields(row, domain, *stages[index])
            self.assertEqual((int(row["changed"]), int(row["before_version"])),
                             (int(stages[index][1] != stages[index - 1][1]), stages[index - 1][1]))
            self.assertEqual(row["query_current_bytes"], "0")
        inventories = self.rows(actual, "objects ")
        for row in inventories[:len(stages)]:
            self.assertEqual((row["graphs"], row["folds"], row["has_part_bank"]), ("0", "0", "1"))
        self.assertEqual((inventories[-2]["graphs"], inventories[-2]["folds"], inventories[-2]["has_part_bank"]),
                         ("0", "4", "0"))
        self.assertEqual([path.read_bytes() for path in final_paths], [final_paths[0].read_bytes()] * 4)

    def test_four_groups_all_orders_sequential_prefixes_and_owned_reloads(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-partitioned-four-") as temporary:
            root = Path(temporary)
            for index, order in enumerate(permutations((1, 2, 3))):
                self.sequential(root, old.data(), literal.four_sources(), order, f"order{index}")

    def test_existing_group_growth_both_option_orders_and_duplicates(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-partitioned-five-") as temporary:
            root = Path(temporary)
            for index, order in enumerate(((1, 2, 1), (2, 1, 2))):
                self.sequential(root, old.data(), literal.five_sources(), order, f"five{index}")

    def test_first_total_tie_keeps_original_ua(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-partitioned-tie-") as temporary:
            self.sequential(Path(temporary), literal.tie_data(), literal.five_sources(), (1, 2, 1), "tie")

    def test_explicit_policy_syntax_negatives(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-partitioned-syntax-") as temporary:
            root = Path(temporary); paths = self.inputs(root, old.data(), literal.four_sources())
            invalid = ("strict", '"partitioned"', "0", "policy", "PARTITIONED",
                       "partitioned,partitioned", "", "partitioned+0")
            for index, argument in enumerate(invalid):
                forbidden = root / f"syntax-{index}.pb"
                source = "const policy=1;" + old.load(paths[0], "carrier")
                source += f'rs_part_bank_begin(bank,carrier,{old.ANCHOR},{argument});rs_checkpoint(carrier,"{forbidden}");'
                actual = self.invoke(source)
                self.denied(actual, forbidden)
                self.assertEqual(self.rows(actual, "rs_part_bank_begin bank "), [])

    def test_partitioned_checkpoint_version_two_or_foreign_no_replace(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-partitioned-unsaved-") as temporary:
            root = Path(temporary); paths = self.inputs(root, old.data(), literal.four_sources())
            for donors in (0, 1, 3):
                for foreign in (False, True):
                    path = root / f"partitioned-{donors}-{int(foreign)}.bank"
                    if foreign:
                        path.write_bytes(b"foreign-caller-file")
                    before = path.read_bytes() if foreign else None
                    script = old.load(paths[0], "carrier") + f"rs_part_bank_begin(bank,carrier,{old.ANCHOR},partitioned);rs_drop(carrier);"
                    for source in range(1, donors + 1):
                        script += old.load(paths[source], "donor") + "rs_part_bank_add(bank,donor);rs_drop(donor);"
                    script += f'rs_part_bank_stats(bank);objects;rs_part_bank_checkpoint(bank,"{path}");'
                    actual = self.invoke(script)
                    if foreign:
                        self.denied(actual)
                        self.assertEqual(self.rows(actual, "rs_part_bank_checkpoint bank "), [])
                        self.assertEqual(path.read_bytes(), before)
                    else:
                        self.success(actual)
                        checkpoint = self.row(actual, "rs_part_bank_checkpoint bank ")
                        self.assertEqual(tuple(checkpoint[key] for key in
                                               ("status", "format", "topology_mode", "between_operations",
                                                "completed", "published", "temporary_created", "temporary_cleaned")),
                                         ("complete", "larch3_part_bank_v2", "partitioned", "1", "1", "1", "1", "1"))
                        self.assertEqual(tuple(checkpoint[key] for key in
                                               ("query_current_bytes", "writer_current_bytes",
                                                "reload_graph_current_bytes", "reload_fold_current_bytes")), ("0",) * 4)
                        self.assertEqual(int(checkpoint["wire_bytes"]), path.stat().st_size)
                        self.assertGreater(int(checkpoint["work"]), 0)
                        from rs_part_bank_v2_oracle import verify_saved
                        verify_saved(self, path, old.data(), literal.four_sources()[:donors + 1])
                    self.assertEqual(list(root.glob(path.name + ".tmp.*")), [])
                    row = self.row(actual, "objects ")
                    self.assertEqual((row["graphs"], row["folds"], row["has_part_bank"]), ("0", "0", "1"))
                    declared = literal.family(literal.four_sources()[:donors + 1])
                    self.bank_fields(self.row(actual, "rs_part_bank_stats bank "), old.data(), declared, donors + 1, donors)
                    if not foreign:
                        self.bank_fields(self.row(actual, "rs_part_bank_checkpoint bank "),
                                         old.data(), declared, donors + 1, donors)

    def test_every_source_preserves_complete_observation_and_member_domain(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-partitioned-invalid-") as temporary:
            root = Path(temporary); domain = old.data(); trees = literal.four_sources()
            paths = self.inputs(root, domain, trees)
            changed = [list(row) for row in domain[1]]; changed[7][7] = 4
            def swap(tree):
                return {"b": "g", "g": "b"}.get(tree, tree) if isinstance(tree, str) else tuple(swap(x) for x in tree)
            variants = (old.encoded(trees[2], domain[0], tuple(map(tuple, changed))),
                        old.encoded(trees[2], "C" + domain[0][1:], domain[1]),
                        old.encoded(swap(trees[2]), *domain),
                        old.encoded(trees[2], *domain).replace(b"h-full-original-profile-name", b"z-full-original-profile-name"),
                        old.encoded(trees[2], *domain).replace(b"synthetic-rs-stage1", b"synthetic-rs-stage2"))
            bad = root / "bad.pb"
            for index, content in enumerate(variants):
                bad.write_bytes(content); forbidden = root / f"invalid-{index}.pb"
                script = old.load(paths[0], "carrier") + f"rs_part_bank_begin(bank,carrier,{old.ANCHOR},partitioned);rs_drop(carrier);"
                script += old.load(paths[1], "donor") + "rs_part_bank_add(bank,donor);rs_drop(donor);"
                script += old.load(bad, "bad") + f'rs_part_bank_add(bank,bad);rs_part_bank_joint(winner,bank);rs_checkpoint(winner,"{forbidden}");'
                actual = self.invoke(script)
                self.denied(actual, forbidden)
                self.assertEqual(len(self.rows(actual, "rs_part_bank_add bank ")), 1)
                self.assertEqual(self.rows(actual, "rs_part_bank_joint winner "), [])

    def test_default_strict_mode_and_version_one_restore_keep_original_partition(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-partitioned-strict-") as temporary:
            root = Path(temporary); domain = old.data(); trees = literal.four_sources()
            paths = self.inputs(root, domain, trees); saved = root / "strict.bank"
            script = old.load(paths[0], "carrier") + f"rs_part_bank_begin(bank,carrier,{old.ANCHOR});rs_drop(carrier);rs_part_bank_stats(bank);"
            for mode, command in enumerate(MODES):
                script += f"{command}(strict{mode},bank);"
            script += f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);'
            for mode in range(4):
                script += f"rs_score(strict{mode});rs_drop(strict{mode});"
            actual = self.invoke(script + "objects;")
            self.retired(actual); declared = literal.family((trees[0],))
            self.bank_fields(self.row(actual, "rs_part_bank_stats bank "), domain, declared, 1, 0, "strict")
            for mode, command in enumerate(MODES):
                _, value = self.scientific(self.row(actual, command + f" strict{mode} "), command, domain, declared, 1, 0, "strict")
                self.full_score(actual, f"rs_score strict{mode} ", domain, value)
            header, members, frames, _, _ = old.wire_bank(saved)
            self.assertEqual((header[0], header[1], header[2], header[3], len(frames)), (1, 1, 1, 0, 1))
            self.assertEqual(members[0], tuple(old.named(x) for x in sorted(literal.ANCHOR_MEMBERS)))
            forbidden = root / "strict-forbidden.pb"
            fresh = self.invoke(f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_stats(bank);' +
                                old.load(paths[1], "donor") +
                                f'rs_part_bank_add(bank,donor);rs_checkpoint(donor,"{forbidden}");')
            self.denied(fresh, forbidden, "RS part donor ordered child clades differ")
            self.bank_fields(self.row(fresh, "rs_part_bank_stats bank "), domain, declared, 1, 0, "strict")
            default = self.invoke(old.load(paths[0], "carrier") + old.load(paths[1], "donor") +
                                  f'rs_part_bank_begin(bank,carrier,{old.ANCHOR});rs_part_bank_add(bank,donor);rs_checkpoint(carrier,"{forbidden}");')
            self.denied(default, forbidden, "RS part donor ordered child clades differ")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
