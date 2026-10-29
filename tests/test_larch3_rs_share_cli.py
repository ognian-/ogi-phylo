#!/usr/bin/env python3
"""Synthetic shared backing lifecycles and exact RS observation domains."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_score_cli import message, native_tree


def domain_fixture(shape="balanced", mismatch=None, reference_id=b"reference-one"):
    reference = "ACGTACGT"
    if mismatch == "reference":
        reference = "ACGTACTT"
    rows = ((3, 6, 15, 2, 1, 3, 6, 15), (3, 6, 15, 2, 1, 3, 6, 15),
            (5, 9, 15, 2, 4, 5, 9, 15), (5, 9, 15, 2, 4, 5, 9, 15))
    if shape == "condensed":
        parents, ranks = (0, 1, 1), {2: (0, 1), 3: (2, 3)}
    else:
        parents = (0, 1, 1, 2, 2, 3, 3)
        order = (0, 2, 1, 3) if shape == "crossed" else (0, 1, 2, 3)
        ranks = {node: (rank,) for node, rank in enumerate(order, 4)}
    names = {node: tuple(f"identical-long-name-prefix-{rank}" + ("-different" if mismatch == "name" and rank == 3 else "")
                         for rank in logical) for node, logical in ranks.items()}
    overrides = {(node, site): (5 if mismatch == "mask" and logical[0] == 0 and site == 1 else mask)
                 for node, logical in ranks.items() for site, mask in enumerate(rows[logical[0]], 1)}
    wire = native_tree(reference, parents, overrides, names)
    prefix = message(3, b"synthetic-rs-stage1")
    assert wire.startswith(prefix)
    return message(3, reference_id) + wire[len(prefix):]


class RsShareCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_aliases_keep_one_backing_after_original_slots_retire(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-share-cli-") as temporary:
            fixture = Path(temporary) / "domain.pb"
            fixture.write_bytes(domain_fixture())
            source = (f'load(source,"{fixture}");rs_fold(original,source);rs_share(first,original);rs_share(last,first);objects;'
                      'drop(source);rs_drop(original);objects;rs_score(first);rs_compatible(first,last);rs_drop(first);objects;'
                      'rs_score(last);rs_drop(last);objects;quit;')
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    actual = self.invoke(source, ("--storage", storage, "--workers", workers))
                    with self.subTest(storage=storage, workers=workers):
                        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                        shares = self.rows(actual, "rs_share ")
                        self.assertEqual([r["backing_references"] for r in shares], ["2", "3"])
                        for key in ("backing_current_bytes", "backing_peak_bytes", "backing_allocations", "backing_tracked_copy_bytes"):
                            self.assertEqual(shares[0][key], shares[1][key])
                        inventory = self.rows(actual, "objects ")
                        self.assertEqual([(r["graphs"], r["folds"]) for r in inventory], [("1", "3"), ("0", "2"), ("0", "1"), ("0", "0")])
                        self.assertGreater(int(inventory[0]["private_owned_bytes"]), 0)
                        for key in ("private_owned_bytes", "private_reserved_bytes"):
                            self.assertEqual([r[key] for r in inventory[:3]], [inventory[0][key]] * 3)
                            self.assertEqual(inventory[-1][key], "0")
                        query = self.rows(actual, "rs_compatible ")[0]
                        self.assertEqual(tuple(query[key] for key in ("status", "compatible", "completed", "work", "names_checked", "payload_pairs", "score_allocations")),
                                         ("compatible", "1", "1", "1", "0", "0", "0"))
                        scores = self.rows(actual, "rs_score ")
                        self.assertEqual([(r["total"], r["ua"]) for r in scores[:1]], [(scores[-1]["total"], scores[-1]["ua"])])

    def test_topology_condensation_reference_identity_and_mask_domains(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-domains-cli-") as temporary:
            root = Path(temporary)
            specifications = (("balanced", None, b"reference-one"), ("crossed", None, b"reference-one"),
                              ("balanced", "mask", b"reference-one"), ("balanced", None, b"reference-two"),
                              ("balanced", "name", b"reference-one"), ("balanced", "reference", b"reference-one"),
                              ("balanced", None, b""), ("condensed", None, b"reference-one"), ("condensed", None, b""))
            prefix = ""
            for i, (shape, mismatch, identity) in enumerate(specifications):
                fixture = root / f"domain-{i}.pb"
                fixture.write_bytes(domain_fixture(shape, mismatch, identity))
                prefix += f'load(source_{i},"{fixture}");rs_fold(fold_{i},source_{i});drop(source_{i});'
            pairs = ((0, 1), (0, 2), (0, 3), (0, 4), (0, 5), (0, 6), (0, 7), (6, 8))
            suffix = "".join(f"rs_compatible(fold_{a},fold_{b});" for a, b in pairs)
            expected = (("compatible", "compatible"), ("mismatch", "masks"), ("mismatch", "reference_identity"),
                        ("mismatch", "leaf_names"), ("mismatch", "reference_states"), ("mismatch", "reference_identity"),
                        ("compatible", "compatible"), ("compatible", "compatible"))
            for workers in ("1", "4"):
                actual = self.invoke(prefix + suffix, ("--workers", workers))
                self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                rows = self.rows(actual, "rs_compatible ")
                self.assertEqual([(r["status"], r["reason"]) for r in rows], list(expected))
                self.assertTrue(all(r["completed"] == "1" and r["score_current_bytes"] == "0" for r in rows))
                self.assertEqual((rows[0]["names_checked"], rows[0]["payload_pairs"]), ("4", "2"))

    def test_censored_query_and_full_alias_capacity_stop_the_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-share-fail-cli-") as temporary:
            fixture = Path(temporary) / "domain.pb"
            fixture.write_bytes(domain_fixture())
            prefix = (f'load(a,"{fixture}");rs_fold(left,a);drop(a);load(b,"{fixture}");rs_fold(right,b);drop(b);')
            actual = self.invoke(prefix + f'rs_compatible(left,right);load(suffix,"{fixture}");', ("--score-bytes", "64"))
            self.assertEqual(actual.returncode, 1, actual.stderr)
            self.assertIn("committed_commands=6;", actual.stderr)
            self.assertEqual(self.rows(actual, "rs_compatible "), [])
            self.assertNotIn("loaded suffix ", actual.stdout)
            self.assertNotIn("ownership imbalance", actual.stderr)
            source = f'load(source,"{fixture}");rs_fold(original,source);drop(source);'
            previous = "original"
            for i in range(15):
                source += f"rs_share(alias_{i},{previous});"
                previous = f"alias_{i}"
            actual = self.invoke(source + f'rs_share(overflow,original);load(suffix,"{fixture}");')
            self.assertEqual(actual.returncode, 1, actual.stderr)
            self.assertIn("committed_commands=18;", actual.stderr)
            self.assertEqual(len(self.rows(actual, "rs_share ")), 15)
            self.assertNotIn("loaded suffix ", actual.stdout)
            self.assertNotIn("ownership imbalance", actual.stderr)

    def test_check_only_shapes_and_name_collisions(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-share-check-") as temporary:
            root = Path(temporary)
            script = root / "query.l3"
            script.write_text("rs_share(a,absent);rs_compatible(a,absent);", encoding="ascii")
            actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for malformed in ("rs_share();", "rs_share(a);", "rs_share(a,b,c);", "rs_share((a),b);", "rs_share(a,1);",
                              "rs_compatible();", "rs_compatible(a);", "rs_compatible(a,b,c);"):
                script.write_text("help;" + malformed, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn("committed_commands=0;", actual.stderr)
            fixture = root / "domain.pb"
            fixture.write_bytes(domain_fixture())
            for operation in ("rs_share(source,fold);", "rs_share(fold,fold);", "rs_share(alias,source);", "rs_compatible(fold,source);"):
                actual = self.invoke(f'load(source,"{fixture}");rs_fold(fold,source);{operation}load(suffix,"{fixture}");')
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertIn("committed_commands=2;", actual.stderr)
                self.assertNotIn("loaded suffix ", actual.stdout)
                self.assertEqual(self.rows(actual, "rs_share "), [])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
