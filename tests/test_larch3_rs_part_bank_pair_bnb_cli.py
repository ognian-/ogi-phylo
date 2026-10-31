#!/usr/bin/env python3
import rs_part_bank_pair_cached_early_oracle as early
"""Conditioned uncached pair bounds, original ordinals and detached ownership."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_pair_bnb_oracle as oracle
import test_larch3_rs_part_bank_pair_cli as historical

literal, old = oracle.literal, oracle.literal.old
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {
    "matched_storage_modes_orders_and_reversed_carriers_owned_reloads": 24,
    "total_only_ties_and_owned_reloads": 6,
    "identity_sides_and_retained_only_owned_reloads": 9,
    "invalid_selectors_strict_second_partition_and_cached_arities": 8,
    "saved_product_work_and_byte_censors_with_recovery": 12,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class RsPartBankPairBnbCli(unittest.TestCase):
    rows = staticmethod(historical.RsPartBankPairCli.rows)
    row = historical.RsPartBankPairCli.row
    success = historical.RsPartBankPairCli.success
    retired = historical.RsPartBankPairCli.retired
    inputs = staticmethod(historical.RsPartBankPairCli.inputs)
    begin = staticmethod(historical.RsPartBankPairCli.begin)
    bank_fields = historical.RsPartBankPairCli.bank_fields
    full_score = historical.RsPartBankPairCli.full_score

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS,
                               "--max-search-leaves", "10", "--max-node-site-work", str(old.WORK),
                               "--tile-sites", "4", *flags], input=script, text=True,
                              capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="conditioned-bank-pair-bnb-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              observed_censor_stages=CENSOR_STAGES), sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def denied(self, actual, forbidden, label=None, restored=False):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertTrue(actual.stderr)
        for word in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
            self.assertNotIn(word, actual.stderr)
        self.assertFalse(forbidden.exists())
        self.assertEqual(list(forbidden.parent.glob(forbidden.name + ".tmp.*")), [])
        self.assertEqual(self.rows(actual, "rs_part_bank_bnb winner "), [])
        if label is not None:
            restore = self.rows(actual, "rs_part_bank_restore bank ")
            self.assertIn(len(restore), (0, 1))
            if restored:
                self.assertEqual(len(restore), 1, actual.stdout + actual.stderr)
            CENSOR_STAGES.append(dict(case=label, restore_completed=bool(restore),
                                      stage="pair_operation_after_restore" if restore else "before_restore_completed",
                                      pair_result_published=False))

    def scientific(self, actual, declared, observations, mode):
        expected = oracle.prediction(declared, observations)
        row = self.row(actual, "rs_part_bank_bnb winner ")
        da, db = declared["a"]["derivations"], declared["b"]["derivations"]
        a, b = expected["selected_a"], expected["selected_b"]
        ap, al, ar = declared["a"]["coordinates"][a]
        bp, bl, br = declared["b"]["coordinates"][b]
        classes = len(set(zip(observations[0], *observations[1])))
        counts = expected["counts"]
        wanted = dict(status="complete", scope="disjoint_two_anchor_product",
                      domain="retained_contributor_cartesian_product", search="conditioned_bnb", topology_mode=mode,
                      total=str(expected["value"][0]), ua=str(expected["value"][1]),
                      verified_total=str(expected["value"][0]), verified_ua=str(expected["value"][1]),
                      identity_total=str(expected["values"][0][0]), identity_ua=str(expected["values"][0][1]),
                      baseline_total=str(expected["values"][0][0]),
                      a_derivations=str(da), b_derivations=str(db), derivations=str(da * db),
                      a_partition_count=str(len(declared["a"]["rows"])), b_partition_count=str(len(declared["b"]["rows"])),
                      selected_derivation=str(expected["selected"]), a_selected_derivation=str(a), b_selected_derivation=str(b),
                      a_selected_partition=str(ap), b_selected_partition=str(bp),
                      a_left_choice=str(al), a_right_choice=str(ar), b_left_choice=str(bl), b_right_choice=str(br),
                      candidates_scored=str(counts["scored"]), identity_verifications="1",
                      incumbents_verified=str(expected["global_gains"]), temporary_restorations=str(expected["temporary_restorations"]),
                      materialized_nodes=str(19 * (da + counts["gains"])),
                      materialized_clade_members=str(48 * (da + counts["gains"])),
                      classes=str(classes), sites=str(len(observations[0])), logical_leaves="10",
                      verification_nodes="19", verification_classes=str(classes), identity_nodes="19", identity_classes=str(classes),
                      seed_verified="1", verification_completed="1", prepared="1", completed="1", optimal="1", verified="1", published="1",
                      selected_identity=str(int(expected["selected"] == 0)),
                      improved=str(int(expected["value"][0] < expected["values"][0][0])),
                      conditioned_prefixes_started=str(da), conditioned_prefixes_completed=str(da),
                      conditioned_a_materializations=str(da-1), conditioned_b_rebuilds=str(da-1),
                      conditioned_working_restorations=str(da-1),
                      conditioned_b_preparation_seed_verifications="0",
                      conditioned_b_search_identity_verifications=str(da), conditioned_b_final_verifications="0",
                      conditioned_b_selections_completed=str(da), conditioned_b_selections_verified=str(da),
                      conditioned_b_incumbents_verified=str(counts["gains"]),
                      conditioned_bounds=str(counts["bounds"]), conditioned_pruned_prefixes=str(counts["pruned"]),
                      conditioned_covered_derivations=str(counts["covered"]),
                      conditioned_left_branches=str(counts["left"]), conditioned_right_branches=str(counts["right"]),
                      query_current_bytes="0", working_current_bytes="0")
        for prefix, part in (("a_selected_", declared["a"]["rows"][ap]),
                             ("b_selected_", declared["b"]["rows"][bp]), ("b_", declared["b"]["rows"][0])):
            wanted.update({prefix + k: str(part[k]) for k in ("left_leaves", "right_leaves", "left_options", "right_options")})
        for p, part in enumerate(declared["a"]["rows"]):
            wanted.update({f"partition{p}_{k}": str(v) for k, v in part.items()})
        self.assertEqual({k: row[k] for k in wanted}, wanted)
        self.assertEqual(int(row["candidates_scored"]) + int(row["conditioned_covered_derivations"]), da * db)
        self.assertEqual(int(row["work"]), sum(int(row[k]) for k in ("selector_work", "preparation_work", "optimization_work")))
        self.assertEqual(int(row["working_peak_bytes"]) > 0, da > 1)
        self.assertLessEqual(int(row["working_peak_bytes"]), int(row["working_limit_bytes"]))
        self.assertGreater(int(row["conditioned_b_selector_work"]), 0)
        self.assertGreater(int(row["conditioned_correspondence_work"]), 0)
        self.assertEqual(row["conditioned_b_preparation_seed_work"], "0")
        if da > 1:
            self.assertGreater(int(row["conditioned_b_preparation_work"]), 0)
        else:
            self.assertEqual(row["conditioned_b_preparation_work"], "0")
        self.assertGreater(int(row["conditioned_b_search_identity_work"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        return row, expected

    def owned_fresh(self, actual, path, name, observations, expected):
        checkpoint = self.row(actual, "rs_checkpoint " + name + " ")
        self.assertEqual(tuple(checkpoint[k] for k in ("completed", "verified", "published")), ("1",) * 3)
        reference, identity, masks, topology = old.wire_checkpoint(path)
        self.assertEqual((reference, identity), (observations[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(masks, {old.named(chr(97 + i)): values for i, values in enumerate(observations[1])})
        self.assertEqual(topology, old.named(expected["tree"]))
        self.assertEqual(int(checkpoint["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        fresh = self.invoke(old.load(path, "fresh") + "rs_score(fresh);rs_drop(fresh);objects;")
        self.retired(fresh); self.full_score(fresh, "fresh", observations, expected["value"])

    def scenario(self, root, trees, observations, mode="partitioned", storage="chain", order=None, values=None):
        paths = self.inputs(root, observations, trees)
        ordered = (trees[0], *(trees[i] for i in (range(1, len(trees)) if order is None else order)))
        declared = literal.domain(ordered, literal.ANCHOR_A, literal.ANCHOR_B, mode)
        expected = oracle.prediction(declared, observations)
        if values is not None:
            self.assertEqual(expected["values"], values)
        selector = literal.SELECTOR_B.replace(",4)", ",2+2)") if storage == "cdra" else literal.SELECTOR_B
        off, bounded = root / "off.pb", root / "bounded.pb"
        script = self.begin(paths, mode, order)
        script += f"rs_part_bank_joint(off,bank,{selector});rs_part_bank_bnb(winner,bank,{selector});rs_part_bank_stats(bank);objects;"
        script += f'rs_part_bank_retire(bank);objects;rs_score(off);rs_checkpoint(off,"{off}");'
        script += f'rs_score(winner);rs_checkpoint(winner,"{bounded}");rs_drop(off);rs_drop(winner);objects;'
        actual = self.invoke(script, ("--storage", storage)); self.retired(actual)
        states = self.rows(actual, "rs_part_bank_stats bank "); self.assertEqual(len(states), 2)
        for state in states:
            self.bank_fields(state, declared, mode)
        keys = ("bank_generation", "bank_version", "donor_count", "anchor_cut", "derivations", "partition_count",
                "sources_checked", "pinned_sources", "seed_total", "seed_ua", "owned_bytes", "controller_current_bytes")
        self.assertEqual(tuple(states[0][k] for k in keys), tuple(states[1][k] for k in keys))
        row, expected = self.scientific(actual, declared, observations, mode)
        self.assertEqual((row["bank_generation"], row["bank_version"]), (states[0]["bank_generation"], states[0]["bank_version"]))
        plain = self.row(actual, "rs_part_bank_joint off ")
        self.assertEqual((plain["search"], plain["total"], plain["ua"], plain["selected_derivation"], plain["candidates_scored"]),
                         ("exhaustive", str(expected["value"][0]), str(expected["value"][1]), str(expected["selected"]), str(declared["derivations"])))
        self.assertEqual((int(plain["materialized_nodes"]), int(plain["materialized_clade_members"])),
                         (19 * declared["derivations"], 48 * declared["derivations"]))
        inventories = self.rows(actual, "objects ")
        self.assertEqual(tuple(inventories[0][k] for k in ("graphs", "folds", "has_part_bank")), ("0", "0", "1"))
        self.assertEqual(tuple(inventories[-2][k] for k in ("graphs", "folds", "has_part_bank")), ("0", "2", "0"))
        for name, path in (("off", off), ("winner", bounded)):
            self.full_score(actual, name, observations, expected["value"])
            self.owned_fresh(actual, path, name, observations, expected)
        self.assertEqual(off.read_bytes(), bounded.read_bytes())
        return expected

    def test_matched_modes_orders_storage_and_reversed_carrier(self):
        for mode in ("strict", "partitioned"):
            for storage in ("chain", "cdra"):
                reverse = storage == "cdra"; first = int(reverse); second = 1 - first
                trees = (literal.display(first, first, partitioned=mode == "partitioned"),
                         literal.display(second, first, donor=True, partitioned=mode == "partitioned"),
                         literal.display(second, second, donor=True, partitioned=mode == "partitioned"))
                for order in ((1, 2), (2, 1)):
                    values = (((15, 2), (18, 2)) if reverse else ((18, 2),) * 2) if order == (1, 2) else (
                        ((15, 2),) + ((18, 2),) * 3 if reverse else ((18, 2),) * 3 + ((15, 2),))
                    with tempfile.TemporaryDirectory(prefix="ogi-pair-bnb-matched-") as temporary:
                        expected = self.scenario(Path(temporary), trees, literal.observations(), mode, storage, order, values)
                        if order == (2, 1):
                            self.assertGreater(expected["counts"]["covered"], 0)

    def test_first_total_ties_keep_original_ua(self):
        for mode in ("strict", "partitioned"):
            trees = literal.display(), literal.display(1, 1, donor=True, partitioned=mode == "partitioned")
            with tempfile.TemporaryDirectory(prefix="ogi-pair-bnb-tie-") as temporary:
                expected = self.scenario(Path(temporary), trees, literal.observations(True), mode,
                                         values=((2, 1), (2, 1), (2, 0), (2, 0)))
                self.assertEqual((expected["selected"], expected["value"], expected["counts"]["covered"]), (0, (2, 1), 2))

    def test_identity_sides_and_discarded_second_only_contributor(self):
        cases = ((literal.display(),), (literal.display(), literal.display(1, 0, donor=True)),
                 (literal.display(), literal.display(0, 1, donor=True)))
        for trees in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-bnb-identity-") as temporary:
                expected = self.scenario(Path(temporary), trees, literal.observations(), "strict")
                self.assertEqual(expected["counts"]["covered"], 0)
                self.assertEqual(expected["value"], (18, 2))

    def test_invalid_selectors_and_still_unsupported_cached_arities(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-bnb-invalid-") as temporary:
            root = Path(temporary); forbidden = root / "forbidden.pb"
            trees = literal.display(), literal.display(1, 1, donor=True)
            paths = self.inputs(root, literal.observations(), trees)
            commands = (f"rs_part_bank_bnb(winner,bank,{literal.SELECTOR_A})",
                        'rs_part_bank_bnb(winner,bank,clade("a-full-original-profile-name",3))',
                        'rs_part_bank_bnb(winner,bank,clade("absent-original-name",4))',
                        'rs_part_bank_bnb(winner,bank,clade("e-full-original-profile-name",10))',
                        f"rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B})",
                        f"rs_part_bank_bnb_cached_early(winner,bank,{literal.SELECTOR_B})",
                        "rs_part_bank_bnb(winner,bank,4)")
            for command in commands:
                actual = self.invoke(self.begin(paths) + command + f';rs_checkpoint(winner,"{forbidden}");')
                if command == f"rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B})":
                    self.success(actual)
                    row = self.row(actual, "rs_part_bank_bnb_cached winner ")
                    expected = dict(status="complete", scope="disjoint_two_anchor_product",
                                    domain="retained_contributor_cartesian_product", search="conditioned_bnb_cached",
                                    total="15", ua="2", verified_total="15", verified_ua="2",
                                    a_derivations="2", b_derivations="2", derivations="4",
                                    selected_derivation="3", candidates_scored="3", conditioned_covered_derivations="1",
                                    completed="1", verified="1", published="1",
                                    conditioned_right_cache_rows="6", conditioned_right_cache_payload_bytes="192",
                                    conditioned_right_cache_solvers_prepared="2", conditioned_right_cache_partitions_prepared="2",
                                    conditioned_right_topologies_prepared="2", conditioned_right_cache_options_completed="2",
                                    conditioned_right_cache_tiles="4", conditioned_right_cache_node_class_cells="12",
                                    conditioned_right_cache_response_updates="48", conditioned_right_cache_lookups="96")
                    self.assertEqual({k: row[k] for k in expected}, expected)
                    self.assertGreater(int(row["conditioned_right_cache_charge_bytes"]), 192)
                    self.assertGreater(int(row["conditioned_right_cache_work"]), 0)
                    self.assertLessEqual(int(row["conditioned_right_cache_work"]), int(row["conditioned_b_search_work"]))
                    checkpoint = self.row(actual, "rs_checkpoint winner ")
                    self.assertEqual(tuple(checkpoint[k] for k in ("completed", "verified", "published")), ("1",) * 3)
                    reference, identity, masks, topology = old.wire_checkpoint(forbidden)
                    observations = literal.observations()
                    self.assertEqual((reference, identity), (observations[0].encode(), b"synthetic-rs-stage1"))
                    self.assertEqual(masks, {old.named(chr(97 + i)): values for i, values in enumerate(observations[1])})
                    self.assertEqual(topology, old.named(literal.display(1, 1)))
                    self.assertEqual(int(checkpoint["encoded_bytes"]), forbidden.stat().st_size)
                    self.assertEqual(list(root.glob("*.tmp.*")), [])
                    forbidden.unlink()  # Only this cached positive created this test-owned file.
                elif command == f"rs_part_bank_bnb_cached_early(winner,bank,{literal.SELECTOR_B})":
                    early.admitted(self, actual, forbidden, trees, literal.observations())
                else:
                    self.denied(actual, forbidden)
            donor = ((literal.anchor("abcd", 1), "i"), (literal.anchor("efgh", 1, True), "j"))
            paths = self.inputs(root, literal.observations(), (literal.display(), donor))
            self.denied(self.invoke(self.begin(paths, "strict") +
                                   f'rs_part_bank_bnb(winner,bank,{literal.SELECTOR_B});rs_checkpoint(winner,"{forbidden}");'), forbidden)

    def test_saved_product_current_work_bytes_and_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-bnb-limits-") as temporary:
            root = Path(temporary); observations = literal.observations()
            trees = literal.display(), literal.display(1, 1, donor=True)
            paths = self.inputs(root, observations, trees); saved, output = root / "original.bank", root / "owned.pb"
            made = self.invoke(self.begin(paths) + f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
            self.retired(made); original = saved.read_bytes()
            declared = literal.domain(trees, literal.ANCHOR_A, literal.ANCHOR_B)
            script = f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_bnb(winner,bank,{literal.SELECTOR_B});'
            actual = self.invoke(script + f'rs_part_bank_retire(bank);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;')
            self.retired(actual); _, expected = self.scientific(actual, declared, observations, "partitioned")
            self.owned_fresh(actual, output, "winner", observations, expected)
            work = max(int(self.row(actual, "rs_part_bank_restore bank ")["work"]),
                       int(self.row(actual, "rs_part_bank_bnb winner ")["work"]))
            for cap in (4, 3):
                changed = bytearray(original); struct.pack_into("<Q", changed, 8 + 6 * 8, cap)
                limited = root / f"product-{cap}.bank"; limited.write_bytes(changed); forbidden = root / f"product-{cap}.pb"
                attempt = self.invoke(f'rs_part_bank_restore(bank,"{limited}");rs_part_bank_bnb(winner,bank,{literal.SELECTOR_B});' +
                                      ("rs_part_bank_retire(bank);rs_drop(winner);objects;" if cap == 4 else f'rs_checkpoint(winner,"{forbidden}");'))
                if cap == 4:
                    self.retired(attempt); self.scientific(attempt, declared, observations, "partitioned")
                else:
                    self.denied(attempt, forbidden, "combined_product3", restored=True)
                self.assertEqual(limited.read_bytes(), changed)
            forbidden = root / "work.pb"
            self.denied(self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");',
                                    ("--max-node-site-work", str(work - 1))), forbidden, "current_work_one_below_max_observed_operation")
            for flag in ("--working-bytes", "--output-bytes", "--controller-bytes", "--score-bytes", "--aggregate-bytes"):
                forbidden = root / (flag[2:] + ".pb")
                self.denied(self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");', (flag, "1")), forbidden, flag)
            recovered = self.invoke(script + "rs_part_bank_retire(bank);rs_drop(winner);objects;",
                                    ("--max-node-site-work", str(work)))
            self.retired(recovered); self.scientific(recovered, declared, observations, "partitioned")
            self.assertEqual(saved.read_bytes(), original)
            self.assertEqual(list(root.glob("*.tmp.*")), [])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file():
        parser.error("--larch3 must identify an existing executable")
    unittest.main(argv=[sys.argv[0], *arguments])
