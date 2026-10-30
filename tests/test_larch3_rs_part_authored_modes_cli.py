#!/usr/bin/env python3
"""All authored expression prefixes and four ordered three-donor policies."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_part_three_cli import (
    LEFT, RIGHT, data, display, encoded, inside, named, oracle, prefix, wire_checkpoint,
)

MODES = ("rs_part_joint3", "rs_part_bnb3", "rs_part_bnb_cached3", "rs_part_bnb_cached_early3")
LEGACY = ("rs_part_joint", "rs_part_bnb", "rs_part_bnb_cached", "rs_part_bnb_cached_early")
CACHE_FIELDS = ("cache_requested", "cache_prepared", "right_cache_rows", "right_cache_payload_bytes",
                "right_cache_charge_bytes", "right_cache_work", "right_cache_tiles", "right_cache_node_class_cells",
                "right_topologies_prepared", "right_cache_options_completed", "right_cache_response_updates", "right_cache_lookups")
WORK, CLI_CALLS = 1000000000, 0

# This is the complete authored prefix set, including the old sixteen. The
# literals are deliberately independent of the production selector tables.
PREFIX_EXAMPLES = (
    ("sample", "out,raw,1,0"), ("sample_batch", "out,raw,1,0,1"),
    ("extract", "out,tree,0"), ("extract_many", "out,tree,0,1,2,3"),
    ("rs_context", "carrier,0"), ("rs_context_envelopes", "carrier,0,grammar,0,0"),
    ("rs_context_optimize", "out,carrier,0,grammar,0,0"),
    ("rs_spr_descent", "out,carrier,1"), ("rs_spr_descent_reuse", "out,carrier,1,1"),
    ("rs_part_display", "out,carrier,7,s0,s1,0,0"),
    *((command, "out,carrier,7,s0,s1") for command in LEGACY),
    *((command, "out,carrier,7,s0,s1,s2") for command in MODES),
)


class RsPartAuthoredModesCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK),
                               "--tile-sites", "1", *flags], input=script, text=True,
                              capture_output=True, timeout=30)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "authored-three-donor-modes-cli", "cli_invocations": CLI_CALLS}, sort_keys=True))

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def row(self, actual, tag):
        rows = self.rows(actual, tag)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root, domain, pairs=((0, 0), (1, 1), (2, 0), (3, 2))):
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb", "s2.pb"))
        for i, (path, pair) in enumerate(zip(paths, pairs)):
            path.write_bytes(encoded(display(*pair, donor=i != 0), *domain))
        return paths

    def produce(self, command, paths, checkpoint=None, donors=("s0", "s1", "s2"),
                flags=(), expression="7", declarations=""):
        saved = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return self.invoke(prefix(paths) + declarations +
                           f'{command}(winner,carrier,{expression},{",".join(donors)});' +
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_drop(s2);rs_score(winner);' +
                           saved + 'rs_drop(winner);objects;', flags)

    def scientific(self, actual, command, domain, left=(0, 1, 2, 3), right=(0, 1, 2), width=1):
        # The existing workspace default is sixteen classes; CLI tiling can
        # reduce it. Native tests independently exercise an explicit width26.
        width = min(width, 16)
        scores, selected, classes, early = oracle(domain, left, right, width)
        _, _, _, full = oracle(domain, left, right, len(classes))
        policy = MODES.index(command) if command in MODES else LEGACY.index(command)
        bnb, cached, cutting = policy > 0, policy > 1, policy > 2
        expected = early if cutting else full
        total, ua = scores[selected]
        row = self.row(actual, command + " winner ")
        count = len(left) * len(right)
        prefixes = 0 if bnb and count == 1 else len(left)
        cache_prepared = cached and count != 1
        wanted = dict(status="complete", scope="frozen_context_two_slot_family", total=str(total), ua=str(ua),
                      verified_total=str(total), verified_ua=str(ua), seed_total=str(scores[0][0]), seed_ua=str(scores[0][1]),
                      seed_verified="1", part_leaves="7", left_leaves="4", right_leaves="3",
                      left_options=str(len(left)), right_options=str(len(right)), derivations=str(count),
                      selected_derivation=str(selected), left_choice=str(selected // len(right)), right_choice=str(selected % len(right)),
                      bnb=str(int(bnb)), classes=str(len(classes)), sites=str(len(domain[0])), logical_leaves="9",
                      sources_checked="3" if command in MODES else "2", identity_verifications="1", selector_work="17",
                      verification_nodes="17", verification_classes=str(len(classes)), verification_completed="1",
                      materialized_nodes="17", prepared="1", optimal="1", materialized="1", verified="1", completed="1", published="1",
                      family_current_bytes="0", query_current_bytes="0", output_baseline_bytes="0", tile_classes=str(width),
                      context_classes_completed=str(len(classes)), context_identity_total=str(scores[0][0]),
                      context_baseline_total=str(scores[0][0]), context_baseline_ua=str(scores[0][1]),
                      selected_identity=str(int(selected == 0)), improved=str(int(total < scores[0][0])))
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        if command in MODES:
            self.assertEqual(row["source_count"], "3")
        else:
            self.assertNotIn("source_count", row)  # Existing two-donor row contract.
        if bnb:
            for key in ("candidates_scored", "covered_derivations", "pruned_prefixes"):
                self.assertEqual(int(row[key]), expected[key], key)
            self.assertEqual((int(row["bounds"]), int(row["left_branches"])), (prefixes, prefixes))
        else:
            self.assertEqual((row["candidates_scored"], row["covered_derivations"], row["bounds"]), (str(count), "0", "0"))
        gains = expected["gains"] if bnb else sum(
            scores[i][0] < min(score[0] for score in scores[:i]) for i in range(1, len(scores)))
        for key in ("incumbents_verified", "provisional_gains", "temporary_restorations"):
            self.assertEqual(int(row[key]), gains, key)
        if cache_prepared:
            tiles = (len(classes) + width - 1) // width
            cache = dict(cache_requested=1, cache_prepared=1, right_cache_rows=len(classes),
                         right_cache_payload_bytes=32 * len(classes), right_cache_charge_bytes=32 * len(classes) + 16,
                         right_cache_tiles=len(right) * tiles, right_cache_node_class_cells=len(right) * 5 * len(classes),
                         right_topologies_prepared=len(right), right_cache_options_completed=len(right),
                         right_cache_response_updates=len(right) * len(classes) * 4,
                         right_cache_lookups=4 * (early["bound_class_cells"] if cutting else len(left) * len(classes)))
            self.assertEqual({key: int(row[key]) for key in cache}, cache)
            self.assertGreater(int(row["right_cache_work"]), 0)
            self.assertLessEqual(int(row["right_cache_charge_bytes"]), int(row["query_scratch_peak_bytes"]))
        else:
            self.assertEqual([row[key] for key in CACHE_FIELDS], [str(int(cached))] + ["0"] * (len(CACHE_FIELDS) - 1))
        if cutting:
            self.assertEqual((row["bound_early_cut_requested"], row["bound_tail_lower_bound"]), ("1", "0"))
            for key in ("bound_class_cells", "bound_tiles", "bound_checks", "bound_early_cuts", "bound_skipped_classes", "bound_skipped_tiles"):
                self.assertEqual(int(row[key]), early[key], key)
            self.assertEqual(int(row["bound_class_cells"]) + int(row["bound_skipped_classes"]), prefixes * len(classes))
        else:
            self.assertNotIn("bound_early_cut_requested", row)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), count)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("selector_work", "family_work", "optimization_work")))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "converged", "plateau", "contextual_ua")))
        for budget in ("family", "query", "output"):
            self.assertGreater(int(row[budget + "_peak_bytes"]), 0)
            self.assertLessEqual(int(row[budget + "_peak_bytes"]), int(row[budget + "_limit_bytes"]))
        self.assertGreater(int(row["output_current_bytes"]), 0)
        scored = self.row(actual, "rs_score winner ")
        self.assertEqual(tuple(scored[key] for key in ("total", "ua", "classes", "sites", "logical_leaves")),
                         (str(total), str(ua), str(len(classes)), str(len(domain[0])), "9"))
        for source, retained in (("carrier", "4"), ("s0", "3"), ("s1", "2"), ("s2", "1")):
            dropped = self.row(actual, "rs_drop " + source + " ")
            self.assertEqual((dropped["retained_objects"], dropped["loads"]), (retained, "4"))
        return row

    def checkpoint(self, actual, path, domain, left=(0, 1, 2, 3), right=(0, 1, 2)):
        scores, selected, _, _ = oracle(domain, left, right)
        row = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(row[key] for key in ("status", "completed", "verified", "published")), ("complete", "1", "1", "1"))
        reference, identity, observed, topology = wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(observed, {named(chr(97 + leaf)): values for leaf, values in enumerate(domain[1])})
        self.assertEqual(topology, named(display(left[selected // len(right)], right[selected % len(right)])))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        actual = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(fresh,raw);drop(raw);rs_score(fresh);rs_drop(fresh);objects;')
        self.retired(actual)
        for tag in ("rs_score raw ", "rs_score fresh "):
            row = self.row(actual, tag)
            self.assertEqual((row["total"], row["ua"]), tuple(map(str, scores[selected])))
        return topology

    def test_all_patterns_four_modes_full_owned_witness_and_cli_width_cap(self):
        domain = data()
        scores, selected, classes, _ = oracle(domain)
        self.assertEqual((len(scores), len(domain[0]), len(classes)), (12, 30, 26))
        self.assertLess(scores[selected][0], scores[0][0])
        for alternatives in (LEFT, RIGHT):
            attached = [tuple(tuple(min(cost + (parent != state) for state, cost in enumerate(
                inside(tree, tuple(row[site] for row in domain[1])))) for parent in range(4))
                for site in range(len(domain[0]))) for tree in alternatives]
            self.assertEqual(len(set(attached)), len(alternatives))
        with tempfile.TemporaryDirectory(prefix="ogi-authored-four-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            topologies = []
            for command in MODES:
                path = root / (command + ".pb")
                actual = self.produce(command, paths, path)
                self.retired(actual)
                self.scientific(actual, command, domain)
                topologies.append(self.checkpoint(actual, path, domain))
            self.assertEqual(topologies, [topologies[0]] * 4)
            for width in (5, 26):
                for command in MODES[1:]:
                    actual = self.produce(command, paths, flags=("--tile-sites", str(width), "--storage", "cdra", "--workers", "4"),
                                          expression="leaves", declarations="const leaves=1+2*3;")
                    self.retired(actual)
                    self.scientific(actual, command, domain, width=width)

    def test_source_order_duplicates_and_single_tuple_all_modes(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-authored-order-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            cases = ((("s2", "s1", "s0"), (0, 3, 2, 1), (0, 2, 1)),
                     (("s0", "s0", "s2"), (0, 1, 3), (0, 1, 2)),
                     (("carrier",) * 3, (0,), (0,)))
            for donors, left, right in cases:
                for command in MODES:
                    path = root / (command + donors[0] + str(len(left)) + ".pb")
                    actual = self.produce(command, paths, path, donors=donors)
                    self.retired(actual)
                    row = self.scientific(actual, command, domain, left, right)
                    self.checkpoint(actual, path, domain, left, right)
                    if len(left) == 1:
                        self.assertEqual((row["pinned_sources"], row["selected_identity"], row["improved"]), ("1", "1", "0"))

    def test_positive_early_tail_and_total_tie_keep_full_scientific_output(self):
        domains = (("ACG", ((2, 15, 15),) * 9),
                   ("A", tuple((mask,) for mask in (1, 1, 2, 15, 1, 2, 2, 1, 2))))
        with tempfile.TemporaryDirectory(prefix="ogi-authored-tail-tie-") as temporary:
            root = Path(temporary)
            for index, domain in enumerate(domains):
                right = (0, 1, 2) if index == 0 else (0, 1)
                pairs = ((0, 0), (1, 1), (2, 0), (3, 2 if index == 0 else 0))
                paths = self.inputs(root, domain, pairs)
                scores, selected, classes, early = oracle(domain, right=right)
                if index == 0:
                    self.assertEqual((scores[0], len(classes), early["bound_early_cuts"], early["bound_skipped_classes"]), ((1, 1), 3, 4, 8))
                else:
                    self.assertEqual((selected, scores[0]), (0, (4, 1)))
                    self.assertTrue(any(total == 4 and ua == 0 for total, ua in scores[1:]))
                for command in MODES:
                    path = root / (command + str(index) + ".pb")
                    actual = self.produce(command, paths, path)
                    self.retired(actual)
                    self.scientific(actual, command, domain, right=right)
                    self.checkpoint(actual, path, domain, right=right)

    def failure(self, actual, forbidden, committed=12):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertEqual(sum((self.rows(actual, command + " ") for command in MODES), []), [])
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertFalse(forbidden.exists())

    def test_new_modes_censors_domain_errors_and_incompatible_third_source_are_atomic(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-authored-censors-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            forbidden = root / "must-not-run.pb"
            for command in MODES[1:3]:
                actual = self.produce(command, paths)
                self.retired(actual)
                baseline = self.scientific(actual, command, domain)
                for flags in (("--max-node-site-work", str(int(baseline["work"]) - 1)), ("--controller-bytes", "64"),
                              ("--score-bytes", "64"), ("--aggregate-bytes", str(int(baseline["reserved_bytes"]) - 1))):
                    actual = self.invoke(prefix(paths) + f'{command}(winner,carrier,7,s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");', flags)
                    self.failure(actual, forbidden)
                for args in ("winner,missing,7,s0,s1,s2", "winner,carrier,7,s0,s1,missing", "carrier,carrier,7,s0,s1,s2",
                             "winner,carrier,0,s0,s1,s2", "winner,carrier,3,s0,s1,s2", "winner,carrier,9,s0,s1,s2"):
                    actual = self.invoke(prefix(paths) + f'{command}({args});rs_checkpoint(carrier,"{forbidden}");')
                    if args == "winner,carrier,3,s0,s1,s2":
                        from rs_part_three_partition_advance_oracle import assert_three_leaf_partition_call
                        assert_three_leaf_partition_call(self, actual, command, domain, forbidden,
                                                         display, inside, wire_checkpoint, named)
                    else:
                        self.failure(actual, forbidden)
                changed = [list(row) for row in domain[1]]
                changed[0][0] = 2
                for pair in ((3, 2), (0, 0)):
                    bad = root / "incompatible-third.pb"
                    bad.write_bytes(encoded(display(*pair, donor=True), domain[0], changed))
                    actual = self.invoke(prefix((*paths[:3], bad)) + f'{command}(winner,carrier,7,s0,s1,s2);rs_checkpoint(carrier,"{forbidden}");')
                    self.failure(actual, forbidden)

    def test_legacy_two_donor_four_modes_retain_rows_and_frozen_output(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-authored-legacy-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            topologies = []
            for command in LEGACY:
                path = root / (command + ".pb")
                actual = self.produce(command, paths, path, donors=("s0", "s1"))
                self.retired(actual)
                self.scientific(actual, command, domain, (0, 1, 2), (0, 1))
                topologies.append(self.checkpoint(actual, path, domain, (0, 1, 2), (0, 1)))
            self.assertEqual(topologies, [topologies[0]] * 4)

    def test_all_eighteen_prefixes_frontend_and_submission_atomicity(self):
        self.assertEqual(len(PREFIX_EXAMPLES), 18)
        self.assertEqual(len({command for command, _ in PREFIX_EXAMPLES}), 18)
        with tempfile.TemporaryDirectory(prefix="ogi-authored-prefixes-") as temporary:
            script = Path(temporary) / "commands.l3"
            texts = [f"{command}({args});" for command, args in PREFIX_EXAMPLES]
            for source in (*texts, "".join(texts),
                           "const leaves=1+2*3;" + "".join(f"{command}(out,missing,leaves,s0,s1,s2);" for command in MODES),
                           "".join(f"{command}(out,missing,18446744073709551615,s0,s1,s2);" for command in MODES)):
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for command, args in PREFIX_EXAMPLES:
                for source in (f"{command}();", f"{command}({args}) objects;"):
                    script.write_text("help;" + source, encoding="ascii")
                    actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                    self.assertIn("committed_commands=0;", actual.stderr)
                    self.assertNotIn("ownership imbalance", actual.stderr)
            for command in MODES[1:3]:
                invalid = (f'{command}(out,carrier,7,s0,s1);', f'{command}(out,carrier,7,s0,s1,s2,extra);',
                           f'{command}("out",carrier,7,s0,s1,s2);', f'{command}(out,carrier,-1,s0,s1,s2);',
                           f'{command}(out,carrier,1+,s0,s1,s2);', f'{command}(out,carrier,18446744073709551616,s0,s1,s2);')
                for source in invalid:
                    script.write_text("help;" + source, encoding="ascii")
                    actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                    self.assertIn("committed_commands=0;", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
