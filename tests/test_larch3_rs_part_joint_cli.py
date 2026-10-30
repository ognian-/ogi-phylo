#!/usr/bin/env python3
"""Coherent fixed-context joint search, stable TOTAL ties and actual BnB."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded
from test_larch3_rs_part_display_cli import data, display, independent_score
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_spr_sweep_cli import named

WORK = 1000000000


def prefix(paths):
    return "".join(f'load(raw_{name},"{path}");rs_fold_input({name},raw_{name});drop(raw_{name});'
                   for name, path in zip(("carrier", "s0", "s1"), paths))


class RsPartJointCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK),
                               "--tile-sites", "4", *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def row(self, actual, tag):
        found = self.rows(actual, tag)
        self.assertEqual(len(found), 1, actual.stdout)
        return found[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root, improving=True):
        reference, masks = data()
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb"))
        trees = (display(0, 1 if improving else 0), display(1, 0, True), display(2, 1, True))
        for path, tree in zip(paths, trees):
            path.write_bytes(encoded(tree, reference, masks))
        return paths

    def full_score(self, actual, tag, total, ua):
        row = self.row(actual, tag); reference, masks = data()
        payloads = set(map(tuple, masks))
        entries = sum(mask != 1 << "ACGT".index(reference[site])
                      for values in payloads for site, mask in enumerate(values))
        classes = len({(reference[site], tuple(values[site] for values in masks))
                       for site in range(len(reference))})
        self.assertEqual((len(payloads), entries, classes), (7, 32, 6))
        wanted = {"status": "complete", "completed": "1", "total": str(total), "ua": str(ua),
                  "sites": "8", "classes": "6", "logical_leaves": "8", "physical_leaves": "8",
                  "payloads": str(len(payloads)), "observation_entries": str(entries)}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        return row

    def checkpoint(self, actual, path, total, ua, tree):
        row = self.row(actual, "rs_checkpoint winner ")
        wanted = {"status": "complete", "completed": "1", "verified": "1", "published": "1",
                  "total": str(total), "ua": str(ua), "verified_total": str(total), "verified_ua": str(ua),
                  "source_score_completed": "1", "reload_score_completed": "1", "compatibility_completed": "1",
                  "observations_compatible": "1", "topology": "explicit_binary", "normalization": "explicit_binary",
                  "reload_normalization": "input_order_left_comb", "writer_peak_bytes": "65552",
                  "writer_current_bytes": "0", "reload_graph_current_bytes": "0",
                  "reload_fold_current_bytes": "0", "query_current_bytes": "0"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(row["normalization"], self.row(actual, "rs_score winner ")["normalization"])
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(row["encoded_bytes"], row["bytes_written"])
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        reference, masks = data(); ref, identity, observed, topology = wire_checkpoint(path)
        self.assertEqual((ref, identity, observed),
                         (reference.encode(), b"synthetic-rs-stage1",
                          {named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(masks)}))
        self.assertEqual(topology, named(tree))
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(child) for child in part)
        self.assertEqual(independent_score(unname(topology)), (total, ua))
        return topology

    def fresh_reload(self, path, total, ua):
        actual = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(restored,raw);drop(raw);'
                             'rs_score(restored);rs_drop(restored);objects;')
        self.retired(actual)
        self.full_score(actual, "rs_score raw ", total, ua)
        self.full_score(actual, "rs_score restored ", total, ua)

    def produce(self, command, paths, path=None, flags=(), selector=6, donors=("s0", "s1"), declarations=""):
        saved = f'rs_checkpoint(winner,"{path}");' if path else ""
        return self.invoke(prefix(paths) + declarations + 'rs_score(carrier);'
                           f'{command}(winner,carrier,{selector},{donors[0]},{donors[1]});'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_score(winner);' +
                           saved + 'rs_drop(winner);objects;', flags)

    def test_same_domain_off_on_strict_progress_first_total_tie_and_owned_outputs(self):
        # Reorder the qualified six-tuple display fixture:00is22,01is20,
        # and later10ties20. The coherent minimum is20, not relaxed18.
        expected = tuple(independent_score(display(left, right)) for left in range(3) for right in (1, 0))
        self.assertEqual(expected, ((22, 2), (20, 2), (20, 2), (22, 2), (22, 2), (22, 2)))
        self.assertEqual(min(range(6), key=lambda ordinal: expected[ordinal][0]), 1)
        with tempfile.TemporaryDirectory(prefix="ogi-part-joint-strict-") as temporary:
            root = Path(temporary); paths = self.inputs(root); outputs = []
            for command in ("rs_part_joint", "rs_part_bnb"):
                with self.subTest(command=command):
                    path = root / (command + ".pb"); actual = self.produce(command, paths, path)
                    self.retired(actual)
                    self.joint_row(actual, command, 22, 20, 1)
                    self.full_score(actual, "rs_score carrier ", 22, 2)
                    self.full_score(actual, "rs_score winner ", 20, 2)
                    outputs.append(self.checkpoint(actual, path, 20, 2, display(0, 0)))
                    self.fresh_reload(path, 20, 2)
                    self.source_retirement(actual)
            self.assertEqual(outputs[0], outputs[1])
            path = root / "bnb-cdra-one-column.pb"; cap = 1000000000000
            flags = ("--storage", "cdra", "--workers", "4", "--tile-sites", "1",
                     "--max-node-site-work", str(cap))
            actual = self.produce("rs_part_bnb", paths, path, flags, selector="part",
                                  declarations="const leaves=2*3;const part=leaves;")
            self.retired(actual)
            self.joint_row(actual, "rs_part_bnb", 22, 20, 1, tile=1, cap=cap)
            self.checkpoint(actual, path, 20, 2, display(0, 0))
            self.fresh_reload(path, 20, 2)

    def test_identity_total_tie_and_single_tuple_are_completed_without_forced_gain(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-joint-identity-") as temporary:
            root = Path(temporary); paths = self.inputs(root, improving=False)
            for command in ("rs_part_joint", "rs_part_bnb"):
                with self.subTest(command=command, domain=6):
                    path = root / (command + "-identity.pb"); actual = self.produce(command, paths, path)
                    self.retired(actual)
                    self.joint_row(actual, command, 20, 20, 0)
                    self.full_score(actual, "rs_score winner ", 20, 2)
                    self.checkpoint(actual, path, 20, 2, display(0, 0))
                    self.fresh_reload(path, 20, 2)
            paths = self.inputs(root, improving=True)
            for command in ("rs_part_joint", "rs_part_bnb"):
                with self.subTest(command=command, domain=1):
                    actual = self.produce(command, paths, donors=("carrier", "carrier"))
                    self.retired(actual)
                    self.joint_row(actual, command, 22, 22, 0, options=(1, 1))
                    self.full_score(actual, "rs_score winner ", 22, 2)

    def source_retirement(self, actual):
        for source, remaining in (("carrier", "3"), ("s0", "2"), ("s1", "1")):
            row = self.row(actual, "rs_drop " + source + " ")
            self.assertEqual((row["retained_objects"], row["loads"]), (remaining, "3"))

    def joint_row(self, actual, command, seed, total, ordinal, options=(3, 2), tile=4, cap=WORK):
        row = self.row(actual, command + " winner ")
        bnb = command == "rs_part_bnb"; domain = options[0] * options[1]; gain = int(total < seed)
        if not bnb:
            scored, covered, bounds, pruned = domain, 0, 0, 0
        elif domain == 1:
            scored, covered, bounds, pruned = 1, 0, 0, 0
        elif gain:
            scored, covered, bounds, pruned = 2, 4, 3, 2
        else:
            scored, covered, bounds, pruned = 1, 5, 3, 3
        wanted = {"status": "complete", "scope": "frozen_context_two_slot_family", "total": str(total), "ua": "2",
                  "verified_total": str(total), "verified_ua": "2", "seed_total": str(seed), "seed_ua": "2", "seed_verified": "1",
                  "part_leaves": "6", "left_leaves": "3", "right_leaves": "3", "left_options": str(options[0]),
                  "right_options": str(options[1]), "derivations": str(domain), "left_choice": str(ordinal // options[1]),
                  "right_choice": str(ordinal % options[1]), "selected_derivation": str(ordinal), "bnb": str(int(bnb)),
                  "candidates_scored": str(scored), "covered_derivations": str(covered), "left_branches": str(0 if bnb and domain == 1 else options[0]),
                  "right_branches": str(scored - 1), "bounds": str(bounds), "pruned_prefixes": str(pruned),
                  "identity_verifications": "1", "incumbents_verified": str(gain), "provisional_gains": str(gain),
                  "temporary_restorations": str(gain), "output_baseline_bytes": "0", "selected_identity": str(int(ordinal == 0)),
                  "improved": str(gain), "prepared": "1", "optimal": "1", "materialized": "1", "verified": "1", "completed": "1",
                  "classes": "6", "sites": "8", "logical_leaves": "8", "sources_checked": "2", "pinned_sources": "1" if domain == 1 else "3",
                  "family_prepared": "1", "context_identity_total": str(seed), "context_baseline_total": str(seed),
                  "context_baseline_ua": "2", "context_classes_completed": "6", "selector_work": "15",
                  "verification_nodes": "15", "verification_classes": "6", "verification_completed": "1", "materialized_nodes": "15",
                  "max_work": str(cap), "tile_classes": str(tile), "family_current_bytes": "0", "query_current_bytes": "0", "published": "1"}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(scored + covered, domain)
        self.assertLess(int(row["anchor_cut"]), 15)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("selector_work", "family_work", "optimization_work")))
        self.assertLessEqual(int(row["work"]), cap)
        self.assertGreater(int(row["identity_work"]), 0)
        self.assertEqual(bool(int(row["score_work"])), scored > 1)
        self.assertEqual(bool(int(row["bound_work"])), bool(bounds))
        self.assertGreaterEqual(int(row["final_work"]), int(row["verification_work"]))
        self.assertGreater(int(row["verification_work"]), 0)
        self.assertEqual(int(row["incumbent_node_class_cells"]), gain * 15 * 6)
        self.assertEqual(int(row["incumbent_materialized_nodes"]), gain * 15)
        for key in ("incumbent_work", "incumbent_score_work", "incumbent_topology_copy_bytes"):
            self.assertEqual(bool(int(row[key])), bool(gain), key)
        if bounds or scored > 1:
            self.assertEqual(int(row["max_tile_classes"]), tile)
            self.assertGreater(int(row["tiles"]), 0)
            self.assertGreater(int(row["node_class_cells"]), 0)
        else:
            self.assertEqual([row[key] for key in ("max_tile_classes", "tiles", "node_class_cells")], ["0"] * 3)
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
        self.assertLessEqual(int(row["reserved_bytes"]), 512 << 20)
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "converged", "plateau", "contextual_ua")))
        return row

    def failure(self, actual, committed, forbidden):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertEqual(self.rows(actual, "rs_part_joint ") + self.rows(actual, "rs_part_bnb "), [])
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertFalse(forbidden.exists())

    def test_resource_stops_withdraw_output_and_never_publish_scoped_optimal(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-joint-stops-") as temporary:
            root = Path(temporary); paths = self.inputs(root)
            actual = self.produce("rs_part_bnb", paths); self.retired(actual)
            baseline = self.joint_row(actual, "rs_part_bnb", 22, 20, 1)
            work_cap = int(baseline["work"]) - 1
            prepared = [self.row(actual, "rs_fold_input " + name + " ") for name in ("carrier", "s0", "s1")]
            self.assertGreater(work_cap, max(int(row["prepare_work"]) for row in prepared))
            aggregate_cap = int(baseline["reserved_bytes"]) - 1
            self.assertGreater(aggregate_cap, max(int(row["reserved_bytes"]) for row in prepared))
            suffix = root / "must-not-run.pb"
            for flags in (("--max-node-site-work", str(work_cap)), ("--controller-bytes", "64"),
                          ("--score-bytes", "64"), ("--aggregate-bytes", str(aggregate_cap))):
                with self.subTest(flags=flags):
                    actual = self.invoke(prefix(paths) + 'rs_part_bnb(winner,carrier,6,s0,s1);'
                                         f'rs_checkpoint(carrier,"{suffix}");', flags)
                    self.failure(actual, 9, suffix)
                    self.assertTrue(any(text in actual.stderr for text in
                                        ("limit", "budget", "exceeds", "allocation")), actual.stderr)

    def test_runtime_domain_handle_selector_errors_preserve_exact_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-joint-invalid-") as temporary:
            root = Path(temporary); paths = self.inputs(root); suffix = root / "must-not-run.pb"
            for command in ("rs_part_joint", "rs_part_bnb"):
                arguments = ("winner,missing,6,s0,s1", "winner,carrier,6,missing,s1",
                             "winner,carrier,6,s0,missing", "carrier,carrier,6,s0,s1",
                             *(f"winner,carrier,{size},s0,s1" for size in (0, 3, 8)),
                             "winner,carrier,18446744073709551615,s0,s1")
                for argument in arguments:
                    with self.subTest(command=command, arguments=argument):
                        actual = self.invoke(prefix(paths) + f'{command}({argument});'
                                             f'rs_checkpoint(carrier,"{suffix}");')
                        self.failure(actual, 9, suffix)
                actual = self.invoke(prefix(paths) + f'load(raw,"{paths[0]}");'
                                     f'{command}(winner,carrier,6,raw,s1);rs_checkpoint(carrier,"{suffix}");')
                self.failure(actual, 10, suffix)
                actual = self.invoke(prefix(paths) + 'rs_drop(s1);' +
                                     f'{command}(winner,carrier,6,s0,s1);rs_checkpoint(carrier,"{suffix}");')
                self.failure(actual, 10, suffix)
                reference, masks = data(); changed = [list(values) for values in masks]; changed[0][0] = 1
                bad = root / (command + "-different-observations.pb")
                bad.write_bytes(encoded(display(1, 0, True), reference, changed))
                actual = self.invoke(prefix((paths[0], bad, paths[2])) +
                                     f'{command}(winner,carrier,6,s0,s1);rs_checkpoint(carrier,"{suffix}");')
                self.failure(actual, 9, suffix)

    def test_authored_policy_rows_checked_expressions_and_submission_atomicity(self):
        with tempfile.TemporaryDirectory(prefix="ogi-part-joint-syntax-") as temporary:
            script = Path(temporary) / "commands.l3"
            valid = (
                "rs_part_joint(out,missing,6,s0,s1);",
                "rs_part_bnb(out,missing,6,s0,s1);",
                "const leaves=2*3;rs_part_bnb(out,missing,leaves,s0,s1);",
                "rs_part_joint(out,missing,0,s0,s1);",
                "rs_part_bnb(out,missing,18446744073709551615,s0,s1)",
                "sample_batch(sampled,raw,1979,12,1);rs_part_display(out,missing,6,s0,s1,0,0);"
                "rs_part_joint(joint,missing,6,s0,s1);rs_part_bnb(bnb,missing,6,s0,s1);",
            )
            for text in valid:
                script.write_text(text, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for command in ("rs_part_joint", "rs_part_bnb"):
                invalid = (f"{command}();", f"{command}(out,carrier,6,s0);",
                           f"{command}(out,carrier,6,s0,s1,0);", f'{command}("out",carrier,6,s0,s1);',
                           f"{command}(out,carrier,-1,s0,s1);", f"{command}(out,carrier,1+,s0,s1);",
                           f"{command}(out,carrier,18446744073709551616,s0,s1);",
                           f"{command}(out,carrier,6,s0,s1) objects;")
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
