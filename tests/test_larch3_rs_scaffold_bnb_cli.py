#!/usr/bin/env python3
"""Matched exhaustive/prefix BnB with independent conditioned whole costs."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_scaffold_bnb_oracle as oracle

literal = oracle.literal
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(32 * MIB), "--score-bytes", str(16 * MIB),
          "--output-bytes", str(16 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(16 * MIB), "--working-bytes", str(16 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
CALL_MATRIX = {"three_matched_finite_outcomes_and_fresh_reloads": 6,
               "coarse_matched_slot_reset_and_fresh_reload": 2,
               "all_A_root_no_cache": 1, "no_port_root_no_cache": 1,
               "arity_expression_bands_namespace_denials": 6}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
DENIALS = []


def invoke(source, flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    print(f"scaffold_bnb_cli_attempt={CLI_CALLS}", flush=True)
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=60)


def load(path, name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def setup(paths, swapped=True, keep=False):
    a, b = paths[::-1] if swapped else paths
    source = load(a, "carrier") + load(b, "donor")
    source += f'rs_part_bank_begin(bank,carrier,clade("{literal.name(0)}",3),partitioned);'
    source += 'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);'
    return source if keep else source + 'rs_drop(carrier);rs_drop(donor);'


class PrefixBnbCli(unittest.TestCase):
    @staticmethod
    def rows(actual, tag, name=None):
        prefix = tag + " " + (name + " " if name is not None else "")
        found = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                pairs = [word.split("=", 1) for word in line.split() if "=" in word]
                if len(pairs) != len({key for key, _ in pairs}):
                    raise AssertionError("duplicate report key: " + line)
                found.append(dict(pairs))
        return found

    def one(self, actual, tag, name=None):
        rows = self.rows(actual, tag, name)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def empty(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.rows(actual, "objects")[-1]
        self.assertEqual(tuple(row[key] for key in ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 5)

    def files(self, root, constant=False):
        masks = literal.observations(constant=constant)
        paths = (root / "carrier.pb", root / "donor.pb")
        for path, bits in zip(paths, (0, 15)):
            path.write_bytes(literal.encode(literal.display(bits), masks))
        return paths, masks

    def phases(self, row, bounded):
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("carve_work", "kernel_work", "control_work")))
        phases = ("initial_work", "setup_work", "kernel_control_work", "fixed_work", "witness_work")
        self.assertEqual(int(row["kernel_work"]), sum(int(row[key]) for key in phases)
                         + (int(row["profile_work"]) + int(row["bound_work"]) if bounded else 0))
        self.assertLessEqual(int(row["verification_work_subset"]), int(row["initial_seed_work"]) + int(row["initial_selected_work"]) + int(row["witness_work"]))
        self.assertEqual(row["before_version"], row["after_version"])

    def summary(self, actual, name, model, extra):
        bounded = model["bounded"]
        row = self.one(actual, "rs_scaffold_optimize_bnb" if bounded else "rs_scaffold_optimize", name)
        best, initial = model["best"], model["initial"]
        expected = dict(scope="fixed_scaffold_closed_part_grammars", traversal="lexicographic_coherent_tuples",
                        pruning="whole_port_prefix" if bounded else "root_bound_only",
                        carrier_normalization="input_order_left_comb", output_normalization="explicit_binary",
                        status="complete" if model["complete"] else "incomplete",
                        outcome="complete" if model["complete"] else "retained_incomplete", stop=model["stop"],
                        lower_bound=str(model["final_lower"]), upper_bound=str(best["total"]), total=str(best["total"]), ua=str(best["ua"]),
                        gap=str(best["total"] - model["final_lower"]), lower_bound_available="1", interval_available="1",
                        initial_relaxed_lower_bound="12", initial_relaxed_lower_bound_available="1",
                        initial_upper_bound=str(initial["total"]), initial_fixed_total=str(initial["total"]),
                        initial_identity_total=str(initial["total"]), initial_identity_ua=str(initial["ua"]), initial_identity_verified="1",
                        initial_completed="1", domain_complete="1", completed=str(int(model["complete"])), optimal=str(int(model["complete"])),
                        returned_identity=str(int(best["ordinal"] == 0)), witness_verified="1", returned_verified="1", published="1",
                        improved=str(int(bool(model["witnesses"]))), improvements=str(model["witnesses"]),
                        parts=str(model["ports"]), classes="2", sites="3", logical_leaves="12", bank_donors="1", source_count="1",
                        derivations="16", count_available="1", visited_derivations=str(model["visited"]), visited_count_available="1",
                        selected_derivation=str(best["ordinal"]), selected_derivation_available="1", root_pruned_derivations=str(model["root_pruned"]),
                        fixed_attempts=str(model["fixed"]), fixed_completed=str(model["fixed"]), fixed_classes_completed=str(2 * model["fixed"]),
                        fixed_tiles=str(model["fixed"]), provisional_gains=str(model["gains"]), max_extra_witnesses=str(extra),
                        witness_attempts=str(model["witnesses"]), emission_attempts=str(model["witnesses"]), emissions_completed=str(model["witnesses"]),
                        whole_score_attempts=str(model["witnesses"]), whole_scores_completed=str(model["witnesses"]),
                        seed_emission_attempts="1", seed_emissions_completed="1", seed_score_attempts="1", seed_scores_completed="1", trace_completed="1")
        if bounded:
            expected.update(mode="prefix_bnb", bound_scope="whole_port_prefix_full_classes", reuse="fixed_option_root_profiles",
                            prefix_requested="1", profile_ready="1", profile_classes_completed="2", profile_tiles="1",
                            bounds_attempted=str(model["bounds"]), bounds_completed=str(model["bounds"]),
                            bound_tiles=str(model["bounds"]), bound_classes_completed=str(2 * model["bounds"]),
                            pruned_prefixes=str(model["pruned_prefixes"]), prefix_pruned_derivations=str(model["prefix_pruned"]),
                            prefix_pruned_count_available="1", prefix_trace_rows=str(len(model["events"])),
                            max_prefix_depth=str(max(event["depth"] for event in model["events"])))
        for key, value in expected.items():
            self.assertEqual(row[key], value, (key, row))
        if bounded:
            self.assertEqual(int(row["profile_rows"]), 2 * int(row["profile_options"]))
            self.assertEqual(row["profile_messages_written"], row["profile_rows"])
            for key in ("profile_options", "profile_work", "profile_node_class_cells", "profile_reads", "profile_payload_bytes", "profile_copy_bytes_subset", "bound_work"):
                self.assertGreater(int(row[key]), 0, (key, row))
            self.assertLessEqual(int(row["profile_payload_bytes"]), int(row["profile_capacity_bytes"]))
            self.assertLessEqual(int(row["profile_capacity_bytes"]), int(row["profile_charge_bytes"]))
            if model["complete"]:
                self.assertEqual(int(row["visited_derivations"]) + int(row["prefix_pruned_derivations"]) + int(row["root_pruned_derivations"]), 16)
        else:
            for key in ("profile_work", "bound_work", "prefix_trace_rows", "mode"):
                self.assertNotIn(key, row)
        self.phases(row, bounded)
        return row

    def prefix_trace(self, actual, name, model):
        rows = self.rows(actual, "rs_scaffold_prefix", name)
        self.assertEqual(len(rows), len(model["events"]))
        paths, prune_sets, visited = {}, [], {0}
        for row, expected in zip(rows, model["events"]):
            self.assertEqual(row["scope"], "whole_port_prefix_full_classes")
            for key in ("index", "parent", "depth", "part", "partition", "left", "right", "lower_bound", "upper_bound",
                        "ordinal", "derivations", "covered_derivations", "completed", "lower_bound_available", "ordinal_available",
                        "derivations_available", "pruned", "leaf"):
                self.assertEqual(row[key], str(expected[key]), (key, row, expected))
            self.assertEqual(row["classes_completed"], "2")
            self.assertEqual(row["tiles"], "1")
            self.assertGreater(int(row["work"]), 0)
            self.assertGreater(int(row["node_class_cells"]), 0)
            parent = int(row["parent"])
            prefix = (() if parent == oracle.NONE else paths[parent])
            choice = (int(row["left"]) * 2 + int(row["right"]) if model["coarse"] else int(row["partition"]))
            prefix += (choice,)
            self.assertEqual(prefix, expected["choices"])
            paths[int(row["index"])] = prefix
            completions, vector, lower = oracle.conditioned(model["values"], model["weights"], prefix)
            self.assertEqual(vector, expected["class_minimum"])
            self.assertEqual(int(row["lower_bound"]), lower)
            full = {item["ordinal"] for item in completions}
            if int(row["pruned"]):
                self.assertEqual(row["covered_count_available"], "1")
                newly = full - visited
                self.assertEqual(len(newly), int(row["covered_derivations"]))
                self.assertTrue(all(newly.isdisjoint(previous) for previous in prune_sets))
                prune_sets.append(newly)
            elif int(row["leaf"]):
                self.assertEqual(len(full), 1)
                self.assertTrue(full.isdisjoint(visited))
                self.assertTrue(all(full.isdisjoint(previous) for previous in prune_sets))
                visited.update(full)
        self.assertEqual(len(visited), model["visited"])
        self.assertEqual(sum(map(len, prune_sets)), model["prefix_pruned"])
        self.assertEqual(len(visited | set().union(*prune_sets)), model["coverage"])

    def matched(self, root, swapped, extra, coarse=False, backend="chain"):
        paths, masks = self.files(root)
        minimum, maximum = (2, 12) if coarse else (3, 3)
        model = MODELS[swapped, extra, coarse, True]
        control = MODELS[swapped, extra, coarse, False]
        saved = root / "owned.pb"
        actual = invoke(setup(paths, swapped) + f'const n={minimum};const limit={maximum};const extra={extra};'
                        + 'rs_scaffold_optimize(control,bank,n,limit,extra);rs_scaffold_optimize_bnb(owned,bank,n,limit,extra);'
                        + 'rs_part_bank_retire(bank);rs_score(control);rs_score(owned);'
                        + f'rs_checkpoint(owned,"{saved}");rs_drop(control);rs_drop(owned);objects;', ("--storage", backend))
        self.empty(actual)
        old = self.summary(actual, "control", control, extra)
        new = self.summary(actual, "owned", model, extra)
        self.assertLess(int(new["fixed_completed"]), int(old["fixed_completed"]))
        self.assertGreater(int(new["prefix_pruned_derivations"]), 0)
        self.prefix_trace(actual, "owned", model)
        self.assertEqual(self.rows(actual, "rs_scaffold_prefix", "control"), [])
        self.assertEqual([row["changed"] for row in self.rows(actual, "rs_part_bank_add")], ["1", "0"])
        self.assertEqual([(row["total"], row["ua"]) for row in self.rows(actual, "rs_score")], [(str(control["best"]["total"]), str(control["best"]["ua"])), (str(model["best"]["total"]), str(model["best"]["ua"]))])
        self.assertEqual(literal.decode(saved.read_bytes()), (model["best"]["tree"], masks))
        parts = self.rows(actual, "rs_scaffold_part", "owned")
        self.assertEqual(len(parts), model["ports"])
        for p, row in enumerate(parts):
            expected = oracle.coordinates(p, model["best"]["choices"][p], coarse)
            for key in ("partition", "left", "right"):
                self.assertEqual(row["requested_" + key], "0")
                self.assertEqual(row["returned_" + key], str(expected[key]))
        fresh = invoke(load(saved, "fresh") + 'rs_score(fresh);rs_drop(fresh);objects;', ("--storage", backend))
        self.empty(fresh)
        self.assertEqual([(row["total"], row["ua"]) for row in self.rows(fresh, "rs_score")], [(str(model["best"]["total"]), str(model["best"]["ua"]))])

    def test_three_matched_finite_outcomes(self):
        for swapped, extra, backend in ((False, 0, "chain"), (True, 1, "chain"), (True, 0, "cdra")):
            with self.subTest(swapped=swapped, extra=extra, backend=backend), tempfile.TemporaryDirectory(prefix="ogi-bnb-finite-") as directory:
                self.matched(Path(directory), swapped, extra, backend=backend)

    def test_coarse_slot_reset(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bnb-coarse-") as directory:
            self.matched(Path(directory), True, 1, coarse=True)

    def root_without_cache(self, actual, name, total, ua, parts, derivations):
        row = self.one(actual, "rs_scaffold_optimize_bnb", name)
        expected = dict(mode="prefix_bnb", stop="root_bound", status="complete", outcome="complete", completed="1", optimal="1", improved="0",
                        lower_bound=str(total), upper_bound=str(total), total=str(total), ua=str(ua), gap="0", parts=str(parts),
                        derivations=str(derivations), visited_derivations="1", selected_derivation="0", root_pruned_derivations=str(derivations - 1),
                        fixed_attempts="0", fixed_completed="0", bounds_attempted="0", bounds_completed="0", prefix_pruned_derivations="0",
                        profile_ready="0", profile_options="0", profile_rows="0", profile_payload_bytes="0", profile_capacity_bytes="0", profile_charge_bytes="0",
                        profile_work="0", profile_tiles="0", profile_classes_completed="0", profile_node_class_cells="0", profile_messages_written="0", profile_reads="0",
                        bound_work="0", prefix_trace_rows="0", witness_attempts="0", emission_attempts="0", whole_score_attempts="0", seed_scores_completed="1")
        for key, value in expected.items():
            self.assertEqual(row[key], value, (key, row))
        self.assertEqual(self.rows(actual, "rs_scaffold_prefix", name), [])
        self.phases(row, True)

    def test_all_A_root_no_cache(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bnb-root-") as directory:
            paths, _ = self.files(Path(directory), constant=True)
            actual = invoke(setup(paths) + 'rs_scaffold_optimize_bnb(equal,bank,3,3,0);rs_drop(equal);rs_part_bank_retire(bank);objects;')
            self.empty(actual)
            self.root_without_cache(actual, "equal", 0, 0, 4, 16)

    def test_no_port_root_no_cache(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bnb-empty-") as directory:
            paths, _ = self.files(Path(directory))
            actual = invoke(setup(paths) + 'rs_scaffold_optimize_bnb(empty,bank,100,100,0);rs_drop(empty);rs_part_bank_retire(bank);objects;')
            self.empty(actual)
            self.root_without_cache(actual, "empty", 14, 2, 0, 1)

    def test_public_denials(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bnb-denied-") as directory:
            root = Path(directory)
            paths, _ = self.files(root)
            forbidden = root / "forbidden.pb"
            programs = ("rs_scaffold_optimize_bnb(out,bank,3,3);", "rs_scaffold_optimize_bnb(out,bank,3,3,0,1);",
                        "rs_scaffold_optimize_bnb(out,bank,1+,3,0);", "rs_scaffold_optimize_bnb(out,bank,0,3,0);",
                        "rs_scaffold_optimize_bnb(out,bank,4,3,0);", "rs_scaffold_optimize_bnb(carrier,bank,3,3,0);")
            for index, command in enumerate(programs):
                with self.subTest(index=index):
                    actual = invoke(setup(paths, keep=index == 5) + command + f'rs_checkpoint(out,"{forbidden}");')
                    self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                    self.assertTrue(actual.stderr)
                    for bad in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
                        self.assertNotIn(bad, actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob("forbidden.pb.tmp.*")), [])
                    self.assertEqual(self.rows(actual, "rs_scaffold_optimize_bnb"), [])
                    DENIALS.append(dict(case=index, bank_begun=bool(self.rows(actual, "rs_part_bank_begin")),
                                        bank_adds_completed=len(self.rows(actual, "rs_part_bank_add")), result_published=False))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        MODELS = oracle.verify()
        result = unittest.main(argv=[sys.argv[0]], exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps(dict(case="scaffold-prefix-bnb-CLI", actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              denial_prefixes=DENIALS), sort_keys=True), flush=True)
    sys.exit(status)
