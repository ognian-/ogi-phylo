#!/usr/bin/env python3
"""Cumulative SPR descent, verified retained stops and independent endpoints."""
import argparse
from functools import lru_cache
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded, objective
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_spr_sweep_cli import NONE, clades, named, neighborhood

SOURCE = ((("a", "b"), "c"), (("d", "e"), "f"))
FIRST = (("b", ("c", "a")), (("d", "e"), "f"))
FINAL = (("b", ("c", "a")), ("e", ("f", "d")))
WORK = 1000000000


def data():
    # Two disjoint desired cherries require two accepted moves. The first
    # pattern has weight two; the last ambiguous column contributes one UA
    # independently of topology, making saved nonzero UA observable.
    columns = [(2, 1, 2, 1, 1, 1)] * 2 + [(1, 1, 1, 2, 1, 2), (3, 1, 1, 1, 1, 1)]
    return "AAAC", [[column[leaf] for column in columns] for leaf in range(6)]


@lru_cache(maxsize=1)
def independent_trajectory():
    """Tuple surgery + full endpoint-state assignment, only at test runtime."""
    reference, masks = data()
    tree, steps = SOURCE, []
    for _ in range(4):
        current = neighborhood(tree, reference, masks)
        steps.append(current)
        if current["cut"] == NONE:
            return tuple(steps)
        tree = current["tree"]
    raise AssertionError("authored tiny fixture did not reach its fresh plateau")


class RsSprDescentCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS,
                               "--max-node-site-work", str(WORK), *flags],
                              input=script, text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def row(self, actual, prefix):
        rows = self.rows(actual, prefix)
        self.assertEqual(len(rows), 1, actual.stdout)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def prefix(source):
        return f'load(raw,"{source}");rs_fold_input(carrier,raw);drop(raw);'

    def full_score(self, actual, prefix, total, ua):
        row = self.row(actual, prefix)
        reference, masks = data()
        payloads = {tuple(values) for values in masks}
        entries = sum(value != (1 << "ACGT".index(reference[site]))
                      for values in payloads for site, value in enumerate(values))
        self.assertEqual((len(payloads), entries), (4, 9))
        wanted = {"status": "complete", "completed": "1", "total": str(total), "ua": str(ua),
                  "classes": "3", "sites": "4", "logical_leaves": "6", "physical_leaves": "6",
                  "payloads": str(len(payloads)), "observation_entries": str(entries)}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        return row

    def checkpoint(self, actual, path, total, ua, expected_tree):
        row = self.row(actual, "rs_checkpoint winner ")
        wanted = {"status": "complete", "completed": "1", "verified": "1", "published": "1",
                  "total": str(total), "ua": str(ua), "verified_total": str(total), "verified_ua": str(ua),
                  "source_score_completed": "1", "reload_score_completed": "1", "compatibility_completed": "1",
                  "observations_compatible": "1", "topology": "explicit_binary", "normalization": "explicit_binary",
                  "reload_normalization": "input_order_left_comb", "writer_limit_bytes": "65552",
                  "writer_peak_bytes": "65552", "writer_current_bytes": "0",
                  "reload_graph_current_bytes": "0", "reload_fold_current_bytes": "0", "query_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(row["encoded_bytes"], row["bytes_written"])
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        reference, masks = data()
        ref, identity, observations, tree = wire_checkpoint(path)
        self.assertEqual((ref, identity, observations),
                         (reference.encode(), b"synthetic-rs-stage1",
                          {named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(masks)}))
        self.assertEqual(clades(tree), clades(named(expected_tree)))
        # Independently score the decoded endpoint through complete allowed
        # terminal/state assignments, rather than accepting emitted totals.
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(child) for child in part)
        self.assertEqual(objective(unname(tree), reference, masks), (total, ua))
        return tree

    def fresh_reload(self, path, total, ua, flags=()):
        actual = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(restored,raw);drop(raw);'
                             'rs_score(restored);rs_drop(restored);objects;', flags)
        self.retired(actual)
        self.full_score(actual, "rs_score raw ", total, ua)
        self.full_score(actual, "rs_score restored ", total, ua)
        return actual

    def descent(self, actual, outcome, total, improvements, attempted, completed,
                stop="none", cap=WORK):
        row = self.row(actual, "rs_spr_descent winner ")
        complete = outcome in ("plateau", "no_eligible")
        budget = (1 if improvements % 2 else 2) if improvements else 0
        wanted = {"status": "complete" if complete else "incomplete", "outcome": outcome, "stop": stop,
                  "scope": "full_legal_rooted_binary_spr", "total": str(total), "ua": "1",
                  "seed_total": "7", "seed_ua": "1", "seed_verified": "1", "prepared": "1",
                  "retained": "1", "retained_is_seed": str(int(not improvements)), "retained_budget": str(budget),
                  "completed": str(int(complete)), "plateau": str(int(outcome == "plateau")), "no_eligible": "0",
                  "cancelled": "0", "nodes": "11", "classes": "3", "sites": "4", "logical_leaves": "6",
                  "improvements": str(improvements), "sweeps_attempted": str(attempted),
                  "sweeps_completed": str(completed), "published": "1", "query_current_bytes": "0", "max_work": str(cap)}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                                             ("prepare_work", "seed_work", "controller_work", "sweep_work")))
        self.assertEqual(int(row["controller_work"]), 1 + attempted)
        self.assertLessEqual(int(row["work"]), cap)
        self.assertEqual(bool(int(row["stop_error"])), not complete)
        for key, live in (("output", budget == 1), ("alternate", budget == 2)):
            self.assertEqual(bool(int(row[key + "_current_bytes"])), live)
            self.assertLessEqual(int(row[key + "_peak_bytes"]), int(row[key + "_limit_bytes"]))
        self.assertLessEqual(int(row["query_peak_bytes"]), int(row["query_limit_bytes"]))
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "converged", "pruned")))
        self.full_score(actual, "rs_score carrier ", 7, 1)
        self.full_score(actual, "rs_score winner ", total, 1)
        retired = self.row(actual, "rs_drop carrier ")
        self.assertEqual((retired["retained_objects"], retired["loads"]), ("1", "1"))
        return row

    def produce(self, source, output, bound, flags=()):
        checkpoint = f'rs_checkpoint(winner,"{output}");' if output else ""
        return self.invoke(self.prefix(source) + 'rs_score(carrier);'
                           f'rs_spr_descent(winner,carrier,{bound});rs_drop(carrier);rs_score(winner);'
                           + checkpoint + 'rs_drop(winner);objects;', flags)

    def test_independent_multiple_gains_manual_sweeps_and_fresh_plateau(self):
        expected = independent_trajectory()
        self.assertEqual([(step["seed"], step["score"], step["cut"], step["target"], step["ordinal"])
                          for step in expected],
                         [((7, 1), (5, 1), 0, 2, 1), ((5, 1), (4, 1), 3, 5, 28),
                          ((4, 1), (4, 1), NONE, NONE, 0)])
        self.assertEqual([step["tree"] for step in expected], [FIRST, FINAL, FINAL])
        self.assertEqual([(step["cuts"], step["moves"]) for step in expected], [(10, 68)] * 3)
        reference, masks = data()
        with tempfile.TemporaryDirectory(prefix="ogi-spr-descent-full-") as temporary:
            root = Path(temporary); source = root / "source.pb"; source.write_bytes(encoded(SOURCE, reference, masks))
            manual_path = root / "manual.pb"
            manual = self.invoke(self.prefix(source) +
                'rs_spr_sweep(first,carrier);rs_drop(carrier);rs_spr_sweep(second,first);rs_drop(first);'
                'rs_spr_sweep(winner,second);rs_drop(second);rs_score(winner);'
                f'rs_checkpoint(winner,"{manual_path}");rs_drop(winner);objects;')
            self.retired(manual)
            sweeps = self.rows(manual, "rs_spr_sweep ")
            self.assertEqual([(row["total"], row["ua"], row["improved"], row["plateau"]) for row in sweeps],
                             [("5", "1", "1", "0"), ("4", "1", "1", "0"), ("4", "1", "0", "1")])
            self.assertEqual([(row["selected_cut"], row["selected_target"]) for row in sweeps],
                             [("0", "2"), ("3", "5"), (str(NONE), str(NONE))])
            manual_tree = self.checkpoint(manual, manual_path, 4, 1, FINAL)
            for storage, workers, tile, cap in (("chain", "1", "1", 1000000000000), ("cdra", "4", "2", WORK)):
                with self.subTest(storage=storage):
                    path = root / (storage + ".pb")
                    flags = ("--storage", storage, "--workers", workers, "--tile-sites", tile,
                             "--max-node-site-work", str(cap))
                    actual = self.produce(source, path, "1+2", flags)
                    self.retired(actual)
                    row = self.descent(actual, "plateau", 4, 2, 3, 3, cap=cap)
                    self.assertEqual((row["max_sweeps"], row["cuts_completed"], row["moves_scored"], row["target_class_cells"]),
                                     ("3", "30", "204", "612"))
                    self.assertEqual((row["last_sweep_completed"], row["last_sweep_verified"], row["last_sweep_total"], row["last_sweep_ua"]),
                                     ("1", "1", "4", "1"))
                    tree = self.checkpoint(actual, path, 4, 1, FINAL)
                    self.assertEqual(clades(tree), clades(manual_tree))
                    if storage == "chain":
                        self.fresh_reload(path, 4, 1)

    def test_sweep_work_and_byte_stops_keep_only_verified_checkpoints(self):
        reference, masks = data()
        with tempfile.TemporaryDirectory(prefix="ogi-spr-descent-stops-") as temporary:
            root = Path(temporary); source = root / "source.pb"; source.write_bytes(encoded(SOURCE, reference, masks))
            baseline = self.produce(source, None, 3)
            self.retired(baseline)
            full = self.descent(baseline, "plateau", 4, 2, 3, 3)
            for bound, total, tree in ((1, 5, FIRST), (2, 4, FINAL)):
                with self.subTest(sweeps=bound):
                    path = root / f"steps-{bound}.pb"
                    actual = self.produce(source, path, bound)
                    self.retired(actual)
                    row = self.descent(actual, "retained_incomplete", total, bound, bound, bound, "sweep_limit")
                    self.assertEqual(row["max_sweeps"], str(bound))
                    self.assertEqual((row["cuts_completed"], row["moves_scored"], row["target_class_cells"]),
                                     tuple(str(bound * amount) for amount in (10, 68, 204)))
                    self.assertEqual((row["last_sweep_completed"], row["last_sweep_verified"]), ("1", "1"))
                    self.checkpoint(actual, path, total, 1, tree)
                    if bound == 1:
                        first = row
                        self.fresh_reload(path, 5, 1)
            cap = int(full["work"]) - 1
            self.assertGreater(cap, int(self.row(baseline, "rs_fold_input carrier ")["prepare_work"]))
            path = root / "work-stop.pb"
            actual = self.produce(source, path, 3, ("--max-node-site-work", str(cap)))
            self.retired(actual)
            row = self.descent(actual, "retained_incomplete", 4, 2, 3, 2, "resource_limit", cap)
            self.assertEqual((row["last_sweep_completed"], row["last_sweep_verified"],
                              row["last_sweep_total"], row["last_sweep_ua"]), ("0", "0", "0", "0"))
            self.assertEqual((row["last_sweep_seed_verified"], row["last_sweep_seed_total"], row["last_sweep_seed_ua"]),
                             ("1", "4", "1"))
            self.checkpoint(actual, path, 4, 1, FINAL)
            self.fresh_reload(path, 4, 1)
            # This is below the first complete sweep's actual peak, while
            # exceeding the verified seed/initial controller footprint. A
            # failed next topology must not replace that retained seed.
            query_cap = int(first["query_peak_bytes"]) - 1
            self.assertGreater(query_cap, int(self.row(baseline, "rs_score carrier ")["score_peak_bytes"]))
            actual = self.produce(source, None, 3, ("--score-bytes", str(query_cap)))
            self.retired(actual)
            row = self.descent(actual, "retained_incomplete", 7, 0, 1, 0, "resource_limit")
            self.assertEqual((row["last_sweep_completed"], row["last_sweep_verified"],
                              row["last_sweep_total"], row["last_sweep_ua"]), ("0", "0", "0", "0"))

    def test_no_eligible_and_verified_zero_seed_are_explicit(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-descent-leaf-") as temporary:
            source = Path(temporary) / "source.pb"
            for mask, total, ua in ((15, 0, 0), (1, 1, 1)):
                with self.subTest(mask=mask):
                    source.write_bytes(encoded("a", "G", [[mask]]))
                    actual = self.invoke(self.prefix(source) + 'rs_spr_descent(winner,carrier,1);'
                                         'rs_drop(carrier);rs_score(winner);rs_drop(winner);objects;')
                    self.retired(actual)
                    row = self.row(actual, "rs_spr_descent winner ")
                    wanted = {"status": "complete", "outcome": "no_eligible", "stop": "none", "stop_error": "0",
                              "seed_verified": "1", "seed_total": str(total), "seed_ua": str(ua),
                              "total": str(total), "ua": str(ua), "retained": "1", "retained_is_seed": "1",
                              "retained_budget": "0", "completed": "1", "plateau": "0", "no_eligible": "1",
                              "sweeps_attempted": "1", "sweeps_completed": "1", "improvements": "0",
                              "last_sweep_completed": "1", "last_sweep_verified": "1", "moves_scored": "0",
                              "output_current_bytes": "0", "alternate_current_bytes": "0", "query_current_bytes": "0"}
                    self.assertEqual({key: row[key] for key in wanted}, wanted)
                    score = self.row(actual, "rs_score winner ")
                    self.assertEqual((score["total"], score["ua"], score["completed"], score["logical_leaves"]),
                                     (str(total), str(ua), "1", "1"))

    def test_authored_expressions_atomic_shapes_and_unavailable_failures(self):
        reference, masks = data()
        with tempfile.TemporaryDirectory(prefix="ogi-spr-descent-errors-") as temporary:
            root = Path(temporary); source = root / "source.pb"; source.write_bytes(encoded(SOURCE, reference, masks))
            script = root / "query.l3"
            script.write_text('const rounds=1+2;rs_spr_descent(winner,absent,rounds);', encoding="ascii")
            checked = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((checked.returncode, checked.stdout, checked.stderr), (0, "", ""))
            malformed = ("rs_spr_descent();", "rs_spr_descent(a);", "rs_spr_descent(a,b);",
                         "rs_spr_descent(a,b,1,2);", 'rs_spr_descent("a",b,1);',
                         'rs_spr_descent(a,"b",1);', 'rs_spr_descent(a,b,"1");',
                         "rs_spr_descent(a,b,-1);", "rs_spr_descent(a,b,18446744073709551616);")
            for command in malformed:
                with self.subTest(command=command):
                    script.write_text("help;" + command, encoding="ascii")
                    failed = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((failed.returncode, failed.stdout), (1, ""), failed.stderr)
                    self.assertIn("committed_commands=0;", failed.stderr)
            suffix = f'load(suffix,"{source}");'
            failures = ((f'load(raw,"{source}");rs_spr_descent(winner,raw,3);', (), 1),
                        (self.prefix(source) + 'rs_spr_descent(carrier,carrier,3);', (), 3),
                        (self.prefix(source) + 'rs_spr_descent(winner,carrier,0);', (), 3),
                        (self.prefix(source) + 'rs_spr_descent(winner,carrier,3);', ("--score-bytes", "64"), 3))
            for prefix, flags, committed in failures:
                with self.subTest(prefix=prefix, flags=flags):
                    failed = self.invoke(prefix + suffix, flags)
                    self.assertEqual(failed.returncode, 1, failed.stderr)
                    self.assertIn(f"committed_commands={committed};", failed.stderr)
                    self.assertEqual(self.rows(failed, "rs_spr_descent "), [])
                    self.assertNotIn("loaded suffix ", failed.stdout)
                    self.assertNotIn("ownership imbalance", failed.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
