#!/usr/bin/env python3
"""Synthetic original-observation RS CLI controls; no external datasets."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS


def varint(value):
    result = bytearray()
    while value >= 128:
        result.append((value & 127) | 128)
        value >>= 7
    result.append(value)
    return bytes(result)


def integer(field, value):
    return varint(field << 3) + varint(value)


def message(field, value):
    return varint((field << 3) | 2) + varint(len(value)) + value


def native_tree(reference, parents, overrides, names):
    """Encode raw edge masks, including explicit four-state missing values."""
    original = [1 << {"A": 0, "C": 1, "G": 2, "T": 3}.get(c, 0)
                for c in reference]
    masks = [original]
    result = message(3, b"synthetic-rs-stage1") + message(4, reference.encode("ascii"))
    slots = {}
    for child, parent in enumerate(parents, 1):
        slot = slots.get(parent, 0)
        slots[parent] = slot + 1
        record = (integer(1, child - 1) + integer(2, parent) +
                  integer(3, slot) + integer(4, child))
        inherited = list(masks[parent])
        for site in range(1, len(reference) + 1):
            if (child, site) not in overrides:
                continue
            mask = overrides[child, site]
            before = next(s for s in range(4) if inherited[site - 1] & (1 << s))
            mutation = integer(1, site) + integer(2, before)
            for state in range(4):
                if mask & (1 << state):
                    mutation += integer(3, state)
            record += message(5, mutation)
            if mask:
                inherited[site - 1] = mask
        masks.append(inherited)
        result += message(1, record)
    for node, full_names in names.items():
        record = integer(1, node)
        for name in full_names:
            record += message(2, name.encode("ascii"))
        result += message(2, record)
    return result


def class_fixture():
    # Columns 1/3 coincide. Column 2 shares their observations but changes UA.
    # Column 6 is ambiguous {C,G}; all condensed logical names remain present.
    masks = (1, 1, 1, 2, 4, 6)
    return native_tree("ACAAGA", (0, 1, 1),
                       {(node, site): mask for node in (2, 3)
                        for site, mask in enumerate(masks, 1)},
                       {2: ("same-prefix-full-leaf-one", "same-prefix-full-leaf-two"),
                        3: ("same-prefix-full-leaf-three",)})


def inherited_fixture():
    # Absent descendant records inherit both ancestral masks, rather than
    # reverting to A or selecting the legacy first allele.
    return native_tree("AAA", (0, 1, 2, 2, 1),
                       {(1, 1): 6, (1, 2): 3, (4, 1): 8, (5, 2): 4},
                       {3: ("left",), 4: ("middle",), 5: ("right",)})


class RsScoreCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_full_names_masks_reference_keys_and_old_stats_family(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-class-cli-") as temporary:
            fixture = Path(temporary) / "classes.pb"
            fixture.write_bytes(class_fixture())
            source = (f'load(source,"{fixture}");objects;rs_score(source);'
                      'stats(source);rs_score(source);objects;drop(source);objects;quit;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    actual = self.invoke(source, ("--storage", storage, "--workers", workers))
                    with self.subTest(storage=storage, workers=workers):
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                        rows = self.rows(actual, "rs_score ")
                        self.assertEqual(len(rows), 2, actual.stdout)
                        for row in rows:
                            expected = {"policy": "native_multiway", "status": "complete",
                                        "total": "3", "ua": "3", "logical_leaves": "3",
                                        "physical_leaves": "2", "payloads": "1", "sites": "6",
                                        "classes": "5"}
                            self.assertEqual({key: row[key] for key in expected}, expected)
                            self.assertGreater(int(row["prepare_work"]), 0)
                            self.assertGreater(int(row["score_work"]), 0)
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([row["graphs"] for row in inventory], ["1", "1", "0"])
                        self.assertEqual(inventory[0]["owned_bytes"], inventory[1]["owned_bytes"])
                        self.assertEqual([row["loads"] for row in inventory], ["1", "1", "1"])
                        self.assertEqual(len(self.rows(actual, "stats ")), 1, actual.stdout)

    def test_inheritance_and_ua_edge_are_scored_once(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-inherit-cli-") as temporary:
            fixture = Path(temporary) / "inherited.pb"
            fixture.write_bytes(inherited_fixture())
            for workers in ("1", "4"):
                actual = self.invoke(f'load(source,"{fixture}");rs_score(source);drop(source);',
                                     ("--workers", workers))
                self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                rows = self.rows(actual, "rs_score ")
                self.assertEqual(len(rows), 1, actual.stdout)
                self.assertEqual(tuple(rows[0][key] for key in ("total", "ua", "logical_leaves", "sites")),
                                 ("3", "1", "3", "3"))

    def test_check_only_and_shape_failures_have_no_runtime_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-check-cli-") as temporary:
            script = Path(temporary) / "query.l3"
            for source in ("rs_score(absent);", "stats(absent);rs_score(absent);", "rs_score(\nabsent\n);"):
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for bad in ("rs_score();", "rs_score(a,b);", "rs_score(1);", "rs_score((a));", "rs_score(a,);", "rs_score a;"):
                script.write_text("help;" + bad, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)

    def test_missing_derived_invalid_and_incomplete_queries_stop_the_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-failure-cli-") as temporary:
            root = Path(temporary)
            regular = root / "regular.pb"
            regular.write_bytes(class_fixture())
            suffix = root / "suffix-must-not-run.pb"
            cases = [("missing", regular, "rs_score(absent);", (), 1),
                     ("work_limit", regular, "rs_score(source);", ("--max-node-site-work", "1"), 1),
                     ("derived", regular, "sample(tree,source,1979,0);rs_score(tree);", (), 2)]
            duplicates = root / "duplicates.pb"
            duplicates.write_bytes(native_tree("A", (0, 1, 1), {}, {2: ("duplicate",), 3: ("duplicate",)}))
            nonreference = root / "unknown-reference.pb"
            nonreference.write_bytes(native_tree("N", (0, 1, 1), {}, {2: ("left",), 3: ("right",)}))
            empty = root / "empty-alleles.pb"
            empty.write_bytes(native_tree("A", (0, 1, 1), {(2, 1): 0}, {2: ("left",), 3: ("right",)}))
            for name, path in (("duplicates", duplicates), ("unsupported_reference", nonreference), ("empty_alleles", empty)):
                cases.append((name, path, "rs_score(source);", (), 1))
            for name, path, operation, flags, committed in cases:
                actual = self.invoke(f'load(source,"{path}");{operation}save(source,"{suffix}");', flags)
                with self.subTest(case=name):
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertIn(f"committed_commands={committed};", actual.stderr)
                    self.assertEqual(self.rows(actual, "rs_score "), [], actual.stdout)
                    self.assertFalse(suffix.exists())
                    self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
