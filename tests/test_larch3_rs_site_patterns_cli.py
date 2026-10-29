#!/usr/bin/env python3
"""Exact sparse observation patterns through existing authored RS commands."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import native_tree


def classes(reference, physical_rows, multiplicities):
    """Independent dense logical columns; no hashes, sparse events or native API."""
    logical = [row for row, count in zip(physical_rows, multiplicities) for _ in range(count)]
    found = {}
    for site, ref in enumerate(reference):
        key = (ref, tuple(row[site] for row in logical))
        found[key] = found.get(key, 0) + 1
    unique = set(tuple(row) for row in physical_rows)
    entries = sum(mask != 1 << ref for row in unique for mask, ref in zip(row, reference))
    return len(found), entries


def all_masks_fixture():
    refs = [ref for ref in range(4) for _ in range(15)]
    masks = list(range(1, 16)) * 4
    names = ("complete-name-z", "complete-name-a", "complete-name-y", "complete-name-b")
    return native_tree("".join("ACGT"[ref] for ref in refs), (0,),
                       {(1, site): mask for site, mask in enumerate(masks, 1)}, {1: names})


def directed_fixture(reverse=False):
    refs = [0, 0, 0, 1, 0, 0, 0, 0]
    a, b = [2, 1, 2, 2, 1, 1, 4, 1], [1, 2, 2, 2, 1, 1, 1, 4]
    rows = [b, a] if reverse else [a, b]
    names = {2: ("original-name-b" if reverse else "original-name-a",),
             3: ("original-name-a" if reverse else "original-name-b",)}
    return native_tree("".join("ACGT"[ref] for ref in refs), (0, 1, 1),
                       {(node, site): mask for node, row in zip((2, 3), rows)
                        for site, mask in enumerate(row, 1)}, names)


class RsSitePatternsCli(unittest.TestCase):
    def invoke(self, source, flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def successful(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def metrics(self, row, *, sites, logical, physical, entries, count):
        self.assertEqual((row["status"], row["classes"], row["logical_leaves"], row["published"]),
                         ("ready", str(count), str(logical), "1"))
        self.assertEqual(int(row["observation_row_scan_work"]), 0)
        self.assertGreater(int(row["observation_row_prepare_work"]), 0)
        self.assertEqual(int(row["observation_pattern_entries"]), entries)
        self.assertEqual(int(row["observation_entries"]), entries)
        self.assertGreater(int(row["observation_pattern_work"]), 0)
        self.assertGreaterEqual(int(row["observation_pattern_probes"]), sites)
        self.assertGreater(int(row["observation_pattern_scratch_bytes"]), 0)
        self.assertGreaterEqual(int(row["observation_work"]),
                                int(row["observation_row_prepare_work"]) + int(row["observation_pattern_work"]))

    def test_all_masks_reference_keys_retire_and_reload_in_fresh_process(self):
        refs = [ref for ref in range(4) for _ in range(15)]
        self.assertEqual(classes(refs, [list(range(1, 16)) * 4], [4]), (60, 56))
        with tempfile.TemporaryDirectory(prefix="ogi-sparse-patterns-") as temporary:
            root = Path(temporary); source = root / "source.pb"; source.write_bytes(all_masks_fixture())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    with self.subTest(storage=storage, workers=workers):
                        output = root / f"checkpoint-{storage}-{workers}.pb"
                        flags = ("--storage", storage, "--workers", workers)
                        actual = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);rs_score(fold);'
                            f'drop(raw);rs_score(fold);rs_checkpoint(fold,"{output}");rs_drop(fold);objects;', flags)
                        self.successful(actual); rows = self.rows(actual, "rs_fold "); self.assertEqual(len(rows), 1)
                        self.metrics(rows[0], sites=60, logical=4, physical=1, entries=56, count=60)
                        self.assertEqual([(r["total"], r["ua"], r["classes"]) for r in self.rows(actual, "rs_score ")],
                                         [("28", "28", "60"), ("28", "28", "60")])
                        checkpoints = self.rows(actual, "rs_checkpoint "); self.assertEqual(len(checkpoints), 1)
                        self.assertEqual(tuple(checkpoints[0][key] for key in ("completed", "verified", "published", "total", "ua")),
                                         ("1", "1", "1", "28", "28"))
                        self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))
                        fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);'
                                            'rs_score(restored);rs_drop(restored);objects;', flags)
                        self.successful(fresh); fresh_rows = self.rows(fresh, "rs_fold "); self.assertEqual(len(fresh_rows), 1)
                        self.metrics(fresh_rows[0], sites=60, logical=4, physical=4, entries=56, count=60)
                        self.assertEqual([(r["total"], r["ua"]) for r in self.rows(fresh, "rs_score ")], [("28", "28")])
                        self.assertEqual(tuple(self.rows(fresh, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))
                        self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_swapped_payload_histograms_and_references_are_distinct(self):
        refs = [0, 0, 0, 1, 0, 0, 0, 0]
        masks = [[2, 1, 2, 2, 1, 1, 4, 1], [1, 2, 2, 2, 1, 1, 1, 4]]
        self.assertEqual(classes(refs, masks, [1, 1]), (7, 6))
        with tempfile.TemporaryDirectory(prefix="ogi-pattern-columns-") as temporary:
            fixture = Path(temporary) / "columns.pb"
            for reverse in (False, True):
                fixture.write_bytes(directed_fixture(reverse))
                actual = self.invoke(f'load(raw,"{fixture}");rs_fold(fold,raw);drop(raw);rs_score(fold);'
                                     'rs_drop(fold);objects;', ("--workers", "4"))
                self.successful(actual); rows = self.rows(actual, "rs_fold "); self.assertEqual(len(rows), 1)
                self.metrics(rows[0], sites=8, logical=2, physical=2, entries=6, count=7)
                self.assertEqual([(r["total"], r["ua"]) for r in self.rows(actual, "rs_score ")], [("5", "1")])

    def test_sparse_pressure_has_separate_row_and_class_cost(self):
        sites, leaves, changed = 8192, 96, 4096
        raw = native_tree("ACGT" * (sites // 4), (0,), {(1, changed): 15},
                          {1: tuple(f"sparse-condensed-original-{leaf:03}" for leaf in range(leaves))})
        with tempfile.TemporaryDirectory(prefix="ogi-pattern-pressure-") as temporary:
            source = Path(temporary) / "sparse.pb"; source.write_bytes(raw)
            actual = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);drop(raw);rs_score(fold);'
                                 'rs_drop(fold);objects;', ("--workers", "4"))
            self.successful(actual); rows = self.rows(actual, "rs_fold "); self.assertEqual(len(rows), 1)
            self.metrics(rows[0], sites=sites, logical=leaves, physical=1, entries=1, count=5)
            self.assertLess(int(rows[0]["observation_row_prepare_work"]), 4 * sites)
            self.assertLess(int(rows[0]["observation_pattern_work"]), 32 * sites)
            self.assertLess(int(rows[0]["observation_pattern_scratch_bytes"]), leaves * sites)
            self.assertEqual([(r["total"], r["ua"], r["classes"]) for r in self.rows(actual, "rs_score ")], [("0", "0", "5")])
            self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))

    def test_censored_observation_preparation_publishes_no_fold_or_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pattern-limits-") as temporary:
            source = Path(temporary) / "columns.pb"; source.write_bytes(directed_fixture())
            complete = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);rs_drop(fold);objects;')
            self.successful(complete); row = self.rows(complete, "rs_fold ")[0]
            observation_work, total_work = int(row["observation_work"]), int(row["prepare_work"])
            self.assertGreater(observation_work, 1); self.assertGreaterEqual(total_work, observation_work)
            suffix = f'load(suffix,"{source}");'
            for flags in (("--max-node-site-work", str(observation_work - 1)),
                          ("--max-node-site-work", "1"), ("--output-bytes", "64")):
                failed = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);' + suffix, flags)
                self.assertEqual(failed.returncode, 1, failed.stderr)
                self.assertIn("committed_commands=1;", failed.stderr)
                self.assertEqual(self.rows(failed, "rs_fold "), [])
                self.assertNotIn("loaded suffix ", failed.stdout)
                self.assertNotIn("ownership imbalance", failed.stderr)
            exact = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);rs_drop(fold);objects;',
                                ("--max-node-site-work", str(total_work)))
            self.successful(exact); self.metrics(self.rows(exact, "rs_fold ")[0], sites=8, logical=2,
                                                physical=2, entries=6, count=7)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
