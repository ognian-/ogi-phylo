#!/usr/bin/env python3
"""Dense-authored sparse-row traversal/undo controls through the existing CLI."""
import argparse
import itertools
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import integer, message, native_tree

PARENTS = (0, 1, 2, 3, 4, 4, 3, 2, 1, 9, 9)
REFERENCE = "ACGT" * 4
EVENTS = ((2, 4, 12), (2, 1, 2), (2, 3, 10), (2, 2, 15),
          (3, 1, 1), (3, 5, 8), (3, 2, 6),
          (4, 3, 4), (4, 5, 1), (4, 6, 15),
          (5, 1, 15), (5, 4, 8), (5, 6, 2),
          (6, 1, 2), (6, 1, 1), (6, 1, 15), (6, 7, 15), (6, 7, 4),
          (6, 4, 15), (6, 4, 8), (6, 6, 2), (6, 2, 6))
NAMES = {node: tuple(f"sparse-row-full-{node:02}-{index}" for index in range(count))
         for node, count in ((5, 4), (6, 2), (7, 1), (8, 3), (10, 2), (11, 1))}


def dense_source(reference, parents, events):
    """Dense inheritance and source-ordered last-mask writes, without native APIs."""
    rows = [[1 << "ACGT".index(ref) for ref in reference]]
    for node, parent in enumerate(parents, 1):
        row = list(rows[parent])
        for changed, site, mask in events:
            if changed == node:
                row[site - 1] = mask
        rows.append(row)
    return rows


def encoded(reference, parents, events, names):
    """Native wire records preserve duplicate/unsorted incoming mutation order."""
    rows = dense_source(reference, parents, events)
    out = message(3, b"sparse-row-original-reference") + message(4, reference.encode())
    slots = {}
    for node, parent in enumerate(parents, 1):
        slot = slots.get(parent, 0); slots[parent] = slot + 1
        record = integer(1, node - 1) + integer(2, parent) + integer(3, slot) + integer(4, node)
        current = list(rows[parent])
        for changed, site, mask in events:
            if changed != node:
                continue
            before = next(state for state in range(4) if current[site - 1] & (1 << state))
            mutation = integer(1, site) + integer(2, before)
            for state in range(4):
                if mask & (1 << state):
                    mutation += integer(3, state)
            record += message(5, mutation)
            current[site - 1] = mask
        out += message(1, record)
    for node, full_names in names.items():
        out += message(2, integer(1, node) + b"".join(message(2, name.encode()) for name in full_names))
    return out


def oracle(reference=REFERENCE, parents=PARENTS, events=EVENTS, names=NAMES):
    rows = dense_source(reference, parents, events)
    leaves = [node for node in range(1, len(rows)) if node not in parents]
    logical = [rows[node] for node in leaves for _ in names[node]]
    columns = [(ref, tuple(row[site] for row in logical)) for site, ref in enumerate(reference)]
    unique = {tuple(rows[node]) for node in leaves}
    entries = sum(mask != 1 << "ACGT".index(ref) for row in unique for ref, mask in zip(reference, row))
    active = sum(mask != 1 << "ACGT".index(ref) for node in leaves for ref, mask in zip(reference, rows[node]))
    logical_active = sum(mask != 1 << "ACGT".index(ref) for row in logical for ref, mask in zip(reference, row))
    internal = [node for node in range(1, len(rows)) if node in parents]
    total = ua = 0
    for site, reference_state in enumerate(reference):
        minimum, roots = None, set()
        for assignment in itertools.product(range(4), repeat=len(internal)):
            state = dict(zip(internal, assignment))
            cost = sum(state[parents[node - 1]] != state[node] if node in state else
                       not rows[node][site] & (1 << state[parents[node - 1]])
                       for node in range(2, len(rows)))
            if minimum is None or cost < minimum:
                minimum, roots = cost, set()
            if cost == minimum:
                roots.add(state[1])
        # Inside argmin first, then prefer reference there, then UA closure once.
        closure = "ACGT".index(reference_state) not in roots
        total += minimum + closure; ua += closure
    return {"logical": len(logical), "physical": len(leaves), "payloads": len(unique),
            "sites": len(reference), "classes": len(set(columns)), "entries": entries,
            "active": active, "logical_active": logical_active, "total": total, "ua": ua}


