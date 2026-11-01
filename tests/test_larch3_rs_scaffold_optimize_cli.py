#!/usr/bin/env python3
"""Owned coherent scaffold search against held independent sixteen-whole truth."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_scaffold_optimize_oracle as oracle

fixed = oracle.fixed
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(32 * MIB), "--score-bytes", str(16 * MIB),
          "--output-bytes", str(16 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(16 * MIB), "--working-bytes", str(16 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
CALL_MATRIX = {"three_finite_outcomes_plus_owned_fresh_reloads": 6,
               "coarse_slot_product_and_no_port_root": 1, "all_A_root_equality": 1,
               "malformed_arity_expression_and_bands": 5,
               "namespace_and_missing_bank": 2, "work_cap_honest_prefix": 1}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CENSORS = []


def invoke(source, flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    print(f"scaffold_optimize_cli_attempt={CLI_CALLS}", flush=True)
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=60)


def load(path, name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def setup(paths, swapped=True, keep=False):
    a, b = paths[::-1] if swapped else paths
    source = load(a, "carrier") + load(b, "donor")
    source += f'rs_part_bank_begin(bank,carrier,clade("{fixed.name(0)}",3),partitioned);'
    source += 'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);'
    return source if keep else source + 'rs_drop(carrier);rs_drop(donor);'


class OptimizeCli(unittest.TestCase):
    @staticmethod
    def rows(actual, tag, name=None):
        prefix = tag + " " + (name + " " if name is not None else "")
        found = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                pairs = [word.split("=", 1) for word in line.split() if "=" in word]
                if len(pairs) != len({k for k, _ in pairs}):
                    raise AssertionError("duplicate scientific/report key: " + line)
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
        masks = fixed.observations(constant=constant)
        paths = (root / "carrier.pb", root / "donor.pb")
        for path, bits in zip(paths, (0, 15)):
            path.write_bytes(fixed.encode(fixed.display(bits), masks))
        return paths, masks

    def phases(self, row):
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("carve_work", "kernel_work", "control_work")))
        self.assertEqual(int(row["kernel_work"]), sum(int(row[key]) for key in ("initial_work", "setup_work", "kernel_control_work", "fixed_work", "witness_work")))
        self.assertLessEqual(int(row["verification_work_subset"]), int(row["initial_seed_work"]) + int(row["initial_selected_work"]) + int(row["witness_work"]))
        self.assertEqual(row["before_version"], row["after_version"])

    def summary(self, actual, name, model, extra, parts=4):
        row = self.one(actual, "rs_scaffold_optimize", name)
        best, initial = model["best"], model["initial"]
        expected = dict(scope="fixed_scaffold_closed_part_grammars", traversal="lexicographic_coherent_tuples",
                        pruning="root_bound_only", carve="resolved_current_maximal_left_to_right",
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
                        parts=str(parts), classes="2", sites="3", logical_leaves="12", bank_donors="1", source_count="1",
                        derivations="16", count_available="1", visited_derivations=str(model["visited"]), visited_count_available="1",
                        selected_derivation=str(best["ordinal"]), selected_derivation_available="1", root_pruned_derivations="0",
                        fixed_attempts=str(model["fixed"]), fixed_completed=str(model["fixed"]), fixed_classes_completed=str(2 * model["fixed"]),
                        fixed_tiles=str(model["fixed"]), provisional_gains=str(model["provisional_gains"]), max_extra_witnesses=str(extra),
                        witness_attempts=str(model["witnesses"]), emission_attempts=str(model["witnesses"]), emissions_completed=str(model["witnesses"]),
                        whole_score_attempts=str(model["witnesses"]), whole_scores_completed=str(model["witnesses"]),
                        seed_emission_attempts="1", seed_emissions_completed="1", seed_score_attempts="1", seed_scores_completed="1", trace_completed="1")
        for key, value in expected.items():
            self.assertEqual(row[key], value, (key, row))
        self.phases(row)
        return row

    def test_finite_outcomes_and_owned_reload(self):
        cases = (("chain", True, 1), ("cdra", True, 0), ("chain", False, 0))
        for backend, swapped, extra in cases:
            with self.subTest(backend=backend, swapped=swapped, extra=extra), tempfile.TemporaryDirectory(prefix="ogi-optimize-cli-") as directory:
                root = Path(directory)
                paths, masks = self.files(root)
                model = MODELS[swapped, extra]
                saved = root / "owned.pb"
                actual = invoke(setup(paths, swapped) + f'const n=1+2;const extra={extra};rs_scaffold_optimize(owned,bank,n,n,extra);'
                                + 'rs_part_bank_retire(bank);rs_score(owned);'
                                + f'rs_checkpoint(owned,"{saved}");rs_drop(owned);objects;', ("--storage", backend))
                self.empty(actual)
                self.summary(actual, "owned", model, extra)
                part_rows = self.rows(actual, "rs_scaffold_part", "owned")
                self.assertEqual(len(part_rows), 4)
                for p, row in enumerate(part_rows):
                    self.assertEqual((row["index"], row["part_leaves"], row["partition_count"], row["derivations"]), (str(p), "3", "2", "2"))
                    for key in ("requested_partition", "requested_left", "requested_right", "returned_left", "returned_right"):
                        self.assertEqual(row[key], "0")
                    self.assertEqual(row["returned_partition"], str(int(bool(model["witnesses"]))))
                self.assertEqual(len(self.rows(actual, "rs_scaffold_partition", "owned")), 8)
                self.assertEqual([row["changed"] for row in self.rows(actual, "rs_part_bank_add")], ["1", "0"])
                best = model["best"]
                self.assertEqual([(row["total"], row["ua"]) for row in self.rows(actual, "rs_score")], [(str(best["total"]), str(best["ua"]))])
                self.assertEqual(fixed.decode(saved.read_bytes()), (best["tree"], masks))
                fresh = invoke(load(saved, "fresh") + 'rs_score(fresh);rs_drop(fresh);objects;', ("--storage", backend))
                self.empty(fresh)
                self.assertEqual([(row["total"], row["ua"]) for row in self.rows(fresh, "rs_score")], [(str(best["total"]), str(best["ua"]))])

    def test_coarse_and_no_ports(self):
        with tempfile.TemporaryDirectory(prefix="ogi-optimize-coarse-") as directory:
            paths, _ = self.files(Path(directory))
            actual = invoke(setup(paths) + 'rs_scaffold_optimize(coarse,bank,2,12,1);rs_drop(coarse);'
                            + 'rs_scaffold_optimize(empty,bank,100,100,0);rs_drop(empty);rs_part_bank_retire(bank);objects;')
            self.empty(actual)
            self.summary(actual, "coarse", MODELS[True, 1], 1, parts=2)
            coarse = self.rows(actual, "rs_scaffold_part", "coarse")
            self.assertEqual(len(coarse), 2)
            self.assertEqual([(r["part_leaves"], r["partition_count"], r["derivations"], r["returned_partition"], r["returned_left"], r["returned_right"]) for r in coarse], [("6", "1", "4", "0", "1", "1")] * 2)
            row = self.one(actual, "rs_scaffold_optimize", "empty")
            self.assertEqual(tuple(row[k] for k in ("stop", "parts", "no_ports", "lower_bound", "upper_bound", "ua", "fixed_attempts", "whole_score_attempts", "optimal")),
                             ("root_bound", "0", "1", "14", "14", "2", "0", "0", "1"))
            self.phases(row)

    def test_all_A_root_bound(self):
        with tempfile.TemporaryDirectory(prefix="ogi-optimize-root-") as directory:
            paths, _ = self.files(Path(directory), constant=True)
            actual = invoke(setup(paths) + 'rs_scaffold_optimize(equal,bank,3,3,0);rs_drop(equal);rs_part_bank_retire(bank);objects;')
            self.empty(actual)
            row = self.one(actual, "rs_scaffold_optimize", "equal")
            for key in ("lower_bound", "upper_bound", "total", "ua", "gap", "fixed_attempts", "fixed_completed", "witness_attempts", "whole_score_attempts"):
                self.assertEqual(row[key], "0")
            self.assertEqual(tuple(row[k] for k in ("stop", "classes", "visited_derivations", "root_pruned_derivations", "root_pruned_count_available", "seed_scores_completed", "completed", "optimal")),
                             ("root_bound", "1", "1", "15", "1", "1", "1", "1"))
            self.phases(row)

    def test_public_denials_and_censor_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-optimize-denied-") as directory:
            root = Path(directory)
            paths, _ = self.files(root)
            forbidden = root / "forbidden.pb"
            invalid = ("rs_scaffold_optimize(out,bank,3,3);", "rs_scaffold_optimize(out,bank,3,3,0,1);",
                       "rs_scaffold_optimize(out,bank,1+,3,0);", "rs_scaffold_optimize(out,bank,0,3,0);", "rs_scaffold_optimize(out,bank,4,3,0);")
            cases = [(f"shape-or-band-{i}", setup(paths), command, ()) for i, command in enumerate(invalid)]
            cases += [("occupied", setup(paths, keep=True), "rs_scaffold_optimize(carrier,bank,3,3,0);", ()),
                      ("missing-bank", setup(paths), "rs_scaffold_optimize(out,absent,3,3,0);", ()),
                      ("work-cap", setup(paths), "rs_scaffold_optimize(out,bank,3,3,1);", ("--max-node-site-work", "1"))]
            for label, prefix, command, flags in cases:
                with self.subTest(case=label):
                    actual = invoke(prefix + command + f'rs_checkpoint(out,"{forbidden}");', flags)
                    self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                    self.assertTrue(actual.stderr)
                    for bad in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
                        self.assertNotIn(bad, actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob("forbidden.pb.tmp.*")), [])
                    self.assertEqual(self.rows(actual, "rs_scaffold_optimize"), [])
                    CENSORS.append(dict(case=label, bank_begun=bool(self.rows(actual, "rs_part_bank_begin")),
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
        print(json.dumps(dict(case="scaffold-optimize-CLI", actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              censor_prefixes=CENSORS), sort_keys=True), flush=True)
    sys.exit(status)
