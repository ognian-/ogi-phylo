#!/usr/bin/env python3
"""One complete legal rooted SPR neighborhood, fixed identity and owned output."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded, objective
from test_larch3_rs_checkpoint_cli import wire_checkpoint

SOURCE = ((("a", "b"), "c"), "d")
NONE = (1 << 64) - 1


def data():
    # First pattern has weight two. Last is explicit missing at every leaf,
    # with a distinct reference; every original site and mask must survive.
    columns = [(1, 2, 1, 2)] * 2 + [(1, 1, 2, 2), (15, 15, 15, 15)]
    return "AAAG", [[column[leaf] for column in columns] for leaf in range(4)]


def members(tree):
    if isinstance(tree, str):
        return frozenset((tree,))
    return members(tree[0]) | members(tree[1])


def subtrees(tree):
    if isinstance(tree[1], str):
        return [tree]
    return [tree, *subtrees(tree[1][0]), *subtrees(tree[1][1])]


def untag(tree):
    if isinstance(tree[1], str):
        return tree[1]
    return untag(tree[1][0]), untag(tree[1][1])


def remove(tree, cut):
    """Remove one clade, then suppress exactly its now-unary parent."""
    if isinstance(tree[1], str):
        raise AssertionError((tree, cut))
    left, right = tree[1]
    if left[0] == cut:
        return right, right[0]
    if right[0] == cut:
        return left, left[0]
    side = 0 if any(node[0] == cut for node in subtrees(left)) else 1
    residual, bridge = remove((left, right)[side], cut)
    return (tree[0], (residual, right) if side == 0 else (left, residual)), bridge


def insert(tree, target, cut):
    if tree[0] == target:
        return untag(tree), cut
    if isinstance(tree[1], str):
        return tree[1]
    return insert(tree[1][0], target, cut), insert(tree[1][1], target, cut)


def neighborhood(tree, reference, masks):
    """Immutable tuple surgery plus independent full endpoint assignments.

    The oracle scores each resulting whole tree. It does not use the shipped
    directional messages, tripod join, class sums or per-cut accumulator.
    """
    leaves = sorted(members(tree)); ids = {leaf: rank for rank, leaf in enumerate(leaves)}
    def number(part):
        if isinstance(part, tuple):
            number(part[0]); number(part[1]); ids[part] = len(ids)
    number(tree)
    def tag(part):
        return ids[part], part if isinstance(part, str) else (tag(part[0]), tag(part[1]))
    tagged = tag(tree)
    baseline = objective(tree, reference, masks)
    result = {"tree": tree, "seed": baseline, "score": baseline, "cut": NONE,
              "target": NONE, "cuts": 0, "moves": 0, "eligible": 0, "ordinal": 0}
    candidates = [tree]
    for cut, cut_id in sorted(ids.items(), key=lambda pair: pair[1]):
        if cut == tree:
            continue
        result["cuts"] += 1; residual, bridge = remove(tagged, cut_id)
        targets = sorted(node[0] for node in subtrees(residual) if node[0] != bridge)
        result["eligible"] += bool(targets)
        for target in targets:
            moved = insert(residual, target, cut); candidates.append(moved); result["moves"] += 1
            score = objective(moved, reference, masks)
            if score[0] < result["score"][0]:
                result.update(tree=moved, score=score, cut=cut_id, target=target, ordinal=result["moves"])
    result["relaxed"] = sum(min(objective(candidate, ref, [[row[site]] for row in masks])[0]
                                for candidate in candidates) for site, ref in enumerate(reference))
    return result


def clades(tree):
    if isinstance(tree, bytes):
        return frozenset((tree,)), set()
    left, a = clades(tree[0]); right, b = clades(tree[1]); whole = left | right
    return whole, a | b | {whole}


def named(tree):
    if isinstance(tree, str):
        return f"{tree}-full-original-profile-name".encode()
    return named(tree[0]), named(tree[1])


class RsSprSweepCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=script,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        self.assertEqual(tuple(self.rows(actual, "objects ")[-1][key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    def complete(self, actual, expected, classes, sites, tile):
        rows = self.rows(actual, "rs_spr_sweep "); self.assertEqual(len(rows), 1, actual.stdout); row = rows[0]
        improved = expected["cut"] != NONE; no_eligible = expected["moves"] == 0
        wanted = {"status": "complete", "scope": "full_legal_rooted_binary_spr", "completed": "1", "verified": "1",
                  "prepared": "1", "published": "1", "seed_verified": "1", "verification_completed": "1", "query_current_bytes": "0",
                  "improved": str(int(improved)), "plateau": str(int(not improved and not no_eligible)),
                  "no_eligible": str(int(no_eligible)), "classes": str(classes), "sites": str(sites),
                  "seed_total": str(expected["seed"][0]), "seed_ua": str(expected["seed"][1]),
                  "total": str(expected["score"][0]), "ua": str(expected["score"][1]),
                  "verified_total": str(expected["score"][0]), "verified_ua": str(expected["score"][1]),
                  "selected_cut": str(expected["cut"]), "selected_target": str(expected["target"]),
                  "cuts": str(expected["cuts"]), "cuts_started": str(expected["cuts"]), "cuts_completed": str(expected["cuts"]),
                  "moves": str(expected["moves"]), "moves_scored": str(expected["moves"]),
                  "winner_attempts": str(int(improved)), "winner_verified": str(int(improved))}
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        nodes = 2 * len(members(expected["tree"])) - 1
        self.assertEqual((int(row["nodes"]), int(row["logical_leaves"]), int(row["materialized_nodes"])),
                         (nodes, len(members(expected["tree"])), nodes))
        self.assertEqual(int(row["tiles"]), expected["eligible"] * ((classes + tile - 1) // tile))
        self.assertEqual(int(row["classes_completed"]), classes if expected["eligible"] else 0)
        self.assertEqual(int(row["target_class_cells"]), expected["moves"] * classes)
        self.assertEqual(int(row["inside_node_class_cells"]), expected["eligible"] * (nodes - 1) * classes)
        self.assertEqual(int(row["outside_node_class_cells"]), (expected["moves"] + expected["eligible"]) * classes)
        self.assertEqual(int(row["max_tile_classes"]), min(tile, classes))
        self.assertGreater(int(row["seed_work"]), 0); self.assertGreater(int(row["verification_work"]), 0)
        self.assertGreater(int(row["output_current_bytes"]), 0); self.assertGreater(int(row["query_peak_bytes"]), 0)
        phases = sum(int(row[key]) for key in ("prepare_work", "seed_work", "search_work", "winner_work", "verification_work"))
        self.assertGreater(int(row["work"]), phases)
        self.assertEqual(int(row["winner_materialized_nodes"]), nodes if improved else 0)
        self.assertEqual(bool(int(row["winner_score_work"])), improved)
        self.assertTrue(all(key not in row for key in ("global_optimal", "all_optimal", "converged", "no_winner", "pruned")))
        return row

    def test_weighted_whole_pattern_winner_retired_sources_and_fresh_checkpoint(self):
        reference, masks = data(); expected = neighborhood(SOURCE, reference, masks)
        self.assertEqual((expected["seed"], expected["score"], expected["cut"], expected["target"], expected["ordinal"]),
                         ((6, 1), (4, 0), 1, 3, 6))
        self.assertEqual((expected["cuts"], expected["moves"], expected["eligible"], expected["relaxed"]), (6, 18, 5, 3))
        self.assertLess(expected["relaxed"], expected["score"][0])
        observations = (reference.encode(), b"synthetic-rs-stage1",
                        {named(chr(97 + leaf)): tuple(row) for leaf, row in enumerate(masks)})
        with tempfile.TemporaryDirectory(prefix="ogi-spr-winner-") as temporary:
            root = Path(temporary); source = root / "source.pb"; source.write_bytes(encoded(SOURCE, reference, masks))
            for storage, workers, tile in (("chain", "1", 1), ("cdra", "4", 2)):
                with self.subTest(storage=storage, workers=workers, tile=tile):
                    output = root / f"winner-{storage}.pb"; copy = root / f"copy-{storage}.pb"
                    flags = ("--storage", storage, "--workers", workers, "--tile-sites", str(tile))
                    sweep_flags = flags + (("--max-node-site-work", "1000000000000") if storage == "chain" else ())
                    actual = self.invoke(f'load(raw,"{source}");rs_fold(carrier,raw);drop(raw);rs_score(carrier);'
                        'rs_spr_sweep(winner,carrier);rs_drop(carrier);rs_fold_stats(winner);rs_score(winner);'
                        f'rs_checkpoint(winner,"{output}");rs_drop(winner);objects;', sweep_flags)
                    self.retired(actual); result = self.complete(actual, expected, 3, 4, tile)
                    if storage == "chain":self.assertEqual(result["max_work"], "1000000000000")
                    self.assertEqual([(int(row["total"]), int(row["ua"])) for row in self.rows(actual, "rs_score ")], [(6, 1), (4, 0)])
                    self.assertEqual(self.rows(actual, "rs_fold_stats ")[0]["normalization"], "explicit_binary")
                    checkpoint = self.rows(actual, "rs_checkpoint ")[0]
                    self.assertEqual(tuple(checkpoint[key] for key in ("completed", "verified", "published", "total", "ua")), ("1", "1", "1", "4", "0"))
                    ref, identity, rows, topology = wire_checkpoint(output)
                    self.assertEqual((ref, identity, rows), observations); self.assertEqual(clades(topology), clades(named(expected["tree"])))
                    fresh = self.invoke(f'load(raw,"{output}");rs_fold(restored,raw);drop(raw);rs_score(restored);'
                        f'rs_checkpoint(restored,"{copy}");rs_drop(restored);objects;', flags)
                    self.retired(fresh)
                    self.assertEqual([(row["total"], row["ua"]) for row in self.rows(fresh, "rs_score ")], [("4", "0")])
                    ref, identity, rows, topology = wire_checkpoint(copy)
                    self.assertEqual((ref, identity, rows), observations); self.assertEqual(clades(topology), clades(named(expected["tree"])))
                    for path in (output, copy):self.assertEqual(list(root.glob(path.name + ".tmp.*")), [])

    def test_complete_plateau_identity_ties_and_no_eligible_root_leaf_are_distinct(self):
        cases = ((SOURCE, "A", [[2], [2], [1], [1]], (1, 0)), ("a", "G", [[15]], (0, 0)))
        with tempfile.TemporaryDirectory(prefix="ogi-spr-identity-") as temporary:
            source = Path(temporary) / "source.pb"
            for tree, reference, masks, score in cases:
                with self.subTest(tree=tree):
                    expected = neighborhood(tree, reference, masks); self.assertEqual(expected["score"], score)
                    self.assertEqual((expected["cut"], expected["target"]), (NONE, NONE))
                    source.write_bytes(encoded(tree, reference, masks))
                    actual = self.invoke(f'load(raw,"{source}");rs_fold(carrier,raw);drop(raw);rs_spr_sweep(winner,carrier);'
                        'rs_drop(carrier);rs_score(winner);rs_drop(winner);objects;', ("--tile-sites", "1"))
                    self.retired(actual); self.complete(actual, expected, 1, 1, 1)
                    self.assertEqual([(int(row["total"]), int(row["ua"])) for row in self.rows(actual, "rs_score ")], [score])

    def test_authored_shapes_and_censored_search_never_publish_or_run_suffix(self):
        reference, masks = data()
        with tempfile.TemporaryDirectory(prefix="ogi-spr-staging-") as temporary:
            root = Path(temporary); source = root / "source.pb"; script = root / "query.l3"
            source.write_bytes(encoded(SOURCE, reference, masks))
            script.write_text("rs_spr_sweep(winner,absent);", encoding="ascii")
            checked = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((checked.returncode, checked.stdout, checked.stderr), (0, "", ""))
            for command in ("rs_spr_sweep();", "rs_spr_sweep(a);", "rs_spr_sweep(a,b,1);",
                            'rs_spr_sweep(a,"b");', "rs_spr_sweep((a),b);", "rs_spr_sweep(a,1);"):
                script.write_text("help;" + command, encoding="ascii")
                failed = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((failed.returncode, failed.stdout), (1, ""), failed.stderr)
                self.assertIn("committed_commands=0;", failed.stderr)
            failed = self.invoke(f'load(raw,"{source}");rs_spr_sweep(winner,raw);load(suffix,"{source}");')
            self.assertEqual(failed.returncode, 1, failed.stderr); self.assertIn("committed_commands=1;", failed.stderr)
            prefix = f'load(raw,"{source}");rs_fold(carrier,raw);drop(raw);'
            duplicate = self.invoke(prefix + f'rs_spr_sweep(carrier,carrier);load(suffix,"{source}");')
            self.assertEqual(duplicate.returncode, 1, duplicate.stderr); self.assertIn("committed_commands=3;", duplicate.stderr)
            baseline = self.invoke(prefix + 'rs_spr_sweep(winner,carrier);rs_drop(carrier);rs_drop(winner);objects;')
            self.retired(baseline); baseline_row = self.rows(baseline, "rs_spr_sweep ")[0]
            self.assertEqual(baseline_row["seed_verified"], "1"); cap = int(baseline_row["work"]) - 1
            self.assertGreater(cap, int(self.rows(baseline, "rs_fold ")[0]["prepare_work"]))
            for flags in (("--max-node-site-work", str(cap)), ("--score-bytes", "64")):
                failed = self.invoke(prefix + f'rs_spr_sweep(winner,carrier);load(suffix,"{source}");', flags)
                self.assertEqual(failed.returncode, 1, failed.stderr); self.assertIn("committed_commands=3;", failed.stderr)
                self.assertEqual(self.rows(failed, "rs_spr_sweep "), [])
                self.assertNotIn("loaded suffix ", failed.stdout); self.assertNotIn("ownership imbalance", failed.stderr)
                self.assertNotIn("plateau=1", failed.stdout); self.assertNotIn("no_eligible=1", failed.stdout)
            for actual in (failed, duplicate):
                self.assertNotIn("loaded suffix ", actual.stdout); self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(); parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
