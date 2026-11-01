#!/usr/bin/env python3
"""Fixed-scaffold frontend identity, independent finite language and ownership."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_scaffold_oracle as literal

MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(32 * MIB), "--score-bytes", str(16 * MIB),
          "--output-bytes", str(16 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(16 * MIB), "--working-bytes", str(16 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
CALL_MATRIX = {"identity_two_source_orders_backends_plus_fresh_reload": 4,
               "maximal_coarse_and_zero_port_carves": 1, "all_A_equality": 1,
               "malformed_arity_expression_and_bands": 5,
               "namespace_missing_donor_clades_and_bank": 3,
               "output_and_work_caps_with_honest_stage": 2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CENSORS = []


def invoke(source, flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    # Count before launching so exceptions/timeouts preserve attempted calls.
    print(f"scaffold_cli_attempt={CLI_CALLS}", flush=True)
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=60)


def load(path, name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def setup(paths, swapped=False, keep_sources=False):
    a, b = paths[::-1] if swapped else paths
    script = load(a, "carrier") + load(b, "donor")
    script += f'rs_part_bank_begin(bank,carrier,clade("{literal.name(0)}",3),partitioned);'
    script += 'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);'
    if not keep_sources:
        script += 'rs_drop(carrier);rs_drop(donor);'
    return script


class ScaffoldCli(unittest.TestCase):
    @staticmethod
    def rows(actual, tag, name=None):
        rows = []
        prefix = tag + " " + (name + " " if name is not None else "")
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                pairs = [word.split("=", 1) for word in line.split() if "=" in word]
                if len(pairs) != len({k for k, _ in pairs}):
                    raise AssertionError("duplicate output key: " + line)
                rows.append(dict(pairs))
        return rows

    def one(self, actual, tag, name=None):
        rows = self.rows(actual, tag, name)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def empty(self, actual):
        self.success(actual)
        row = self.rows(actual, "objects")[-1]
        for key in ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes"):
            self.assertEqual(row[key], "0", (key, row))

    def files(self, root, constant=False):
        masks = literal.observations(constant=constant)
        paths = (root / "carrier.pb", root / "donor.pb")
        for path, mask in zip(paths, (0, 15)):
            path.write_bytes(literal.encode(literal.display(mask), masks))
        return paths, masks

    def interval(self, actual, name, total, ua, *, count=4, lower=12, classes=2):
        row = self.one(actual, "rs_scaffold_bounds", name)
        expected = dict(status="complete", outcome="complete", scope="fixed_scaffold_closed_part_grammars",
                        carve="resolved_current_maximal_left_to_right", tuple_policy="identity",
                        carrier_normalization="input_order_left_comb", output_normalization="explicit_binary",
                        parts=str(count), classes=str(classes), sites="3", logical_leaves="12",
                        lower_bound=str(lower), upper_bound=str(total), fixed_total=str(total), total=str(total), ua=str(ua),
                        interval_available="1", gap=str(total - lower), count_available="1",
                        domain_complete="1", lower_bound_available="1", fixed_complete="1",
                        requested_identity="1", requested_complete="1", returned_identity="1",
                        witness_verified="1", returned_verified="1", completed="1", published="1",
                        seed_total=str(total), seed_ua=str(ua), seed_verified="1", selected_fresh_verified="0",
                        selected_fresh_total="0", selected_fresh_ua="0", envelope_classes_completed=str(classes),
                        fixed_classes_completed=str(classes), bank_donors="1", trace_completed="1")
        for key, value in expected.items():
            self.assertEqual(row[key], value, (key, row))
        self.assertEqual(row["before_version"], row["after_version"])
        self.assertEqual(int(row["work"]), int(row["carve_work"]) + int(row["kernel_work"]) + int(row["control_work"]))
        self.assertEqual(int(row["kernel_work"]), sum(int(row[key]) for key in
                         ("binding_work", "compile_work", "seed_work", "envelope_work", "fixed_work", "selected_work", "kernel_control_work")))
        self.assertLessEqual(int(row["verification_work_subset"]), int(row["seed_work"]) + int(row["selected_work"]))
        self.assertEqual(row["equal_bounds"], str(int(lower == total)))
        return row

    def test_identity_source_order_and_owned_reload(self):
        for backend, swapped in (("chain", False), ("cdra", True)):
            with self.subTest(backend=backend, swapped=swapped), tempfile.TemporaryDirectory(prefix="ogi-scaffold-cli-") as directory:
                root = Path(directory)
                paths, masks = self.files(root)
                saved = root / "owned.pb"
                total, ua = (14, 2) if swapped else (13, 1)
                actual = invoke(setup(paths, swapped) + 'const bound=1+2;rs_scaffold_bounds(owned,bank,bound,bound);'
                                + 'rs_part_bank_retire(bank);rs_score(owned);'
                                + f'rs_checkpoint(owned,"{saved}");rs_drop(owned);objects;', ("--storage", backend))
                self.empty(actual)
                self.interval(actual, "owned", total, ua)
                parts = self.rows(actual, "rs_scaffold_part", "owned")
                partitions = self.rows(actual, "rs_scaffold_partition", "owned")
                self.assertEqual((len(parts), len(partitions)), (4, 8))
                self.assertEqual([int(row["index"]) for row in parts], list(range(4)))
                for p, row in enumerate(parts):
                    self.assertEqual((row["part_leaves"], row["partition_begin"], row["partition_count"], row["derivations"]),
                                     ("3", str(2 * p), "2", "2"))
                    for key in ("requested_partition", "requested_left", "requested_right", "returned_partition", "returned_left", "returned_right"):
                        self.assertEqual(row[key], "0")
                    for partition in range(2):
                        entry = partitions[2 * p + partition]
                        donor = bool(partition) ^ swapped
                        self.assertEqual((entry["part"], entry["index"], entry["left_leaves"], entry["right_leaves"],
                                          entry["left_options"], entry["right_options"], entry["derivation_offset"], entry["derivations"]),
                                         (str(p), str(partition), "1" if donor else "2", "2" if donor else "1", "1", "1", str(partition), "1"))
                # Duplicate checked whole donor contributes no new language.
                adds = self.rows(actual, "rs_part_bank_add")
                self.assertEqual([row["changed"] for row in adds], ["1", "0"])
                scores = self.rows(actual, "rs_score")
                self.assertEqual([(row["total"], row["ua"]) for row in scores], [(str(total), str(ua))])
                tree, actual_masks = literal.decode(saved.read_bytes())
                self.assertEqual((tree, actual_masks), (literal.display(15 if swapped else 0), masks))
                self.assertEqual((literal.score(tree, actual_masks)["total"], literal.score(tree, actual_masks)["ua"]), (total, ua))
                fresh = invoke(load(saved, "fresh") + 'rs_score(fresh);rs_drop(fresh);objects;', ("--storage", backend))
                self.empty(fresh)
                self.assertEqual([(row["total"], row["ua"]) for row in self.rows(fresh, "rs_score")], [(str(total), str(ua))])

    def test_maximal_carve_and_zero_port(self):
        with tempfile.TemporaryDirectory(prefix="ogi-scaffold-carve-") as directory:
            paths, _ = self.files(Path(directory))
            actual = invoke(setup(paths) + 'rs_scaffold_bounds(coarse,bank,2,12);rs_drop(coarse);'
                            + 'rs_scaffold_bounds(empty,bank,100,100);rs_drop(empty);rs_part_bank_retire(bank);objects;')
            self.empty(actual)
            self.interval(actual, "coarse", 13, 1, count=2)
            self.assertEqual([row["part_leaves"] for row in self.rows(actual, "rs_scaffold_part", "coarse")], ["6", "6"])
            row = self.interval(actual, "empty", 13, 1, count=0, lower=13)
            self.assertEqual((row["no_ports"], row["derivations"]), ("1", "1"))
            self.assertEqual(self.rows(actual, "rs_scaffold_part", "empty"), [])
            self.assertEqual(self.rows(actual, "rs_scaffold_partition", "empty"), [])

    def test_all_A_equality(self):
        with tempfile.TemporaryDirectory(prefix="ogi-scaffold-equal-") as directory:
            paths, _ = self.files(Path(directory), constant=True)
            actual = invoke(setup(paths) + 'rs_scaffold_bounds(equal,bank,3,3);rs_drop(equal);rs_part_bank_retire(bank);objects;')
            self.empty(actual)
            self.interval(actual, "equal", 0, 0, lower=0, classes=1)

    def test_invalid_and_censored_prefixes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-scaffold-denied-") as directory:
            root = Path(directory)
            paths, _ = self.files(root)
            forbidden = root / "forbidden.pb"
            syntax = ("rs_scaffold_bounds(out,bank,3);", "rs_scaffold_bounds(out,bank,3,3,3);",
                      "rs_scaffold_bounds(out,bank,1+,3);", "rs_scaffold_bounds(out,bank,0,3);",
                      "rs_scaffold_bounds(out,bank,4,3);")
            cases = [(f"syntax-{i}", setup(paths), command, ()) for i, command in enumerate(syntax)]
            cases += [("occupied", setup(paths, keep_sources=True), "rs_scaffold_bounds(carrier,bank,3,3);", ()),
                      ("missing-complete-donor-port", setup(paths), "rs_scaffold_bounds(out,bank,2,2);", ()),
                      ("unknown-bank", setup(paths), "rs_scaffold_bounds(out,absent,3,3);", ()),
                      ("output-cap", setup(paths), "rs_scaffold_bounds(out,bank,3,3);", ("--output-bytes", "1")),
                      ("work-cap", setup(paths), "rs_scaffold_bounds(out,bank,3,3);", ("--max-node-site-work", "1"))]
            for label, prefix, command, flags in cases:
                with self.subTest(case=label):
                    actual = invoke(prefix + command + f'rs_checkpoint(out,"{forbidden}");', flags)
                    self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                    self.assertTrue(actual.stderr)
                    for problem in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
                        self.assertNotIn(problem, actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob("forbidden.pb.tmp.*")), [])
                    self.assertEqual(self.rows(actual, "rs_scaffold_bounds"), [])
                    CENSORS.append(dict(case=label, bank_begun=bool(self.rows(actual, "rs_part_bank_begin")),
                                        bank_adds_completed=len(self.rows(actual, "rs_part_bank_add")), result_published=False))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        # Expectations are fully established before the first native child.
        literal.verify_literals()
        result = unittest.main(argv=[sys.argv[0]], exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps(dict(case="scaffold-frontend-cli", actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              censor_prefixes=CENSORS), sort_keys=True), flush=True)
    sys.exit(status)
