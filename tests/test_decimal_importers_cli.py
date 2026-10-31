#!/usr/bin/env python3
"""Actual importer argv consumers; numeric policy remains local to each tool."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

MAXIMUM = "18446744073709551615"
INVALID = ("", "+1", "-1", " 1", "1 ", "\t1", "1\t", "\n1", "1\n", "1x",
           "0x10", "1.0", "1e2", "\u0661", "\uff11", "18446744073709551616", "9" * 128)
VALID = ("0", "000", "1", "00042", MAXIMUM, "0" * 128 + MAXIMUM)
BAD_WORKERS = ("0", "2", "3", "5", MAXIMUM)
CALL_MATRIX = {"help": 2, "lexical_rejections": 2 * len(INVALID),
               "accepted_until_input": 2 * len(VALID), "worker_acceptance": 4,
               "worker_range_rejections": 2 * len(BAD_WORKERS), "missing_value": 2,
               "unknown_option": 2, "missing_required_path": 2,
               "tiny_valid_formats_and_exclusive_output": 6}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
PROGRAM_CALLS = {"fasta_newick": 0, "vcf": 0}

class ImporterDecimalCli(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-importer-decimal-")
        cls.root = Path(cls.temporary.name)
        cls.missing = cls.root / "missing.input"
        cls.output = cls.root / "forbidden.pb"
        cls.usage = {}
        for program in PROGRAM_CALLS:
            result = cls.invoke(program, ("--help",))
            if result.returncode or result.stderr or not result.stdout.startswith("usage:"):
                raise AssertionError((program, result.returncode, result.stdout, result.stderr))
            cls.usage[program] = result.stdout

    @classmethod
    def tearDownClass(cls):
        if cls.missing.exists() or cls.output.exists():
            raise AssertionError("argv-only controls touched missing input or output")
        cls.temporary.cleanup()

    @staticmethod
    def invoke(program, arguments):
        global CLI_CALLS
        CLI_CALLS += 1
        PROGRAM_CALLS[program] += 1
        return subprocess.run([str(getattr(OPTIONS, program)), *arguments], input="", text=True,
                              capture_output=True, timeout=30)

    def paths(self, program, output=None):
        output = self.output if output is None else output
        if program == "fasta_newick":
            return ("--fasta", str(self.missing), "--newick", str(self.missing),
                    "--reference", str(self.missing), "--output", str(output))
        return ("--input", str(self.missing), "--vcf", str(self.missing),
                "--chrom", "chr_fixture", "--output", str(output))

    def rejected(self, program, options, complete_paths=True):
        arguments = (*self.paths(program), *options) if complete_paths else options
        result = self.invoke(program, arguments)
        self.assertEqual((result.returncode, result.stdout, result.stderr),
                         (2, "", self.usage[program]), (program, arguments, result.stderr))
        self.assertFalse(self.output.exists())
        self.assertFalse(self.missing.exists())

    def accepted_until_input(self, program, options):
        # A missing first input distinguishes accepted argv from usage and
        # proves that output publication was not attempted. The selected node
        # ceiling cannot allocate or admit a graph before this missing input.
        result = self.invoke(program, (*self.paths(program), *options))
        self.assertEqual(result.returncode, 1, (program, options, result.stderr))
        self.assertEqual(result.stdout, "")
        self.assertNotIn("usage:", result.stderr)
        prefix = "fasta-newick: alignment input:" if program == "fasta_newick" else "vcf: source input:"
        self.assertTrue(result.stderr.startswith(prefix), result.stderr)
        for word in ("owned storage did not drain", "AddressSanitizer", "runtime error:"):
            self.assertNotIn(word, result.stderr)
        self.assertFalse(self.output.exists())
        self.assertFalse(self.missing.exists())

    def test_complete_ASCII_decimal_sign_space_and_overflow_policy(self):
        for program in PROGRAM_CALLS:
            for value in INVALID:
                with self.subTest(program=program, value=value):
                    self.rejected(program, ("--max-nodes", value))
            for value in VALID:
                with self.subTest(program=program, accepted=value):
                    self.accepted_until_input(program, ("--max-nodes", value))

    def test_workers_missing_values_and_parse_before_IO(self):
        for program in PROGRAM_CALLS:
            for value in ("01", "04"):
                self.accepted_until_input(program, ("--workers", value))
            for value in BAD_WORKERS:
                self.rejected(program, ("--workers", value))
            self.rejected(program, ("--max-nodes",))
            self.rejected(program, ("--not_an_importer_option", "4"))
            paths = self.paths(program)
            self.rejected(program, paths[:-2], complete_paths=False)

    @staticmethod
    def fields(result):
        rows = {}
        for line in result.stdout.splitlines():
            key, separator, value = line.partition("\t")
            if not separator or key in rows:
                raise AssertionError(result.stdout)
            rows[key] = value
        return rows

    def complete(self, program, arguments, path):
        result = self.invoke(program, arguments)
        self.assertEqual((result.returncode, result.stderr), (0, ""), result.stdout + result.stderr)
        row = self.fields(result)
        self.assertEqual((row["assignment_score"], row["assignment_ua_score"], row["verified_score"]),
                         ("1", "0", "1"))
        self.assertGreater(path.stat().st_size, 0)
        self.assertEqual(int(row["output_bytes"]), path.stat().st_size)
        return row

    def test_tiny_formats_workers_storage_and_nonreplacement(self):
        with tempfile.TemporaryDirectory(prefix="ogi-importer-format-") as temporary:
            root = Path(temporary)
            fasta, newick, reference, variants = (root / name for name in ("leaves.fa", "tree.nwk", "ref.fa", "calls.vcf"))
            fasta.write_bytes(b">a\nA\n>b\nC\n")
            newick.write_bytes(b"(a,b);\n")
            reference.write_bytes(b">ref\nA\n")
            variants.write_bytes(b"##fileformat=VCFv4.2\n#CHROM\tPOS\tID\tREF\tALT\tQUAL\tFILTER\tINFO\tFORMAT\ta\tb\nchr_fixture\t1\t.\tA\tC\t.\tPASS\t.\tGT\t1\t0\n")
            source_bytes = {path: path.read_bytes() for path in (fasta, newick, reference, variants)}
            sources = []
            for storage, workers in (("chain", "01"), ("cdra", "04")):
                path = root / (storage + ".source.pb")
                arguments = ("--fasta", str(fasta), "--newick", str(newick), "--reference", str(reference),
                             "--output", str(path), "--storage", storage, "--workers", workers)
                row = self.complete("fasta_newick", arguments, path)
                self.assertEqual((row["records"], row["leaves"], row["sites"]), ("2", "2", "1"))
                sources.append(path)
            # The second actual importer reads each native output, so the
            # first tool's smoke control proves a usable native format too.
            for source, storage, workers in zip(sources, ("chain", "cdra"), ("01", "04")):
                path = root / (storage + ".overlay.pb")
                arguments = ("--input", str(source), "--vcf", str(variants), "--chrom", "chr_fixture",
                             "--output", str(path), "--storage", storage, "--workers", workers)
                before = source.read_bytes()
                row = self.complete("vcf", arguments, path)
                self.assertEqual((row["sample_columns"], row["records"], row["calls"], row["reference_calls"],
                                  row["changed_calls"], row["changed_leaves"]), ("2", "1", "2", "1", "2", "2"))
                self.assertEqual(source.read_bytes(), before)
            for program in PROGRAM_CALLS:
                path = root / (program + ".existing.pb")
                sentinel = b"existing-output-must-remain\x00\xff"
                path.write_bytes(sentinel)
                arguments = (("--fasta", str(fasta), "--newick", str(newick), "--reference", str(reference))
                             if program == "fasta_newick" else
                             ("--input", str(sources[0]), "--vcf", str(variants), "--chrom", "chr_fixture"))
                result = self.invoke(program, (*arguments, "--output", str(path)))
                self.assertEqual((result.returncode, result.stdout), (1, ""))
                self.assertIn("output publication:", result.stderr)
                self.assertNotIn("usage:", result.stderr)
                self.assertEqual(path.read_bytes(), sentinel)
            for path, before in source_bytes.items():
                self.assertEqual(path.read_bytes(), before)


def main():
    global OPTIONS
    parser = argparse.ArgumentParser()
    parser.add_argument("--fasta-newick", type=Path, required=True)
    parser.add_argument("--vcf", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    for program in PROGRAM_CALLS:
        binary = getattr(OPTIONS, program).resolve()
        if not binary.is_file():
            parser.error(f"--{program.replace('_', '-')} must identify an executable")
        setattr(OPTIONS, program, binary)
    successful = False
    try:
        result = unittest.main(argv=[sys.argv[0], *remaining], exit=False).result
        successful = result.wasSuccessful()
        return 0 if successful else 1
    finally:
        print(json.dumps(dict(case="decimal-importer-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              per_program=PROGRAM_CALLS), sort_keys=True))
        if successful and CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed {EXPECTED_CLI_CALLS}")

if __name__ == "__main__":
    sys.exit(main())
