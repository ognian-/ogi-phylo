#!/usr/bin/env python3
"""Both shipped decimal consumers retain their own option policies."""

import argparse
from pathlib import Path
import subprocess
import tempfile
import unittest


MAXIMUM = "18446744073709551615"
INVALID = (
    "", "+1", "-1", " 1", "1 ", "\t1", "1\t", "\n1", "1\n", "1x",
    "0x10", "1.0", "1e2", "\u0661", "\uff11", "18446744073709551616", "9" * 128,
)


class DecimalU64Cli(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-decimal-policy-")
        cls.missing = Path(cls.temporary.name) / "never-created.input"
        cls.calls = 0
        cls.usage = {}
        for program in ("larch3", "ogi"):
            result = cls.invoke(program, ("--help",))
            if result.returncode != 0 or result.stderr or not result.stdout.startswith("usage:"):
                raise AssertionError((program, result.returncode, result.stdout, result.stderr))
            cls.usage[program] = result.stdout

    @classmethod
    def tearDownClass(cls):
        if cls.missing.exists():
            raise AssertionError("argument-policy controls created the missing input")
        cls.temporary.cleanup()
        print(f"decimal u64 CLI: actual_calls={cls.calls} both_consumers=2")

    @classmethod
    def invoke(cls, program, arguments):
        cls.calls += 1
        return subprocess.run(
            [str(getattr(OPTIONS, program)), *arguments], input="", text=True,
            capture_output=True, timeout=20,
        )

    def rejected(self, program, arguments):
        result = self.invoke(program, arguments)
        self.assertEqual(result.returncode, 2, (arguments, result.stderr))
        self.assertEqual(result.stdout, "", arguments)
        self.assertEqual(result.stderr, self.usage[program], arguments)

    def accepted_until_input(self, program, arguments):
        # A guaranteed missing input distinguishes accepted options from usage
        # rejection without loading data or spending the selected resource cap.
        if program == "larch3":
            arguments = (*arguments, "--script", str(self.missing))
        else:
            arguments = (*arguments, "--format", "native", str(self.missing))
        result = self.invoke(program, arguments)
        self.assertEqual(result.returncode, 1, (arguments, result.stderr))
        self.assertEqual(result.stdout, "", arguments)
        self.assertTrue(result.stderr, arguments)
        self.assertNotIn("usage:", result.stderr, arguments)
        if program == "larch3":
            self.assertEqual(result.stderr, f"larch3: cannot open script: {self.missing}\n")

    def test_complete_ascii_decimal_and_overflow_rejections_in_both_consumers(self):
        for program, option in (("larch3", "--donor-bytes"), ("ogi", "--max-nodes")):
            for value in INVALID:
                with self.subTest(program=program, value=value):
                    self.rejected(program, (option, value))
            with self.subTest(program=program, missing_value=True):
                self.rejected(program, (option,))

    def test_maximum_and_arbitrarily_padded_values_are_parseable(self):
        for program, option in (("larch3", "--donor-bytes"), ("ogi", "--max-nodes")):
            for value in ("1", "00042", MAXIMUM, "0" * 128 + MAXIMUM):
                with self.subTest(program=program, value=value):
                    self.accepted_until_input(program, (option, value))

    def test_local_zero_policies_are_unchanged(self):
        for option in ("--donor-bytes", "--max-fitch-journal-entries"):
            for value in ("0", "000"):
                with self.subTest(program="larch3", option=option, value=value):
                    self.accepted_until_input("larch3", (option, value))
        for option in ("--memory-bytes", "--max-source-bytes"):
            self.rejected("larch3", (option, "0"))
        for option in ("--spr-moves", "--spr-seed", "--spr-snapshot-every", "--spr-validate-every"):
            with self.subTest(program="ogi", option=option):
                self.accepted_until_input("ogi", (option, "000"))
        for option in ("--memory-bytes", "--max-nodes", "--spr-attempts"):
            self.rejected("ogi", (option, "0"))
        # UINT64_MAX parses, but this particular move-count sentinel is still
        # rejected by the CLI's existing operation policy.
        self.rejected("ogi", ("--spr-moves", MAXIMUM, "--format", "native", str(self.missing)))

    def test_worker_ranges_remain_distinct_and_errors_stay_local(self):
        for value in ("1", "0004"):
            self.accepted_until_input("larch3", ("--workers", value))
        for value in ("0", "2", "3", "5", "64", "65", MAXIMUM):
            self.rejected("larch3", ("--workers", value))
        for value in ("1", "2", "0004", "064"):
            self.accepted_until_input("ogi", ("--workers", value))
        for value in ("0", "65", MAXIMUM):
            self.rejected("ogi", ("--workers", value))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    parser.add_argument("--ogi", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    OPTIONS.larch3 = OPTIONS.larch3.resolve()
    OPTIONS.ogi = OPTIONS.ogi.resolve()
    unittest.main(argv=[__file__, *remaining])
