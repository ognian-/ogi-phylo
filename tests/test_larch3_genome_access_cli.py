#!/usr/bin/env python3
"""Bounded CLI policy parsing; native science/forwarding is tested separately."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class GenomeAccessCli(unittest.TestCase):
    def invoke(self, arguments=(), source="help; quit;\n"):
        return subprocess.run(
            [str(OPTIONS.larch3), *arguments], input=source, text=True,
            capture_output=True, timeout=10,
        )

    def test_default_point_and_explicit_policies_preserve_command_help(self):
        default = self.invoke()
        self.assertEqual(default.returncode, 0, default.stderr)
        self.assertEqual(default.stderr, "")
        self.assertIn("spr(PREFIX, SEED, START, TRIALS", default.stdout)
        for policy in ("point", "stream"):
            for workers in ("1", "4"):
                with self.subTest(policy=policy, workers=workers):
                    actual = self.invoke(("--fitch-genome-access", policy, "--workers", workers))
                    self.assertEqual(actual.returncode, 0, actual.stderr)
                    self.assertEqual(actual.stderr, "")
                    self.assertEqual(actual.stdout, default.stdout)

    def test_usage_documents_policy_without_replacing_commands(self):
        for arguments in (("--help",), ("--fitch-genome-access", "stream", "--help")):
            with self.subTest(arguments=arguments):
                actual = self.invoke(arguments, source="")
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stderr, "")
                self.assertIn("--fitch-genome-access point|stream", actual.stdout)
                self.assertIn("(default point)", actual.stdout)
                self.assertIn("--fitch-emission two-pass|journal", actual.stdout)
                self.assertIn("(default two-pass)", actual.stdout)
                self.assertIn("--max-fitch-journal-entries N", actual.stdout)
                self.assertIn("zero allowed", actual.stdout)
                self.assertIn("sample_batch(PREFIX,DAG,SEED,START,COUNT)", actual.stdout)
                self.assertIn("spr(PREFIX,SEED,START,TRIALS", actual.stdout)

    def test_bad_and_missing_policy_reject_before_script_open(self):
        with tempfile.TemporaryDirectory(prefix="ogi-larch3-policy-cli-") as temporary:
            missing = Path(temporary) / "not-created.script"
            for policy in ("", "invalid", "POINT", "Stream", "1", "--help"):
                with self.subTest(policy=policy):
                    actual = self.invoke(("--script", str(missing), "--fitch-genome-access", policy), source="")
                    self.assertEqual(actual.returncode, 2, actual.stderr)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("usage: larch3", actual.stderr)
                    self.assertNotIn("cannot open script", actual.stderr)
                    self.assertFalse(missing.exists())
            for arguments in (("--fitch-genome-access",), ("--script", str(missing), "--fitch-genome-access")):
                with self.subTest(arguments=arguments):
                    actual = self.invoke(arguments, source="")
                    self.assertEqual(actual.returncode, 2, actual.stderr)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("usage: larch3", actual.stderr)
                    self.assertNotIn("cannot open script", actual.stderr)
                    self.assertFalse(missing.exists())

    def test_emission_is_independent_and_journal_cap_accepts_zero(self):
        default = self.invoke()
        self.assertEqual(default.returncode, 0, default.stderr)
        for access in ("point", "stream"):
            for emission in ("two-pass", "journal"):
                with self.subTest(access=access, emission=emission):
                    actual = self.invoke(("--fitch-genome-access", access, "--fitch-emission", emission,
                                          "--max-fitch-journal-entries", "0"))
                    self.assertEqual(actual.returncode, 0, actual.stderr)
                    self.assertEqual(actual.stderr, "")
                    self.assertEqual(actual.stdout, default.stdout)
        for cap in ("0000", "1", "1000000", "18446744073709551615"):
            with self.subTest(cap=cap):
                actual = self.invoke(("--fitch-emission", "journal", "--max-fitch-journal-entries", cap))
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stderr, "")
                self.assertEqual(actual.stdout, default.stdout)
        # The zero exception must not weaken existing positive resource limits.
        actual = self.invoke(("--memory-bytes", "0"), source="")
        self.assertEqual(actual.returncode, 2, actual.stderr)
        self.assertIn("usage: larch3", actual.stderr)

    def test_bad_emission_and_journal_cap_reject_before_script_open(self):
        with tempfile.TemporaryDirectory(prefix="ogi-larch3-emission-cli-") as temporary:
            missing = Path(temporary) / "not-created.script"
            cases = [
                ("--fitch-emission", value)
                for value in ("", "invalid", "two_pass", "transition_journal", "Journal", "1", "--help")
            ] + [
                ("--max-fitch-journal-entries", value)
                for value in ("", "-1", "+1", "0x10", "1.0", "1_0", "18446744073709551616", "--help")
            ] + [("--fitch-emission",), ("--max-fitch-journal-entries",)]
            for arguments in cases:
                with self.subTest(arguments=arguments):
                    actual = self.invoke(("--script", str(missing), *arguments), source="")
                    self.assertEqual(actual.returncode, 2, actual.stderr)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("usage: larch3", actual.stderr)
                    self.assertNotIn("cannot open script", actual.stderr)
                    self.assertFalse(missing.exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
