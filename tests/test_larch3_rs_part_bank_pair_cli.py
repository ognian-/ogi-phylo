#!/usr/bin/env python3
import rs_part_bank_pair_cached_early_oracle as early
"""One retained bank, two simultaneous proper clades, independently owned output."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_pair_oracle as literal

old = literal.old
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {
    "two_storage_modes_two_bank_modes_two_donor_orders_and_owned_reloads": 16,
    "identity_sides_and_discarded_second_only_donor_owned_reloads": 6,
    "first_total_tie_retains_original_ua_owned_reloads": 4,
    "invalid_missing_nested_and_retired_inputs": 8,
    "malformed_pair_and_unsupported_bounded_arities": 11,
    "saved_bank_product_work_and_byte_censors": 12,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
MODES = ("rs_part_bank_joint", "rs_part_bank_bnb",
         "rs_part_bank_bnb_cached", "rs_part_bank_bnb_cached_early")


class RsPartBankPairCli(unittest.TestCase):
    rows = staticmethod(old.RsPartPartitionsCli.rows)
    row = old.RsPartPartitionsCli.row

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS,
                               "--max-search-leaves", "10", "--max-node-site-work", str(old.WORK),
                               "--tile-sites", "4", *flags],
                              input=script, text=True, capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="disjoint-bank-pair-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              observed_censor_stages=CENSOR_STAGES),
                         sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def retired(self, actual):
        self.success(actual)
        row = self.rows(actual, "objects ")[-1]
        self.assertEqual(tuple(row[k] for k in
                               ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes")),
                         ("0",) * 5)

    def denied(self, actual, forbidden):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertTrue(actual.stderr)
        for word in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
            self.assertNotIn(word, actual.stderr)
        self.assertFalse(forbidden.exists())
        self.assertEqual(list(forbidden.parent.glob(forbidden.name + ".tmp.*")), [])
        self.assertEqual(self.rows(actual, "rs_part_bank_joint winner "), [])

    def resource_denied(self, actual, forbidden, label, *, restored=False):
        self.denied(actual, forbidden)
        rows = self.rows(actual, "rs_part_bank_restore bank ")
        self.assertIn(len(rows), (0, 1))
        if restored:
            self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        CENSOR_STAGES.append(dict(case=label, restore_completed=bool(rows),
                                  stage="pair_operation_after_restore" if rows else "before_restore_completed",
                                  pair_result_published=False))

    @staticmethod
    def inputs(root, observations, trees):
        paths = tuple(root / f"source-{i}.pb" for i in range(len(trees)))
        for path, tree in zip(paths, trees):
            path.write_bytes(old.encoded(tree, *observations))
        return paths

    @staticmethod
    def begin(paths, mode="partitioned", order=None):
        script = old.load(paths[0], "carrier")
        policy = ",partitioned" if mode == "partitioned" else ""
        script += f"rs_part_bank_begin(bank,carrier,{literal.SELECTOR_A}{policy});rs_drop(carrier);"
        for i in (range(1, len(paths)) if order is None else order):
            script += old.load(paths[i], "donor") + "rs_part_bank_add(bank,donor);rs_drop(donor);"
        return script + "rs_part_bank_stats(bank);objects;"

    def bank_fields(self, row, declared, mode):
        wanted = dict(topology_mode=mode, bank_version=str(len(declared["sources"])),
                      donor_count=str(len(declared["sources"]) - 1),
                      partition_count=str(len(declared["a"]["rows"])),
                      derivations=str(declared["a"]["derivations"]), part_leaves="4")
        for p, part in enumerate(declared["a"]["rows"]):
            wanted.update({f"partition{p}_{k}": str(v) for k, v in part.items()})
        self.assertEqual({k: row[k] for k in wanted}, wanted)

    def full_score(self, actual, name, observations, expected):
        row = self.row(actual, "rs_score " + name + " ")
        reference, masks = observations
        entries = sum(mask != 1 << "ACGT".index(reference[site])
                      for column in set(masks) for site, mask in enumerate(column))
        wanted = dict(status="complete", completed="1", total=str(expected[0]), ua=str(expected[1]),
                      classes=str(len(set(zip(reference, *masks)))), sites=str(len(reference)),
                      logical_leaves="10", physical_leaves="10", payloads=str(len(set(masks))),
                      observation_entries=str(entries))
        self.assertEqual({k: row[k] for k in wanted}, wanted)

    def pair_fields(self, actual, declared, observations, mode):
        row = self.row(actual, "rs_part_bank_joint winner ")
        expected = literal.prediction(declared, observations)
        a, b = expected["selected_a"], expected["selected_b"]
        ap, al, ar = declared["a"]["coordinates"][a]
        bp, bl, br = declared["b"]["coordinates"][b]
        best, gains = expected["values"][0][0], 0
        for total, _ in expected["values"][1:]:
            if total < best:
                best = total; gains += 1
        wanted = dict(status="complete", scope="disjoint_two_anchor_product",
                      domain="retained_contributor_cartesian_product", search="exhaustive",
                      total=str(expected["value"][0]), ua=str(expected["value"][1]),
                      verified_total=str(expected["value"][0]), verified_ua=str(expected["value"][1]),
                      identity_total=str(expected["values"][0][0]), identity_ua=str(expected["values"][0][1]),
                      baseline_total=str(expected["values"][0][0]),
                      a_derivations=str(declared["a"]["derivations"]), b_derivations=str(declared["b"]["derivations"]),
                      a_partition_count=str(len(declared["a"]["rows"])), b_partition_count=str(len(declared["b"]["rows"])),
                      derivations=str(declared["derivations"]), selected_derivation=str(expected["selected"]),
                      a_selected_derivation=str(a), b_selected_derivation=str(b),
                      a_selected_partition=str(ap), b_selected_partition=str(bp),
                      a_left_choice=str(al), a_right_choice=str(ar), b_left_choice=str(bl), b_right_choice=str(br),
                      candidates_scored=str(declared["derivations"]), identity_verifications="1",
                      incumbents_verified=str(gains), temporary_restorations=str(declared["derivations"] - 1),
                      classes=str(len(set(zip(observations[0], *observations[1])))),
                      sites=str(len(observations[0])), logical_leaves="10", seed_verified="1",
                      verification_nodes="19", identity_nodes="19",
                      verification_classes=str(len(set(zip(observations[0], *observations[1])))),
                      identity_classes=str(len(set(zip(observations[0], *observations[1])))),
                      verification_completed="1", prepared="1", optimal="1", completed="1", verified="1", published="1",
                      selected_identity=str(int(expected["selected"] == 0)),
                      improved=str(int(expected["value"][0] < expected["values"][0][0])))
        for prefix, part in (("a_selected_", declared["a"]["rows"][ap]),
                             ("b_selected_", declared["b"]["rows"][bp]),
                             ("b_", declared["b"]["rows"][0])):
            wanted.update({prefix + k: str(part[k]) for k in
                           ("left_leaves", "right_leaves", "left_options", "right_options")})
        for p, part in enumerate(declared["a"]["rows"]):
            wanted.update({f"partition{p}_{k}": str(v) for k, v in part.items()})
        self.assertEqual({k: row[k] for k in wanted}, wanted)
        self.assertGreater(int(row["work"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertNotEqual(row["a_cut"], row["b_cut"])
        self.assertEqual(int(row["work"]), sum(int(row[k]) for k in
                                                ("selector_work", "preparation_work", "optimization_work")))
        self.assertEqual(row["query_current_bytes"], "0")
        self.assertEqual(row["topology_mode"], mode)
        return row, expected

    def owned_fresh(self, actual, path, observations, expected):
        checkpoint = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(checkpoint[k] for k in ("completed", "verified", "published")), ("1",) * 3)
        reference, identity, masks, topology = old.wire_checkpoint(path)
        self.assertEqual((reference, identity), (observations[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(masks, {old.named(chr(97 + i)): row for i, row in enumerate(observations[1])})
        self.assertEqual(topology, old.named(expected["tree"]))
        self.assertEqual(int(checkpoint["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        fresh = self.invoke(old.load(path, "fresh") + "rs_score(fresh);rs_drop(fresh);objects;")
        self.retired(fresh)
        self.full_score(fresh, "fresh", observations, expected["value"])

    def scenario(self, root, trees, observations, mode="partitioned", storage="chain", order=None,
                 expected_values=None):
        paths = self.inputs(root, observations, trees)
        ordered = (trees[0], *(trees[i] for i in (range(1, len(trees)) if order is None else order)))
        declared = literal.domain(ordered, literal.ANCHOR_A, literal.ANCHOR_B, mode)
        predicted = literal.prediction(declared, observations)
        if expected_values is not None:
            self.assertEqual(predicted["values"], expected_values)
        output = root / "owned.pb"
        script = self.begin(paths, mode, order)
        for i, command in enumerate(MODES):
            script += f"{command}(single{i},bank);rs_score(single{i});rs_drop(single{i});"
        script += "rs_part_bank_stats(bank);"
        selector = literal.SELECTOR_B.replace(",4)", ",2+2)") if storage == "cdra" else literal.SELECTOR_B
        script += f"rs_part_bank_joint(winner,bank,{selector});rs_part_bank_stats(bank);objects;"
        script += f'rs_part_bank_retire(bank);objects;rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;'
        actual = self.invoke(script, ("--storage", storage))
        self.retired(actual)
        stats = self.rows(actual, "rs_part_bank_stats bank ")
        self.assertEqual(len(stats), 3)
        for row in stats:
            self.bank_fields(row, declared, mode)
        stable = ("bank_generation", "bank_version", "donor_count", "anchor_cut", "part_leaves",
                  "partition_count", "derivations", "sources_checked", "pinned_sources", "seed_total",
                  "seed_ua", "prepared", "owned_bytes", "reserved_bytes", "controller_current_bytes")
        for after in stats[1:]:
            self.assertEqual(tuple(stats[0][k] for k in stable), tuple(after[k] for k in stable))
        row, predicted = self.pair_fields(actual, declared, observations, mode)
        self.assertEqual(row["bank_generation"], stats[0]["bank_generation"])
        self.assertEqual(row["bank_version"], stats[0]["bank_version"])
        # One-cut controls keep B at original identity even when A owns choices.
        single_values = predicted["values"][::declared["b"]["derivations"]]
        single = min(single_values, key=lambda value: value[0])
        for i, command in enumerate(MODES):
            self.full_score(actual, f"single{i}", observations, single)
            self.assertEqual(self.row(actual, command + f" single{i} ")["total"], str(single[0]))
        self.full_score(actual, "winner", observations, predicted["value"])
        inventories = self.rows(actual, "objects ")
        self.assertEqual(tuple(inventories[0][k] for k in ("graphs", "folds", "has_part_bank")), ("0", "0", "1"))
        self.assertEqual(tuple(inventories[-2][k] for k in ("graphs", "folds", "has_part_bank")), ("0", "1", "0"))
        self.owned_fresh(actual, output, observations, predicted)
        return declared, predicted

    def test_joint_winner_orders_storage_modes_and_owned_lifetime(self):
        for mode in ("strict", "partitioned"):
            trees = (literal.display(), literal.display(1, 0, donor=True, partitioned=mode == "partitioned"),
                     literal.display(1, 1, donor=True, partitioned=mode == "partitioned"))
            for storage in ("chain", "cdra"):
                for order in ((1, 2), (2, 1)):
                    with tempfile.TemporaryDirectory(prefix="ogi-pair-owned-") as temporary:
                        values = ((18, 2),) * 2 if order == (1, 2) else ((18, 2),) * 3 + ((15, 2),)
                        declared, prediction = self.scenario(Path(temporary), trees, literal.observations(),
                                                             mode, storage, order, values)
                        self.assertEqual(prediction["selected"], 0 if order == (1, 2) else 3)
                        self.assertEqual(len(declared["sources"]), 2)

    def test_identity_only_sides_and_discarded_second_only_donor(self):
        cases = ((literal.display(),),
                 (literal.display(), literal.display(1, 0, donor=True)),
                 (literal.display(), literal.display(0, 1, donor=True)))
        for trees in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-identity-") as temporary:
                declared, predicted = self.scenario(Path(temporary), trees, literal.observations(), "strict")
                self.assertEqual(declared["b"]["derivations"], 1)
                self.assertEqual(predicted["selected"], 0)
                self.assertEqual(predicted["value"], (18, 2))

    def test_first_total_tie_does_not_select_later_lower_ua(self):
        for mode in ("strict", "partitioned"):
            trees = (literal.display(), literal.display(1, 1, donor=True, partitioned=mode == "partitioned"))
            with tempfile.TemporaryDirectory(prefix="ogi-pair-tie-") as temporary:
                _, result = self.scenario(Path(temporary), trees, literal.observations(True), mode,
                                          expected_values=((2, 1), (2, 1), (2, 0), (2, 0)))
                self.assertEqual((result["selected"], result["value"]), (0, (2, 1)))

    def test_invalid_missing_nested_and_retired_inputs_publish_nothing(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-invalid-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, literal.observations(), (literal.display(), literal.display(1, 1, donor=True)))
            forbidden = root / "forbidden.pb"
            selectors = ('clade("absent-name",4)', literal.SELECTOR_A,
                         'clade("a-full-original-profile-name",3)',
                         'clade("e-full-original-profile-name",10)',
                         'clade("e-full-original-profile-name",1)',
                         'clade("e-full-original-profile-name",5)')
            for selector in selectors:
                actual = self.invoke(self.begin(paths) +
                                     f'rs_part_bank_joint(winner,bank,{selector});rs_checkpoint(winner,"{forbidden}");')
                self.denied(actual, forbidden)
            broken = ((literal.anchor("abcd", 1), ("e", "i")), ((("f", "g"), "h"), "j"))
            paths = self.inputs(root, literal.observations(), (literal.display(), broken))
            actual = self.invoke(self.begin(paths) +
                                 f'rs_part_bank_joint(winner,bank,{literal.SELECTOR_B});rs_checkpoint(winner,"{forbidden}");')
            self.denied(actual, forbidden)
            actual = self.invoke(self.begin(paths[:1]) + "rs_part_bank_retire(bank);" +
                                 f'rs_part_bank_joint(winner,bank,{literal.SELECTOR_B});rs_checkpoint(winner,"{forbidden}");')
            self.denied(actual, forbidden)

    def test_exact_authored_arity_and_unsupported_pair_bounds(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-syntax-") as temporary:
            root = Path(temporary); forbidden = root / "forbidden.pb"
            paths = self.inputs(root, literal.observations(), (literal.display(),))
            commands = ("rs_part_bank_joint(winner,bank,4)", "rs_part_bank_joint(winner,bank,)",
                        "rs_part_bank_joint(winner,bank,other)",
                        f"rs_part_bank_joint(winner,bank,{literal.SELECTOR_B},4)",
                        'rs_part_bank_joint(winner,bank,clade(e,4))',
                        'rs_part_bank_joint(winner,bank,clade("e-full-original-profile-name",4,1))',
                        f"rs_part_bank_joint(winner,{literal.SELECTOR_B},bank)",
                        'rs_part_bank_joint(winner,bank,clade("e-full-original-profile-name"))',
                        *(f"{command}(winner,bank,{literal.SELECTOR_B})" for command in MODES[1:]))
            self.assertEqual(len(commands), 11)
            for command in commands:
                actual = self.invoke(self.begin(paths) + command + f';rs_checkpoint(winner,"{forbidden}");')
                if command == f"rs_part_bank_bnb(winner,bank,{literal.SELECTOR_B})":
                    self.success(actual)
                    row = self.row(actual, "rs_part_bank_bnb winner ")
                    expected = dict(status="complete", scope="disjoint_two_anchor_product",
                                    domain="retained_contributor_cartesian_product",
                                    search="conditioned_bnb",
                                    total="18", ua="2", verified_total="18", verified_ua="2",
                                    a_derivations="1", b_derivations="1", derivations="1",
                                    selected_derivation="0", selected_identity="1",
                                    completed="1", verified="1", published="1")
                    self.assertEqual({k: row[k] for k in expected}, expected)
                    checkpoint = self.row(actual, "rs_checkpoint winner ")
                    self.assertEqual(tuple(checkpoint[k] for k in ("completed", "verified", "published")), ("1",) * 3)
                    reference, identity, masks, topology = old.wire_checkpoint(forbidden)
                    observations = literal.observations()
                    self.assertEqual((reference, identity), (observations[0].encode(), b"synthetic-rs-stage1"))
                    self.assertEqual(masks, {old.named(chr(97 + i)): values for i, values in enumerate(observations[1])})
                    self.assertEqual(topology, old.named(literal.display()))
                    self.assertEqual(int(checkpoint["encoded_bytes"]), forbidden.stat().st_size)
                    self.assertEqual(list(root.glob("*.tmp.*")), [])
                    forbidden.unlink()  # Only this exact positive created this test-owned file.
                elif command == f"rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B})":
                    self.success(actual)
                    row = self.row(actual, "rs_part_bank_bnb_cached winner ")
                    expected = dict(status="complete", scope="disjoint_two_anchor_product",
                                    domain="retained_contributor_cartesian_product", search="conditioned_bnb_cached",
                                    total="18", ua="2", verified_total="18", verified_ua="2",
                                    a_derivations="1", b_derivations="1", derivations="1",
                                    selected_derivation="0", selected_identity="1", completed="1", verified="1", published="1")
                    zero_cache = ("right_cache_rows", "right_cache_payload_bytes", "right_cache_charge_bytes",
                                  "right_cache_work", "right_cache_tiles", "right_cache_node_class_cells",
                                  "right_topologies_prepared", "right_cache_options_completed", "right_cache_response_updates",
                                  "right_cache_lookups", "right_cache_partitions_prepared", "right_cache_solvers_prepared")
                    expected.update({"conditioned_" + key: "0" for key in zero_cache})
                    self.assertEqual({k: row[k] for k in expected}, expected)
                    checkpoint = self.row(actual, "rs_checkpoint winner ")
                    self.assertEqual(tuple(checkpoint[k] for k in ("completed", "verified", "published")), ("1",) * 3)
                    reference, identity, masks, topology = old.wire_checkpoint(forbidden)
                    observations = literal.observations()
                    self.assertEqual((reference, identity), (observations[0].encode(), b"synthetic-rs-stage1"))
                    self.assertEqual(masks, {old.named(chr(97 + i)): values for i, values in enumerate(observations[1])})
                    self.assertEqual(topology, old.named(literal.display()))
                    self.assertEqual(int(checkpoint["encoded_bytes"]), forbidden.stat().st_size)
                    self.assertEqual(list(root.glob("*.tmp.*")), [])
                    forbidden.unlink()  # Only this cached positive created this test-owned file.
                elif command == f"rs_part_bank_bnb_cached_early(winner,bank,{literal.SELECTOR_B})":
                    early.admitted(self, actual, forbidden, (literal.display(),), literal.observations())
                else:
                    self.denied(actual, forbidden)

    def test_saved_product_work_and_byte_censors(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-limits-") as temporary:
            root = Path(temporary); observations = literal.observations()
            trees = literal.display(), literal.display(1, 1, donor=True)
            paths = self.inputs(root, observations, trees)
            saved, output = root / "original.bank", root / "owned.pb"
            actual = self.invoke(self.begin(paths) + f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
            self.retired(actual)
            original = saved.read_bytes()
            declared = literal.domain(trees, literal.ANCHOR_A, literal.ANCHOR_B)
            script = f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_joint(winner,bank,{literal.SELECTOR_B});'
            actual = self.invoke(script + f'rs_part_bank_retire(bank);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;')
            self.retired(actual)
            _, expected = self.pair_fields(actual, declared, observations, "partitioned")
            self.owned_fresh(actual, output, observations, expected)
            work = max(int(self.row(actual, "rs_part_bank_restore bank ")["work"]),
                       int(self.row(actual, "rs_part_bank_joint winner ")["work"]))
            for cap in (4, 3):
                patched = bytearray(original); struct.pack_into("<Q", patched, 8 + 6 * 8, cap)
                limited = root / f"product-{cap}.bank"; limited.write_bytes(patched)
                forbidden = root / f"product-{cap}.pb"
                attempt = self.invoke(f'rs_part_bank_restore(bank,"{limited}");rs_part_bank_joint(winner,bank,{literal.SELECTOR_B});' +
                                      ("rs_part_bank_retire(bank);rs_drop(winner);objects;" if cap == 4 else f'rs_checkpoint(winner,"{forbidden}");'))
                if cap == 4:
                    self.retired(attempt); self.pair_fields(attempt, declared, observations, "partitioned")
                else:
                    self.resource_denied(attempt, forbidden, "combined_product_3", restored=True)
                self.assertEqual(limited.read_bytes(), patched)
            finish = script + "rs_part_bank_retire(bank);rs_drop(winner);objects;"
            forbidden = root / "work.pb"
            failed = self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");', ("--max-node-site-work", str(work - 1)))
            self.resource_denied(failed, forbidden, "current_work_one_below_max_observed_operation")
            for flag in ("--controller-bytes", "--working-bytes", "--score-bytes", "--output-bytes", "--aggregate-bytes"):
                forbidden = root / (flag[2:] + ".pb")
                failed = self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");', (flag, "1"))
                self.resource_denied(failed, forbidden, flag)
            # Recovery after all censors reuses the unmodified saved input.
            exact = self.invoke(finish, ("--max-node-site-work", str(work)))
            self.retired(exact); self.pair_fields(exact, declared, observations, "partitioned")
            self.assertEqual(saved.read_bytes(), original)
            self.assertEqual(list(root.glob("*.tmp.*")), [])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file():
        parser.error("--larch3 must identify an existing executable")
    unittest.main(argv=[sys.argv[0], *arguments])
