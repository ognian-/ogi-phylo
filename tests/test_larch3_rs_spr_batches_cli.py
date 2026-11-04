#!/usr/bin/env python3
"""Exact cut-batch reuse policies and retained-checkpoint CLI boundaries."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import test_larch3_rs_spr_descent_cli as fixture
from test_larch3_rs_joint_profiles_cli import encoded
from test_larch3_rs_spr_sweep_cli import clades

WORK = 1000000000


class RsSprBatchesCli(unittest.TestCase):
    # Reuse the already qualified fixed-fixture metadata, complete named-mask
    # wire decoding and full-state endpoint checks. This class does not inherit
    # or re-run the old test methods, and supplies its own process invocation.
    rows = staticmethod(fixture.RsSprDescentCli.rows)
    row = fixture.RsSprDescentCli.row
    retired = fixture.RsSprDescentCli.retired
    prefix = staticmethod(fixture.RsSprDescentCli.prefix)
    full_score = fixture.RsSprDescentCli.full_score
    fresh_reload = fixture.RsSprDescentCli.fresh_reload

    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *fixture.LIMITS,
                               "--max-node-site-work", str(WORK), "--tile-sites", "2", *flags],
                              input=script, text=True, capture_output=True, timeout=30)

    def checkpoint(self, actual, path, total, ua, tree, normalization="explicit_binary"):
        row = self.row(actual, "rs_checkpoint winner ")
        wanted = {"status": "complete", "completed": "1", "verified": "1", "published": "1",
                  "total": str(total), "ua": str(ua), "verified_total": str(total), "verified_ua": str(ua),
                  "source_score_completed": "1", "reload_score_completed": "1", "compatibility_completed": "1",
                  "observations_compatible": "1", "topology": "explicit_binary", "normalization": normalization,
                  "reload_normalization": "input_order_left_comb", "writer_peak_bytes": "65552",
                  "writer_current_bytes": "0", "reload_graph_current_bytes": "0",
                  "reload_fold_current_bytes": "0", "query_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(row["encoded_bytes"], row["bytes_written"])
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        reference, masks = fixture.data()
        ref, identity, observed, topology = fixture.wire_checkpoint(path)
        self.assertEqual((ref, identity, observed),
                         (reference.encode(), b"synthetic-rs-stage1",
                          {fixture.named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(masks)}))
        self.assertEqual(clades(topology), clades(fixture.named(tree)))
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(child) for child in part)
        self.assertEqual(fixture.objective(unname(topology), reference, masks), (total, ua))
        return topology

    def produce(self, source, output, sweeps, batch=None, flags=()):
        command = "rs_spr_descent" if batch is None else "rs_spr_descent_reuse"
        arguments = f"winner,carrier,{sweeps}" + (f",{batch}" if batch is not None else "")
        checkpoint = f'rs_checkpoint(winner,"{output}");' if output else ""
        actual = self.invoke(self.prefix(source) + 'rs_score(carrier);' +
                             f'{command}({arguments});rs_drop(carrier);rs_score(winner);' +
                             checkpoint + 'rs_drop(winner);objects;', flags)
        return actual, command

    def descent(self, actual, command, outcome, total, improvements, attempted, completed,
                stop="none", cap=WORK):
        self.retired(actual)
        row = self.row(actual, command + " winner ")
        complete = outcome == "plateau"
        budget = (1 if improvements % 2 else 2) if improvements else 0
        wanted = {"status": "complete" if complete else "incomplete", "outcome": outcome, "stop": stop,
                  "scope": "full_legal_rooted_binary_spr", "total": str(total), "ua": "1",
                  "seed_total": "7", "seed_ua": "1", "seed_verified": "1", "prepared": "1", "retained": "1",
                  "retained_is_seed": str(int(not improvements)), "retained_budget": str(budget),
                  "completed": str(int(complete)), "plateau": str(int(complete)), "no_eligible": "0",
                  "improvements": str(improvements), "sweeps_attempted": str(attempted),
                  "sweeps_completed": str(completed), "published": "1", "cancelled": "0", "query_current_bytes": "0", "max_work": str(cap)}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                                             ("prepare_work", "seed_work", "controller_work", "sweep_work")))
        self.assertLessEqual(int(row["work"]), cap)
        self.assertEqual(int(row["controller_work"]), 1 + attempted)
        self.assertEqual(bool(int(row["stop_error"])), not complete)
        self.assertLessEqual(int(row["query_peak_bytes"]), int(row["query_limit_bytes"]))
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "converged", "pruned")))
        for key, live in (("output", budget == 1), ("alternate", budget == 2)):
            self.assertEqual(bool(int(row[key + "_current_bytes"])), live)
            self.assertLessEqual(int(row[key + "_peak_bytes"]), int(row[key + "_limit_bytes"]))
        self.full_score(actual, "rs_score carrier ", 7, 1)
        self.full_score(actual, "rs_score winner ", total, 1)
        retired = self.row(actual, "rs_drop carrier ")
        self.assertEqual((retired["retained_objects"], retired["loads"]), ("1", "1"))
        return row

    @staticmethod
    def frozen_geometry(batch):
        # This literal fixture has11 binary nodes,3 weighted patterns and a
        # width2 tile. The held native ABI is message16/cost_row32/node48 and
        # each budget allocation has a16-byte header. Model charges rather
        # than learning an admission threshold from a successful query peak.
        capacity = min(batch, 10)
        batches = (10 + capacity - 1) // capacity
        tiled = (10 * 16 + capacity * 11 * 8 + capacity * 8 + 2 * 11 * 8 +
                 3 * 11 * 2 * 16 + 2 * 32 + 11 * 48 + 10 * 8)
        cache_cells = 2 * 11 * 2
        cache_charge = cache_cells * 8 + 16
        # prepare_tree retains capacities16nodes/16children/32source-index;
        # the dense source-index/subtree arrays each hold11 words.
        preceding = (16 * 48 + 16) + (16 * 8 + 16) + (32 * 8 + 16) + 2 * (11 * 8 + 16)
        return capacity, batches, tiled, cache_cells, cache_charge, preceding

    def reuse(self, row, batch, completed=True, sweeps=1, cached=None):
        enabled = batch is not None
        self.assertEqual((row["reuse_inside"], row["cut_batch"], row["last_sweep_reuse_enabled"]),
                         (str(int(enabled)), str(batch if enabled else 64), str(int(enabled))))
        last = lambda name: int(row["last_sweep_" + name])
        aggregate = ("frozen_node_class_cells", "patched_node_class_cells", "reuse_plan_work", "reuse_work", "reuse_copy_bytes")
        counters = ("reuse_batch_capacity", "reuse_batches", "reuse_positive_cuts", "reuse_scalar_cells",
                    "reuse_scalar_bytes", "reuse_buffer_bytes", "frozen_tiles", "frozen_node_class_cells",
                    "patched_node_class_cells", "reused_message_reads", "patched_message_reads",
                    "reuse_plan_replays", "reuse_plan_work", "reuse_patch_work", "reuse_copy_bytes", "reuse_work",
                    "frozen_cache_bytes", "frozen_cache_hits", "frozen_cache_init_work", "frozen_cache_ready",
                    "frozen_cache_encode_work", "frozen_cache_decode_work",
                    "frozen_outside_cache_bytes", "frozen_outside_cache_init_work", "frozen_outside_cache_encode_work",
                    "frozen_outside_node_class_cells", "frozen_outside_reuse_cells", "frozen_outside_cache_ready")
        if not enabled:
            self.assertEqual([int(row[key]) for key in aggregate], [0] * len(aggregate))
            self.assertEqual([last(key) for key in counters], [0] * len(counters))
            return
        capacity, batches, tiled_bytes, cache_cells, cache_charge, preceding = self.frozen_geometry(batch)
        self.assertEqual((last("reuse_batch_capacity"), last("reuse_positive_cuts"), last("reuse_scalar_cells")),
                         (capacity, 10, capacity * 11))
        self.assertEqual(last("reuse_scalar_bytes"), capacity * 11 * 8 + 16)
        if cached is None:
            cached = batches > 1 and int(row["query_limit_bytes"]) >= preceding + tiled_bytes + cache_charge
        self.assertEqual(last("frozen_cache_bytes"), cache_charge if cached else 0)
        outside_charge = 16 + cache_cells * 8
        outside_fits = cached and int(row["query_limit_bytes"]) >= preceding + tiled_bytes + cache_charge + outside_charge
        outside_bytes = last("frozen_outside_cache_bytes")
        self.assertIn(outside_bytes, (0, outside_charge) if outside_fits else (0,))
        if completed:
            self.assertEqual(outside_bytes, outside_charge if outside_fits else 0)
        self.assertEqual(last("reuse_buffer_bytes"), tiled_bytes + (cache_charge if cached else 0) + outside_bytes)
        outside_init = last("frozen_outside_cache_init_work")
        outside_build = last("frozen_outside_node_class_cells")
        outside_encode = last("frozen_outside_cache_encode_work")
        outside_hits = last("frozen_outside_reuse_cells")
        outside_ready = last("frozen_outside_cache_ready")
        self.assertIn(outside_ready, (0, 1))
        self.assertLessEqual(outside_init, cache_cells)
        self.assertLessEqual(outside_build, 33)
        self.assertLessEqual(outside_encode, outside_build)
        self.assertGreaterEqual(last("outside_node_class_cells"), outside_build)
        self.assertLessEqual(outside_hits, last("outside_node_class_cells") - outside_build)
        if not outside_bytes:
            self.assertEqual((outside_init, outside_build, outside_encode, outside_hits, outside_ready), (0, 0, 0, 0, 0))
        else:
            self.assertEqual(last("frozen_cache_init_work"), cache_cells)
        if outside_build:
            self.assertEqual((outside_bytes, outside_init), (outside_charge, cache_cells))
        if outside_encode:
            self.assertGreaterEqual(outside_build, 22)  # whole baseline before first pack
        if outside_hits:
            self.assertGreaterEqual(outside_encode, 22)  # whole first tile packed before reuse
            self.assertGreaterEqual(outside_build, 22)  # completed first width2 whole tile
        if outside_ready:
            self.assertEqual((outside_init, outside_build, outside_encode), (cache_cells, 33, 33))
        if completed:
            self.assertEqual((outside_init, outside_build, outside_encode, outside_ready),
                             (cache_cells, 33, 33, 1) if outside_fits else (0, 0, 0, 0))
        if cached:
            self.assertLessEqual(last("frozen_cache_init_work"), cache_cells)
            self.assertIn(last("frozen_cache_ready"), (0, 1))
            if last("frozen_cache_ready"):
                self.assertEqual(last("frozen_cache_init_work"), cache_cells)
        else:
            self.assertEqual((last("frozen_cache_hits"), last("frozen_cache_init_work"),
                              last("frozen_cache_ready")), (0, 0, 0))
        self.assertLessEqual(last("reuse_scalar_bytes"), last("reuse_buffer_bytes"))
        inside_encode = last("frozen_cache_encode_work")
        inside_decode = last("frozen_cache_decode_work")
        self.assertLessEqual(inside_encode, 33)
        self.assertLessEqual(inside_decode, (batches - 1) * 33)
        if not cached:
            self.assertEqual((inside_encode, inside_decode), (0, 0))
        if last("frozen_cache_ready"):
            self.assertEqual(inside_encode, 33)
        if inside_decode:
            self.assertEqual(inside_encode, 33)
            self.assertGreater(last("frozen_cache_hits"), 0)
        if completed:
            self.assertEqual((inside_encode, inside_decode),
                             (33, (batches - 1) * 33) if cached else (0, 0))
        self.assertLessEqual(last("reuse_buffer_bytes"), int(row["query_peak_bytes"]))
        self.assertEqual(last("inside_node_class_cells"), last("frozen_node_class_cells") + last("patched_node_class_cells"))
        if outside_bytes and not last("patched_message_reads") and not completed:
            # New cache work can stop before the first cut's second patch row.
            # This fixture's first cut has two ancestor rows and width2.
            self.assertLessEqual(last("patched_node_class_cells"), 3)
            self.assertLessEqual(last("reuse_plan_replays"), 1)
            self.assertEqual(last("outside_node_class_cells"), outside_build)
            self.assertEqual(outside_hits, 0)
            self.assertGreaterEqual(last("reuse_copy_bytes"), capacity * 8)
            if not last("tiles"):
                self.assertEqual(last("reuse_plan_work"), 0)
        else:
            self.assertTrue(all(last(key) > 0 for key in
                                ("reused_message_reads", "patched_message_reads", "reuse_plan_work", "reuse_copy_bytes", "reuse_work")))
        self.assertGreaterEqual(int(row["sweep_work"]), int(row["reuse_work"]))
        if completed:
            frozen_batches = 1 if cached else batches
            self.assertEqual((last("reuse_batches"), last("frozen_tiles"), last("reuse_plan_replays")),
                             (batches, frozen_batches * 2, 20))
            self.assertEqual((last("frozen_node_class_cells"), last("patched_node_class_cells")),
                             (frozen_batches * 33, 36))
            self.assertEqual((int(row["frozen_node_class_cells"]), int(row["patched_node_class_cells"])),
                             (sweeps * frozen_batches * 33, sweeps * 36))
            self.assertEqual((last("frozen_cache_init_work"), last("frozen_cache_hits"),
                              last("frozen_cache_ready")),
                             (cache_cells, (batches - 1) * 2, 1) if cached else (0, 0, 0))


    def test_direct_off_and_batches_preserve_exact_first_winner(self):
        reference, masks = fixture.data()
        expected = fixture.neighborhood(fixture.SOURCE, reference, masks)
        self.assertEqual((expected["score"], expected["cut"], expected["target"], expected["tree"]),
                         ((5, 1), 0, 2, fixture.FIRST))
        with tempfile.TemporaryDirectory(prefix="ogi-rs-batches-winner-") as temporary:
            root = Path(temporary); source = root / "source.pb"
            source.write_bytes(encoded(fixture.SOURCE, reference, masks))
            direct_path = root / "direct.pb"
            direct = self.invoke(self.prefix(source) + 'rs_score(carrier);rs_spr_sweep(winner,carrier);'
                                 'rs_drop(carrier);rs_score(winner);'
                                 f'rs_checkpoint(winner,"{direct_path}");rs_drop(winner);objects;')
            self.retired(direct)
            self.full_score(direct, "rs_score carrier ", 7, 1)
            self.full_score(direct, "rs_score winner ", 5, 1)
            sweep = self.row(direct, "rs_spr_sweep winner ")
            self.assertEqual((sweep["total"], sweep["ua"], sweep["selected_cut"], sweep["selected_target"]),
                             ("5", "1", "0", "2"))
            direct_tree = self.checkpoint(direct, direct_path, 5, 1, fixture.FIRST)
            for batch in (None, 1, 2, 64):
                with self.subTest(batch=batch):
                    path = root / ("off.pb" if batch is None else f"batch-{batch}.pb")
                    cap = 1000000000000 if batch == 64 else WORK
                    flags = (("--storage", "cdra", "--workers", "4", "--max-node-site-work", str(cap))
                             if batch == 64 else ())
                    actual, command = self.produce(source, path, 1, batch, flags)
                    row = self.descent(actual, command, "retained_incomplete", 5, 1, 1, 1, "sweep_limit", cap)
                    self.reuse(row, batch)
                    self.assertEqual((row["last_sweep_selected_cut"], row["last_sweep_selected_target"],
                                      row["last_sweep_classes_completed"], row["last_sweep_target_class_cells"]),
                                     ("0", "2", "3", "204"))
                    tree = self.checkpoint(actual, path, 5, 1, fixture.FIRST)
                    self.assertEqual(clades(tree), clades(direct_tree))
                    if batch == 64:
                        self.fresh_reload(path, 5, 1)


    def test_reused_descents_reset_frozen_rows_and_keep_fresh_plateau_distinct(self):
        reference, masks = fixture.data()
        with tempfile.TemporaryDirectory(prefix="ogi-rs-batches-descent-") as temporary:
            root = Path(temporary); source = root / "source.pb"
            source.write_bytes(encoded(fixture.SOURCE, reference, masks))
            endpoints = []
            for batch in (None, 2, 64):
                with self.subTest(batch=batch):
                    path = root / ("off.pb" if batch is None else f"on-{batch}.pb")
                    actual, command = self.produce(source, path, 3, batch)
                    row = self.descent(actual, command, "plateau", 4, 2, 3, 3)
                    self.reuse(row, batch, sweeps=3)
                    self.assertEqual((row["last_sweep_selected_cut"], row["last_sweep_selected_target"],
                                      row["last_sweep_completed"], row["last_sweep_verified"]),
                                     (str(fixture.NONE), str(fixture.NONE), "1", "1"))
                    self.assertEqual((row["cuts_completed"], row["moves_scored"], row["target_class_cells"]),
                                     ("30", "204", "612"))
                    endpoints.append(clades(self.checkpoint(actual, path, 4, 1, fixture.FINAL)))
                    if batch == 2:
                        self.fresh_reload(path, 4, 1)
            self.assertEqual(endpoints, [endpoints[0]] * 3)
            path = root / "bound-two.pb"
            actual, command = self.produce(source, path, 2, 2)
            row = self.descent(actual, command, "retained_incomplete", 4, 2, 2, 2, "sweep_limit")
            self.reuse(row, 2, sweeps=2)
            self.checkpoint(actual, path, 4, 1, fixture.FINAL)


    def test_cumulative_and_failed_batch_prefixes_never_adopt_partial_best(self):
        reference, masks = fixture.data()
        with tempfile.TemporaryDirectory(prefix="ogi-rs-batches-stops-") as temporary:
            root = Path(temporary); source = root / "source.pb"
            source.write_bytes(encoded(fixture.SOURCE, reference, masks))
            actual, command = self.produce(source, None, 3, 2)
            full = self.descent(actual, command, "plateau", 4, 2, 3, 3)
            self.reuse(full, 2, sweeps=3)
            actual, command = self.produce(source, None, 1, 2)
            first = self.descent(actual, command, "retained_incomplete", 5, 1, 1, 1, "sweep_limit")
            self.reuse(first, 2)
            self.assertEqual(first["last_sweep_cuts_completed"], "10")
            cap = int(full["work"]) - 1
            path = root / "cumulative-stop.pb"
            actual, command = self.produce(source, path, 3, 2, ("--max-node-site-work", str(cap)))
            row = self.descent(actual, command, "retained_incomplete", 4, 2, 3, 2, "resource_limit", cap)
            self.reuse(row, 2, completed=False)
            self.assertEqual((row["last_sweep_completed"], row["last_sweep_verified"],
                              row["last_sweep_total"], row["last_sweep_ua"]), ("0", "0", "0", "0"))
            self.checkpoint(actual, path, 4, 1, fixture.FINAL)
            self.fresh_reload(path, 4, 1)
            # Full cache admission is deterministic: one byte below its exact
            # threshold selects the live tiled path and must still score5/1.
            _, _, tiled_bytes, _, cache_charge, preceding = self.frozen_geometry(2)
            minimum_tiled, exact_cache = preceding + tiled_bytes, preceding + tiled_bytes + cache_charge
            self.assertEqual((minimum_tiled, exact_cache), (3664, 4032))
            for query_cap, cached in ((exact_cache, True), (exact_cache - 1, False), (minimum_tiled, False)):
                actual, command = self.produce(source, None, 1, 2, ("--score-bytes", str(query_cap)))
                admitted = self.descent(actual, command, "retained_incomplete", 5, 1, 1, 1, "sweep_limit")
                self.reuse(admitted, 2, cached=cached)
                self.assertEqual(int(admitted["query_limit_bytes"]), query_cap)
                self.assertEqual(int(admitted["query_peak_bytes"]), exact_cache if cached else minimum_tiled)
            # Keep a genuine one-less rejection at the independently modeled
            # mandatory tiled workspace, instead of treating cache as mandatory.
            query_cap = minimum_tiled - 1
            actual, command = self.produce(source, None, 1, 2, ("--score-bytes", str(query_cap)))
            row = self.descent(actual, command, "retained_incomplete", 7, 0, 1, 0, "resource_limit")
            self.assertEqual((row["reuse_inside"], row["last_sweep_reuse_enabled"], row["last_sweep_completed"]),
                             ("1", "1", "0"))
            self.assertEqual((row["last_sweep_verified"], row["last_sweep_total"], row["last_sweep_ua"]), ("0", "0", "0"))
            # Work prefixes are deterministic here; find the first fully
            # scored/ranked two-cut batch through public counters. This is a
            # bounded failure-phase check, not a guessed timing coefficient.
            probes = 0
            def probe(limit):
                nonlocal probes
                probes += 1
                actual, command = self.produce(source, None, 1, 2, ("--max-node-site-work", str(limit)))
                if actual.returncode:
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertEqual(self.rows(actual, command + " "), [])
                    self.assertIn("work limit reached", actual.stderr)
                    self.assertNotIn("ownership imbalance", actual.stderr)
                    return None
                row = self.row(actual, command + " winner ")
                gained = int(row["improvements"])
                self.assertIn(gained, (0, 1))
                self.assertIn(int(row["sweeps_attempted"]), (0, 1))
                self.assertEqual(row["max_sweeps"], "1")
                self.descent(actual, command, "retained_incomplete", 5 if gained else 7, gained,
                             int(row["sweeps_attempted"]), gained, "sweep_limit" if gained else "resource_limit", limit)
                return row
            low, high = 0, int(first["work"])
            self.assertLessEqual(high, WORK)
            while high - low > 1:
                self.assertLess(probes, 30)
                middle = low + (high - low) // 2
                row = probe(middle)
                if row is not None and int(row["last_sweep_cuts_completed"]) >= 2:
                    high = middle
                else:
                    low = middle
            row = probe(high)
            self.assertIsNotNone(row)
            self.assertEqual((row["total"], row["improvements"], row["sweeps_completed"], row["last_sweep_completed"]),
                             ("7", "0", "0", "0"))
            self.assertEqual((row["last_sweep_cuts_completed"], row["last_sweep_moves_scored"],
                              row["last_sweep_classes_completed"], row["last_sweep_reuse_batches"]), ("2", "16", "3", "1"))
            self.assertEqual((row["last_sweep_selected_cut"], row["last_sweep_selected_target"]),
                             (str(fixture.NONE), str(fixture.NONE)))
            self.assertEqual((row["last_sweep_verified"], row["last_sweep_total"], row["last_sweep_ua"]), ("0", "0", "0"))
            self.reuse(row, 2, completed=False)
            print(f"RS cut-batch CLI work_phase_probes={probes} retained_seed=7 coherent_prefix_cuts=2", flush=True)


    def test_authored_policy_expressions_and_dispatch_bounds_are_atomic(self):
        reference, masks = fixture.data()
        with tempfile.TemporaryDirectory(prefix="ogi-rs-batches-grammar-") as temporary:
            root = Path(temporary); source = root / "source.pb"
            source.write_bytes(encoded(fixture.SOURCE, reference, masks))
            script = root / "query.l3"
            script.write_text('const batch=1+1;sample_batch(pool,absent,1,0,1);'
                              'rs_spr_descent(old,absent,1);rs_spr_descent_reuse(reused,absent,1,batch);', encoding="ascii")
            checked = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((checked.returncode, checked.stdout, checked.stderr), (0, "", ""))
            malformed = ("rs_spr_descent_reuse();", "rs_spr_descent_reuse(a);", "rs_spr_descent_reuse(a,b);",
                         "rs_spr_descent_reuse(a,b,1);", "rs_spr_descent_reuse(a,b,1,2,3);",
                         'rs_spr_descent_reuse("a",b,1,2);', 'rs_spr_descent_reuse(a,"b",1,2);',
                         'rs_spr_descent_reuse(a,b,"1",2);', 'rs_spr_descent_reuse(a,b,1,"2");',
                         "rs_spr_descent_reuse(a,b,1,-1);", "rs_spr_descent_reuse(a,b,1,18446744073709551616);")
            for command in malformed:
                with self.subTest(command=command):
                    script.write_text("help;" + command, encoding="ascii")
                    failed = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((failed.returncode, failed.stdout), (1, ""), failed.stderr)
                    self.assertIn("committed_commands=0;", failed.stderr)
            prefix = self.prefix(source)
            failures = ((prefix + 'rs_spr_descent_reuse(winner,carrier,0,2);', (), 3),
                        (prefix + 'rs_spr_descent_reuse(winner,carrier,1,0);', (), 3),
                        (prefix + 'rs_spr_descent_reuse(winner,carrier,1,65);', (), 3),
                        (f'load(raw,"{source}");rs_spr_descent_reuse(winner,raw,1,2);', (), 1),
                        (prefix + 'rs_spr_descent_reuse(carrier,carrier,1,2);', (), 3),
                        (prefix + 'rs_spr_descent_reuse(winner,carrier,1,2);', ("--score-bytes", "64"), 3))
            for command, flags, committed in failures:
                with self.subTest(command=command, flags=flags):
                    failed = self.invoke(command + f'load(suffix,"{source}");', flags)
                    self.assertEqual(failed.returncode, 1, failed.stderr)
                    self.assertIn(f"committed_commands={committed};", failed.stderr)
                    self.assertEqual(self.rows(failed, "rs_spr_descent_reuse "), [])
                    self.assertNotIn("loaded suffix ", failed.stdout)
                    self.assertNotIn("ownership imbalance", failed.stderr)

    def test_no_eligible_clips_effective_storage_to_zero(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-batches-leaf-") as temporary:
            source = Path(temporary) / "source.pb"
            source.write_bytes(encoded("a", "G", [[15]]))
            actual = self.invoke(self.prefix(source) + 'rs_spr_descent_reuse(winner,carrier,1,64);'
                                 'rs_drop(carrier);rs_score(winner);rs_drop(winner);objects;')
            self.retired(actual)
            row = self.row(actual, "rs_spr_descent_reuse winner ")
            wanted = {"status": "complete", "outcome": "no_eligible", "completed": "1", "plateau": "0",
                      "no_eligible": "1", "seed_verified": "1", "total": "0", "ua": "0", "seed_total": "0",
                      "reuse_inside": "1", "cut_batch": "64", "retained_is_seed": "1", "retained_budget": "0",
                      "last_sweep_reuse_enabled": "1", "output_current_bytes": "0", "alternate_current_bytes": "0"}
            self.assertEqual({key: row[key] for key in wanted}, wanted)
            zero = ("reuse_batch_capacity", "reuse_positive_cuts", "reuse_scalar_cells", "reuse_scalar_bytes",
                    "reuse_buffer_bytes", "reuse_batches", "frozen_tiles", "frozen_node_class_cells",
                    "patched_node_class_cells", "reuse_plan_replays", "reuse_copy_bytes",
                    "frozen_cache_bytes", "frozen_cache_hits", "frozen_cache_init_work", "frozen_cache_ready")
            self.assertEqual([row["last_sweep_" + key] for key in zero], ["0"] * len(zero))
            score = self.row(actual, "rs_score winner ")
            self.assertEqual((score["completed"], score["total"], score["ua"]), ("1", "0", "0"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
