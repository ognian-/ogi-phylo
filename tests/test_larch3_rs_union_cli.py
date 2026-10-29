#!/usr/bin/env python3
"""Synthetic root-local union scripting; no chart or global-optimum claim."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import native_tree


def fixture(left=0, right=0, crossing=False, mismatch=False):
    a, b = (("a", "c", "d"), ("b", "e", "f")) if crossing else (("a", "b", "c"), ("d", "e", "f"))
    def side(group, choice):
        return (group[0], (group[1], group[2])) if choice else ((group[0], group[1]), group[2])
    tree = (side(a, left), side(b, right))
    parents, overrides, names = [], {}, {}
    def visit(node, parent):
        ident = len(parents) + 1
        parents.append(parent)
        if isinstance(node, str):
            rank = ord(node) - ord("a")
            names[ident] = (f"{node}-full-original-leaf",)
            overrides[ident, 1] = 3 if mismatch and rank == 0 else (2 if rank % 2 else 1)
        else:
            visit(node[0], ident)
            visit(node[1], ident)
    visit(tree, 0)
    return native_tree("A", tuple(parents), overrides, names)


class RsUnionCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_root_scope_and_parent_budget_retention_after_source_drop(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-union-cli-") as temporary:
            root = Path(temporary)
            paths = [root / f"input-{i}.pb" for i in range(3)]
            for path, wire in zip(paths, (fixture(), fixture(1, 1), fixture(crossing=True))):
                path.write_bytes(wire)
            prefix = "".join(f'load(raw_{i},"{path}");rs_fold(fold_{i},raw_{i});drop(raw_{i});' for i, path in enumerate(paths))
            source = (prefix + 'rs_union(products,fold_0,fold_1);rs_union(combined,products,fold_2);rs_share(survivor,combined);'
                      'rs_drop(fold_0);rs_drop(fold_1);rs_drop(fold_2);rs_drop(products);rs_drop(combined);'
                      'rs_fold_stats(survivor);objects;rs_drop(survivor);objects;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    actual = self.invoke(source, ("--storage", storage, "--workers", workers))
                    with self.subTest(storage=storage, workers=workers):
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                        unions = self.rows(actual, "rs_union ")
                        self.assertEqual([(r["scope"], r["root_partitions"], r["root_slots"], r["root_alternatives"], r["parent_depth"]) for r in unions],
                                         [("root", "1", "2", "4", "1"), ("root", "2", "4", "6", "2")])
                        self.assertTrue(all(r["published"] == "1" and r["query_current_bytes"] == "0" for r in unions))
                        stats = self.rows(actual, "rs_fold_stats ")[0]
                        self.assertEqual((stats["scope"], stats["root_partitions"], stats["root_alternatives"]), ("root_union", "2", "6"))
                        self.assertIn("local_nodes", stats)
                        self.assertNotIn("nodes", stats)
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([(r["graphs"], r["folds"]) for r in inventory], [("0", "1"), ("0", "0")])
                        self.assertEqual(inventory[0]["private_reserved_bytes"], str(5 * (32 << 20)))
                        self.assertEqual((inventory[-1]["private_reserved_bytes"], inventory[-1]["private_owned_bytes"]), ("0", "0"))

    def test_identity_shares_and_genuine_choices_refuse_fixed_score(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-union-score-cli-") as temporary:
            root = Path(temporary)
            a, b = root / "a.pb", root / "b.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(1, 1))
            prefix = f'load(raw_a,"{a}");rs_fold(left,raw_a);drop(raw_a);load(raw_b,"{b}");rs_fold(right,raw_b);drop(raw_b);'
            actual = self.invoke(prefix + 'rs_share(alias,left);rs_union(identity,left,alias);rs_score(identity);')
            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
            union = self.rows(actual, "rs_union ")[0]
            self.assertEqual((union["shared_fast_path"], union["output_limit_bytes"], union["query_limit_bytes"]), ("1", "0", "0"))
            self.assertEqual(len(self.rows(actual, "rs_score ")), 1)
            actual = self.invoke(prefix + f'rs_union(choices,left,right);rs_score(choices);load(suffix,"{a}");')
            self.assertEqual(actual.returncode, 1, actual.stderr)
            self.assertIn("committed_commands=7;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_score "), [])
            self.assertNotIn("loaded suffix ", actual.stdout)
            self.assertNotIn("ownership imbalance", actual.stderr)

    def test_mismatch_censor_shapes_and_collision_stop_the_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-union-failure-cli-") as temporary:
            root = Path(temporary)
            script = root / "check.l3"
            script.write_text("rs_union(out,left,right);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for malformed in ("rs_union();", "rs_union(a);", "rs_union(a,b);", "rs_union(a,b,c,d);", "rs_union((a),b,c);", "rs_union(a,b,1);"):
                script.write_text("help;" + malformed, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
            a, b, bad = root / "a.pb", root / "b.pb", root / "bad.pb"
            a.write_bytes(fixture()); b.write_bytes(fixture(1, 1)); bad.write_bytes(fixture(mismatch=True))
            for right, destination, flags in ((bad, "out", ()), (b, "out", ("--score-bytes", "64")), (b, "left", ())):
                prefix = f'load(raw_a,"{a}");rs_fold(left,raw_a);drop(raw_a);load(raw_b,"{right}");rs_fold(right,raw_b);drop(raw_b);'
                actual = self.invoke(prefix + f'rs_union({destination},left,right);load(suffix,"{a}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertIn("committed_commands=6;", actual.stderr)
                self.assertEqual(self.rows(actual, "rs_union "), [])
                self.assertNotIn("loaded suffix ", actual.stdout)
                self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
