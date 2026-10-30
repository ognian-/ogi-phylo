#!/usr/bin/env python3
"""Query-local RIGHT cache preserves coherent search and full owned witnesses."""
import argparse
from functools import lru_cache
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded, objective
from test_larch3_rs_part_display_cli import data, display
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_spr_sweep_cli import named

WORK = 1000000000
MODES = ("rs_part_joint", "rs_part_bnb", "rs_part_bnb_cached")
CACHE_FIELDS = ("cache_requested", "cache_prepared", "right_cache_rows", "right_cache_payload_bytes",
                "right_cache_charge_bytes", "right_cache_work", "right_cache_tiles", "right_cache_node_class_cells",
                "right_topologies_prepared", "right_cache_options_completed", "right_cache_response_updates", "right_cache_lookups")


def ua_data():
    return "A", [[value] for value in (1, 1, 2, 1, 2, 2, 1, 2)]


@lru_cache(maxsize=None)
def independent(tree, reference, masks):
    return objective(tree, reference, masks)


def prefix(paths):
    return "".join(f'load(raw_{name},"{path}");rs_fold_input({name},raw_{name});drop(raw_{name});'
                   for name, path in zip(("carrier", "s0", "s1"), paths))


class RsPartCacheCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK),
                               "--tile-sites", "4", *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def row(self, actual, tag):
        rows = self.rows(actual, tag); self.assertEqual(len(rows), 1, actual.stdout)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root, improving=True, domain=None):
        reference, masks = data() if domain is None else domain
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb"))
        for path, tree in zip(paths, (display(0, 1 if improving else 0), display(1, 0, True), display(2, 1, True))):
            path.write_bytes(encoded(tree, reference, masks))
        return paths

    def full_score(self, actual, tag, total, ua, domain=None):
        row = self.row(actual, tag); reference, masks = data() if domain is None else domain
        payloads = set(map(tuple, masks))
        entries = sum(mask != 1 << "ACGT".index(reference[site])
                      for values in payloads for site, mask in enumerate(values))
        classes = len({(reference[site], tuple(values[site] for values in masks)) for site in range(len(reference))})
        self.assertEqual((len(payloads), entries, classes), (7, 32, 6) if domain is None else (2, 1, 1))
        wanted = {"status": "complete", "completed": "1", "total": str(total), "ua": str(ua),
                  "sites": str(len(reference)), "classes": str(classes), "logical_leaves": "8", "physical_leaves": "8",
                  "payloads": str(len(payloads)), "observation_entries": str(entries)}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        return row

    def checkpoint(self, actual, path, total, ua, tree, domain=None):
        row = self.row(actual, "rs_checkpoint winner ")
        wanted = {"status": "complete", "completed": "1", "verified": "1", "published": "1",
                  "total": str(total), "ua": str(ua), "verified_total": str(total), "verified_ua": str(ua),
                  "source_score_completed": "1", "reload_score_completed": "1", "compatibility_completed": "1",
                  "observations_compatible": "1", "topology": "explicit_binary", "normalization": "explicit_binary",
                  "reload_normalization": "input_order_left_comb", "writer_peak_bytes": "65552",
                  "writer_current_bytes": "0", "reload_graph_current_bytes": "0", "reload_fold_current_bytes": "0", "query_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(row["encoded_bytes"], row["bytes_written"])
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        reference, masks = data() if domain is None else domain
        ref, identity, observed, topology = wire_checkpoint(path)
        self.assertEqual((ref, identity, observed), (reference.encode(), b"synthetic-rs-stage1",
                         {named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(masks)}))
        self.assertEqual(topology, named(tree))
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(child) for child in part)
        self.assertEqual(independent(unname(topology), reference, tuple(map(tuple, masks))), (total, ua))
        return topology

    def fresh_reload(self, path, total, ua, domain=None):
        actual = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(restored,raw);drop(raw);'
                             'rs_score(restored);rs_drop(restored);objects;')
        self.retired(actual)
        self.full_score(actual, "rs_score raw ", total, ua, domain)
        self.full_score(actual, "rs_score restored ", total, ua, domain)

    def produce(self, command, paths, path=None, flags=(), donors=("s0", "s1"), selector=6, declarations=""):
        saved = f'rs_checkpoint(winner,"{path}");' if path else ""
        return self.invoke(prefix(paths) + declarations + 'rs_score(carrier);'
                           f'{command}(winner,carrier,{selector},{donors[0]},{donors[1]});'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_score(winner);' + saved + 'rs_drop(winner);objects;', flags)

    def test_three_modes_strict_progress_coherent_tie_and_complete_cache_tiles(self):
        reference, masks = data(); rows = tuple(map(tuple, masks))
        scores = tuple(independent(display(left, right), reference, rows) for left in range(3) for right in (1, 0))
        self.assertEqual(scores, ((22, 2), (20, 2), (20, 2), (22, 2), (22, 2), (22, 2)))
        with tempfile.TemporaryDirectory(prefix="ogi-part-cache-strict-") as temporary:
            root = Path(temporary); paths = self.inputs(root); outputs = []
            for command in MODES:
                with self.subTest(command=command):
                    path = root / (command + ".pb"); actual = self.produce(command, paths, path)
                    self.retired(actual); self.joint_row(actual, command, 22, 20, 2, 1)
                    self.full_score(actual, "rs_score carrier ", 22, 2)
                    self.full_score(actual, "rs_score winner ", 20, 2)
                    outputs.append(self.checkpoint(actual, path, 20, 2, display(0, 0)))
                    self.fresh_reload(path, 20, 2); self.source_retirement(actual)
            self.assertEqual(outputs, [outputs[0]] * 3)
            cap = 1000000000000; path = root / "cached-cdra-tile1.pb"
            flags = ("--storage", "cdra", "--workers", "4", "--tile-sites", "1", "--max-node-site-work", str(cap))
            actual = self.produce(MODES[2], paths, path, flags, selector="part",
                                  declarations="const leaves=2*3;const part=leaves;")
            self.retired(actual); self.joint_row(actual, MODES[2], 22, 20, 2, 1, tile=1, cap=cap)
            self.checkpoint(actual, path, 20, 2, display(0, 0)); self.fresh_reload(path, 20, 2)

    def test_identity_and_explicit_cached_single_tuple_preserve_full_owned_output(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-cache-identity-") as temporary:
            root = Path(temporary); paths = self.inputs(root, improving=False)
            for command in MODES:
                path = root / (command + ".pb"); actual = self.produce(command, paths, path)
                self.retired(actual); self.joint_row(actual, command, 20, 20, 2, 0)
                self.full_score(actual, "rs_score winner ", 20, 2)
                self.checkpoint(actual, path, 20, 2, display(0, 0)); self.fresh_reload(path, 20, 2)
            paths = self.inputs(root)
            actual = self.produce(MODES[2], paths, donors=("carrier", "carrier"))
            self.retired(actual); self.joint_row(actual, MODES[2], 22, 22, 2, 0, options=(1, 1))
            self.full_score(actual, "rs_score winner ", 22, 2)

    def test_equal_total_later_lower_ua_never_replaces_first_identity(self):
        domain = ua_data(); reference, masks = domain; rows = tuple(map(tuple, masks))
        scores = tuple(independent(display(left, right), reference, rows) for left in range(3) for right in range(2))
        self.assertEqual(scores, ((4, 1), (4, 1), (4, 0), (4, 0), (4, 0), (4, 0)))
        with tempfile.TemporaryDirectory(prefix="ogi-part-cache-ua-tie-") as temporary:
            root = Path(temporary); paths = self.inputs(root, improving=False, domain=domain)
            for command in MODES:
                path = root / (command + ".pb"); actual = self.produce(command, paths, path)
                self.retired(actual); self.joint_row(actual, command, 4, 4, 1, 0, classes=1, sites=1)
                self.full_score(actual, "rs_score winner ", 4, 1, domain)
                self.checkpoint(actual, path, 4, 1, display(0, 0), domain)
                if command == MODES[2]:
                    self.fresh_reload(path, 4, 1, domain)

    def source_retirement(self, actual):
        for source, remaining in (("carrier", "3"), ("s0", "2"), ("s1", "1")):
            row = self.row(actual, "rs_drop " + source + " ")
            self.assertEqual((row["retained_objects"], row["loads"]), (remaining, "3"))

    def joint_row(self, actual, command, seed, total, ua, ordinal, options=(3, 2), classes=6, sites=8, tile=4, cap=WORK):
        row = self.row(actual, command + " winner "); bnb = command != MODES[0]; cached = command == MODES[2]
        domain = options[0] * options[1]; gain = int(total < seed); traversed = not (bnb and domain == 1)
        bounds = options[0] if bnb and traversed else 0
        scored = domain if not bnb else 2 if gain else 1; covered = domain - scored
        pruned = (options[0] - gain) if bnb and traversed else 0
        wanted = {"status": "complete", "scope": "frozen_context_two_slot_family", "total": str(total), "ua": str(ua),
                  "verified_total": str(total), "verified_ua": str(ua), "seed_total": str(seed), "seed_ua": str(ua), "seed_verified": "1",
                  "part_leaves": "6", "left_options": str(options[0]), "right_options": str(options[1]), "derivations": str(domain),
                  "left_choice": str(ordinal // options[1]), "right_choice": str(ordinal % options[1]), "selected_derivation": str(ordinal),
                  "bnb": str(int(bnb)), "candidates_scored": str(scored), "covered_derivations": str(covered),
                  "left_branches": str(options[0] if traversed else 0), "right_branches": str(scored - 1), "bounds": str(bounds), "pruned_prefixes": str(pruned),
                  "identity_verifications": "1", "incumbents_verified": str(gain), "provisional_gains": str(gain),
                  "temporary_restorations": str(gain), "output_baseline_bytes": "0", "selected_identity": str(int(ordinal == 0)), "improved": str(gain),
                  "prepared": "1", "optimal": "1", "materialized": "1", "verified": "1", "completed": "1", "published": "1",
                  "classes": str(classes), "sites": str(sites), "logical_leaves": "8", "context_classes_completed": str(classes),
                  "context_identity_total": str(seed), "context_baseline_total": str(seed), "context_baseline_ua": str(ua), "selector_work": "15",
                  "verification_nodes": "15", "verification_classes": str(classes), "verification_completed": "1", "materialized_nodes": "15",
                  "max_work": str(cap), "tile_classes": str(tile), "family_current_bytes": "0", "query_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        width = min(classes, tile); tiles = (classes + width - 1) // width
        if cached and traversed:
            cache = {"cache_requested": 1, "cache_prepared": 1, "right_cache_rows": classes,
                     "right_cache_payload_bytes": classes * 32, "right_cache_charge_bytes": classes * 32 + 16,
                     "right_cache_tiles": options[1] * tiles, "right_cache_node_class_cells": options[1] * 5 * classes,
                     "right_topologies_prepared": options[1], "right_cache_options_completed": options[1],
                     "right_cache_response_updates": options[1] * classes * 4, "right_cache_lookups": options[0] * classes * 4}
            self.assertEqual({key: int(row[key]) for key in cache}, cache)
            self.assertGreater(int(row["right_cache_work"]), 0)
            self.assertLessEqual(int(row["right_cache_charge_bytes"]), int(row["query_scratch_peak_bytes"]))
        else:
            self.assertEqual([row[key] for key in CACHE_FIELDS], [str(int(cached))] + ["0"] * (len(CACHE_FIELDS) - 1))
        # Generic tiled counters include extraction; cache counters are its
        # subsets. Count full classes in every actual pass, including tails.
        fill = options[1] if cached and traversed else 0
        cells = classes * ((scored - 1 + gain) * 10 + (bounds * 5 + fill * 5 if cached else bounds * (5 + options[1] * 5)))
        self.assertEqual(int(row["node_class_cells"]), cells)
        self.assertEqual(int(row["tiles"]), (scored - 1 + gain + bounds + fill) * tiles)
        self.assertEqual(int(row["max_tile_classes"]), width if traversed else 0)
        self.assertEqual(scored + covered, domain)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("selector_work", "family_work", "optimization_work")))
        self.assertLessEqual(int(row["work"]), cap)
        self.assertGreaterEqual(int(row["optimization_work"]), sum(int(row[key]) for key in
                                ("identity_work", "score_work", "bound_work", "right_cache_work", "incumbent_work", "final_work")))
        self.assertEqual(int(row["incumbent_node_class_cells"]), gain * 15 * classes)
        self.assertEqual(int(row["incumbent_materialized_nodes"]), gain * 15)
        for key in ("incumbent_work", "incumbent_score_work", "incumbent_topology_copy_bytes"):
            self.assertEqual(bool(int(row[key])), bool(gain))
        self.assertGreaterEqual(int(row["final_work"]), int(row["verification_work"]))
        self.assertGreater(int(row["verification_work"]), 0)
        self.assertGreater(int(row["identity_work"]), 0)
        self.assertEqual(bool(int(row["score_work"])), scored > 1)
        self.assertEqual(bool(int(row["bound_work"])), bool(bounds))
        for budget, limit in (("family", 32 << 20), ("output", 32 << 20), ("query", 8 << 20)):
            self.assertEqual(int(row[budget + "_limit_bytes"]), limit)
            self.assertGreater(int(row[budget + "_peak_bytes"]), 0)
            self.assertLessEqual(int(row[budget + "_peak_bytes"]), limit)
            self.assertGreater(int(row[budget + "_allocations"]), 0)
        self.assertGreater(int(row["output_current_bytes"]), 0)
        self.assertLessEqual(int(row["output_current_bytes"]), int(row["output_peak_bytes"]))
        self.assertGreaterEqual(int(row["family_tracked_copy_bytes"]), int(row["source_copy_bytes"]))
        self.assertGreater(int(row["source_copy_bytes"]), 0)
        self.assertGreaterEqual(int(row["output_tracked_copy_bytes"]),
                                int(row["topology_copy_bytes"]) + int(row["incumbent_topology_copy_bytes"]))
        self.assertGreater(int(row["topology_copy_bytes"]), 0)
        self.assertGreater(int(row["query_tracked_copy_bytes"]), 0)
        self.assertLessEqual(int(row["reserved_bytes"]), 512 << 20)
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "converged", "plateau", "contextual_ua")))
        return row

    def failure(self, actual, committed, forbidden):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertEqual(sum((self.rows(actual, mode + " ") for mode in MODES), []), [])
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertFalse(forbidden.exists())

    def test_cached_work_byte_and_reservation_stops_never_fallback_or_publish(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-cache-stops-") as temporary:
            root = Path(temporary); paths = self.inputs(root)
            actual = self.produce(MODES[2], paths); self.retired(actual)
            baseline = self.joint_row(actual, MODES[2], 22, 20, 2, 1)
            work_cap = int(baseline["work"]) - 1
            preparations = [self.row(actual, "rs_fold_input " + name + " ") for name in ("carrier", "s0", "s1")]
            self.assertGreater(work_cap, max(int(row["prepare_work"]) for row in preparations))
            aggregate_cap = int(baseline["reserved_bytes"]) - 1
            self.assertGreater(aggregate_cap, max(int(row["reserved_bytes"]) for row in preparations))
            suffix = root / "must-not-run.pb"
            for flags in (("--max-node-site-work", str(work_cap)), ("--controller-bytes", "64"),
                          ("--score-bytes", "64"), ("--aggregate-bytes", str(aggregate_cap))):
                with self.subTest(flags=flags):
                    actual = self.invoke(prefix(paths) + 'rs_part_bnb_cached(winner,carrier,6,s0,s1);'
                                         f'rs_checkpoint(carrier,"{suffix}");', flags)
                    self.failure(actual, 9, suffix)
                    self.assertTrue(any(text in actual.stderr for text in
                                        ("limit", "budget", "exceeds", "allocation")), actual.stderr)

    def test_cached_runtime_domain_and_handle_errors_preserve_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-cache-invalid-") as temporary:
            root = Path(temporary); paths = self.inputs(root); suffix = root / "must-not-run.pb"
            arguments = ("winner,missing,6,s0,s1", "winner,carrier,6,missing,s1", "winner,carrier,6,s0,missing",
                         "carrier,carrier,6,s0,s1", *(f"winner,carrier,{size},s0,s1" for size in (0, 3, 8)),
                         "winner,carrier,18446744073709551615,s0,s1")
            for argument in arguments:
                actual = self.invoke(prefix(paths) + f'rs_part_bnb_cached({argument});'
                                     f'rs_checkpoint(carrier,"{suffix}");')
                self.failure(actual, 9, suffix)
            actual = self.invoke(prefix(paths) + f'load(raw,"{paths[0]}");'
                                 'rs_part_bnb_cached(winner,carrier,6,raw,s1);'
                                 f'rs_checkpoint(carrier,"{suffix}");')
            self.failure(actual, 10, suffix)
            actual = self.invoke(prefix(paths) + 'rs_drop(s1);rs_part_bnb_cached(winner,carrier,6,s0,s1);'
                                 f'rs_checkpoint(carrier,"{suffix}");')
            self.failure(actual, 10, suffix)
            reference, masks = data(); changed = [list(values) for values in masks]; changed[0][0] = 1
            bad = root / "different-observations.pb"; bad.write_bytes(encoded(display(1, 0, True), reference, changed))
            actual = self.invoke(prefix((paths[0], bad, paths[2])) + 'rs_part_bnb_cached(winner,carrier,6,s0,s1);'
                                 f'rs_checkpoint(carrier,"{suffix}");')
            self.failure(actual, 9, suffix)

    def test_authored_cached_row_checked_bindings_and_submission_atomicity(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-cache-syntax-") as temporary:
            script = Path(temporary) / "commands.l3"
            valid = ("rs_part_bnb_cached(out,missing,6,s0,s1);",
                     "const leaves=2*3;rs_part_bnb_cached(out,missing,leaves,s0,s1);",
                     "rs_part_bnb_cached(out,missing,0,s0,s1);",
                     "rs_part_bnb_cached(out,missing,18446744073709551615,s0,s1)",
                     "sample_batch(sampled,raw,1979,12,1);rs_part_display(displayed,missing,6,s0,s1,0,0);"
                     "rs_part_joint(joint,missing,6,s0,s1);rs_part_bnb(plain,missing,6,s0,s1);"
                     "rs_part_bnb_cached(cached,missing,6,s0,s1);")
            for text in valid:
                script.write_text(text, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = ("rs_part_bnb_cached();", "rs_part_bnb_cached(out,carrier,6,s0);",
                       "rs_part_bnb_cached(out,carrier,6,s0,s1,0);", 'rs_part_bnb_cached("out",carrier,6,s0,s1);',
                       "rs_part_bnb_cached(out,carrier,-1,s0,s1);", "rs_part_bnb_cached(out,carrier,1+,s0,s1);",
                       "rs_part_bnb_cached(out,carrier,18446744073709551616,s0,s1);",
                       "rs_part_bnb_cached(out,carrier,6,s0,s1) objects;")
            for text in invalid:
                with self.subTest(text=text):
                    script.write_text("help;" + text, encoding="ascii")
                    actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual(actual.returncode, 1, actual.stderr)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("committed_commands=0;", actual.stderr)
                    self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