class RsSparseRowsCli(unittest.TestCase):
    def invoke(self, script, flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def successful(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def preparation(self, row, expected, active):
        self.assertEqual(tuple(row[key] for key in ("status", "prepared", "published")), ("ready", "1", "1"))
        self.assertEqual((int(row["logical_leaves"]), int(row["classes"])), (expected["logical"], expected["classes"]))
        self.assertEqual(int(row["observation_row_scan_work"]), 0)
        self.assertGreater(int(row["observation_row_prepare_work"]), 0)
        self.assertEqual(int(row["observation_row_active_entries"]), active)
        self.assertEqual(int(row["observation_entries"]), expected["entries"])
        self.assertEqual(int(row["observation_pattern_entries"]), expected["entries"])
        self.assertGreaterEqual(int(row["observation_row_state_bytes"]), 9 * expected["sites"])
        self.assertGreaterEqual(int(row["observation_work"]), int(row["observation_row_prepare_work"]) + int(row["observation_pattern_work"]))

    def science(self, actual, expected):
        rows = self.rows(actual, "rs_score "); self.assertGreaterEqual(len(rows), 1)
        for row in rows:
            self.assertEqual(tuple(int(row[key]) for key in ("total", "ua", "sites", "classes", "logical_leaves")),
                             tuple(expected[key] for key in ("total", "ua", "sites", "classes", "logical")))
            self.assertEqual((row["completed"], row["prepare_work"]), ("1", "0"))
        self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))

    def test_duplicate_nested_updates_retire_checkpoint_and_reload(self):
        expected = oracle()
        self.assertEqual(tuple(expected[key] for key in ("logical", "physical", "payloads", "entries", "active", "logical_active")), (13, 6, 4, 10, 12, 28))
        with tempfile.TemporaryDirectory(prefix="ogi-sparse-row-retire-") as temporary:
            root = Path(temporary); source = root / "original.pb"
            # Reverse each condensed name list; all comparisons remain full-name based.
            source.write_bytes(encoded(REFERENCE, PARENTS, EVENTS, {n: tuple(reversed(v)) for n, v in NAMES.items()}))
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    with self.subTest(storage=storage, workers=workers):
                        output = root / f"retained-{storage}-{workers}.pb"
                        flags = ("--storage", storage, "--workers", workers)
                        actual = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);drop(raw);'
                            f'rs_score(fold);rs_checkpoint(fold,"{output}");rs_drop(fold);objects;', flags)
                        self.successful(actual); self.science(actual, expected)
                        row = self.rows(actual, "rs_fold ")[0]; self.preparation(row, expected, expected["active"])
                        self.assertEqual((int(row["observation_row_state_updates"]), int(row["observation_row_peak_active"])), (2 * len(EVENTS), 5))
                        self.assertGreater(int(row["observation_row_sort_comparisons"]), 0)
                        cp = self.rows(actual, "rs_checkpoint ")[0]
                        self.assertEqual(tuple(cp[key] for key in ("completed", "verified", "published")), ("1", "1", "1"))
                        self.assertEqual((int(cp["total"]), int(cp["ua"])), (expected["total"], expected["ua"]))
                        fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);'
                                            'rs_score(restored);rs_drop(restored);objects;', flags)
                        self.successful(fresh); self.science(fresh, expected)
                        self.preparation(self.rows(fresh, "rs_fold ")[0], expected, expected["logical_active"])
                        self.assertEqual(list(root.glob(output.name + ".tmp.*")), [])

    def test_empty_snapshots_and_transient_default_removals(self):
        reference = "ACGT" * 64; names = {2: ("empty-a", "empty-b", "empty-c"), 3: ("empty-d", "empty-e")}
        with tempfile.TemporaryDirectory(prefix="ogi-sparse-row-empty-") as temporary:
            source = Path(temporary) / "empty.pb"
            for transient in (False, True):
                events = ((2, 7, 15), (2, 7, 4)) if transient else ()
                source.write_bytes(encoded(reference, (0, 1, 1), events, names))
                actual = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);drop(raw);rs_score(fold);rs_drop(fold);objects;')
                self.successful(actual)
                expected = {"logical": 5, "sites": 256, "classes": 4, "entries": 0, "total": 0, "ua": 0}
                self.science(actual, expected); row = self.rows(actual, "rs_fold ")[0]; self.preparation(row, expected, 0)
                self.assertEqual((int(row["observation_row_state_updates"]), int(row["observation_row_peak_active"])), (2 * len(events), int(transient)))
                self.assertEqual((row["observation_row_sort_comparisons"], row["observation_row_snapshot_bytes"]), ("0", "0"))
                self.assertEqual(int(row["observation_row_active_bytes"]) > 0, transient)

    def test_sparse_pressure_is_physical_leaves_not_condensed_only(self):
        sites, leaves, changed = 8192, 64, 4096
        raw = native_tree("ACGT" * (sites // 4), (0,) + (1,) * leaves, {(1, changed): 15},
                          {node: (f"physical-sparse-original-{node:03}",) for node in range(2, leaves + 2)})
        with tempfile.TemporaryDirectory(prefix="ogi-sparse-physical-pressure-") as temporary:
            source = Path(temporary) / "pressure.pb"; source.write_bytes(raw)
            actual = self.invoke(f'load(raw,"{source}");rs_fold(fold,raw);drop(raw);rs_score(fold);rs_drop(fold);objects;',
                                 ("--storage", "cdra", "--workers", "4"))
            self.successful(actual)
            expected = {"logical": leaves, "sites": sites, "classes": 5, "entries": 1, "total": 0, "ua": 0}
            self.science(actual, expected); row = self.rows(actual, "rs_fold ")[0]; self.preparation(row, expected, leaves)
            self.assertLess(int(row["observation_row_prepare_work"]), 8 * sites)
            self.assertEqual((row["observation_row_state_updates"], row["observation_row_peak_active"], row["observation_row_sort_comparisons"]), ("2", "1", "0"))
            self.assertLess(int(row["observation_pattern_work"]), 32 * sites)

    def test_censors_publish_no_fold_and_exact_work_succeeds(self):
        expected = oracle()
        with tempfile.TemporaryDirectory(prefix="ogi-sparse-row-fences-") as temporary:
            source = Path(temporary) / "original.pb"; source.write_bytes(encoded(REFERENCE, PARENTS, EVENTS, NAMES))
            prefix = f'load(raw,"{source}");rs_fold(fold,raw);'
            full = self.invoke(prefix + 'rs_drop(fold);objects;'); self.successful(full)
            row = self.rows(full, "rs_fold ")[0]; observed, total = int(row["observation_work"]), int(row["prepare_work"])
            for flags in (("--max-node-site-work", str(observed - 1)), ("--max-node-site-work", "1"), ("--output-bytes", "64")):
                failed = self.invoke(prefix + f'load(suffix,"{source}");', flags)
                self.assertEqual(failed.returncode, 1, failed.stderr)
                self.assertIn("committed_commands=1;", failed.stderr)
                self.assertEqual(self.rows(failed, "rs_fold "), [])
                self.assertNotIn("loaded suffix ", failed.stdout)
                self.assertNotIn("ownership imbalance", failed.stderr)
            exact = self.invoke(prefix + 'drop(raw);rs_drop(fold);objects;', ("--max-node-site-work", str(total)))
            self.successful(exact)
            self.assertEqual(tuple(self.rows(exact, "objects ")[-1][key] for key in ("graphs", "folds", "private_owned_bytes")), ("0", "0", "0"))
            self.preparation(self.rows(exact, "rs_fold ")[0], expected, expected["active"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
