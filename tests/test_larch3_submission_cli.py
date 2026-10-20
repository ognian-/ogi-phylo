#!/usr/bin/env python3
"""Real bounded file submissions; tiny native science controls remain separate."""

import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_genome_access_cli import feedback_fixture


class SubmissionCli(unittest.TestCase):
    def invoke(self, arguments=(), source=""):
        return subprocess.run(
            [str(OPTIONS.larch3), *arguments], input=source, text=True,
            capture_output=True, timeout=30,
        )

    def submission(self, directory, source, arguments=(), name="input.l3"):
        script = Path(directory) / name
        script.write_text(source, encoding="ascii")
        return self.invoke(("--script", str(script), "--script-mode", "submission", *arguments))

    def rejected(self, actual, message=None, committed=0):
        self.assertEqual(actual.returncode, 1, actual.stderr)
        self.assertIn(f"committed_commands={committed}", actual.stderr)
        if committed == 0:
            self.assertEqual(actual.stdout, "")
        if message:
            self.assertIn(message, actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)

    @staticmethod
    def rows(actual, prefix):
        return [dict(part.split("=", 1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def test_default_and_explicit_lines_and_help_are_unchanged(self):
        source = "help;\nquit;\n"
        default = self.invoke(source=source)
        explicit = self.invoke(("--script-mode", "lines"), source)
        self.assertEqual(default.returncode, 0, default.stderr)
        self.assertEqual(explicit.returncode, 0, explicit.stderr)
        self.assertEqual(default.stderr, "")
        self.assertEqual(explicit.stderr, "")
        self.assertEqual(default.stdout, explicit.stdout)
        self.assertIn("sample_batch(PREFIX, DAG, SEED, START, COUNT)", default.stdout)
        with tempfile.TemporaryDirectory(prefix="ogi-submission-lines-") as temporary:
            script = Path(temporary) / "commands.l3"
            script.write_text(source, encoding="ascii")
            file_default = self.invoke(("--script", str(script)))
            file_lines = self.invoke(("--script-mode", "lines", "--script", str(script)))
            for actual in (file_default, file_lines):
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stderr, "")
                self.assertEqual(actual.stdout, default.stdout)
            whole = self.invoke(("--script-mode", "submission", "--script", str(script)))
            self.assertEqual(whole.returncode, 0, whole.stderr)
            self.assertEqual(whole.stdout, default.stdout)
        help_result = self.invoke(("--help",))
        self.assertEqual(help_result.returncode, 0, help_result.stderr)
        self.assertIn("--script-mode lines|submission", help_result.stdout)
        self.assertIn("(default)", help_result.stdout)
        self.assertIn("const NAME = EXPR", help_result.stdout)

    def test_mode_misuse_rejects_before_open_in_either_order(self):
        with tempfile.TemporaryDirectory(prefix="ogi-submission-options-") as temporary:
            missing = Path(temporary) / "never-created.l3"
            for value in ("", "invalid", "line", "Submission", "SUBMISSION", "-", "--help"):
                for arguments in (("--script", str(missing), "--script-mode", value),
                                  ("--script-mode", value, "--script", str(missing))):
                    with self.subTest(arguments=arguments):
                        actual = self.invoke(arguments)
                        self.assertEqual(actual.returncode, 2, actual.stderr)
                        self.assertEqual(actual.stdout, "")
                        self.assertIn("usage: larch3", actual.stderr)
                        self.assertNotIn("cannot open script", actual.stderr)
            cases = (
                ("--script-mode",),
                ("--script", str(missing), "--script-mode"),
                ("--script-mode", "submission"),
                ("--script-mode", "submission", "--script", "-"),
                ("--script", "-", "--script-mode", "submission"),
                ("--script", "", "--script-mode", "submission"),
                ("--script", str(missing), "--script-mode", "lines", "--script-mode", "submission"),
                ("--script-mode", "submission", "--script-mode", "lines", "--script", str(missing)),
                ("--script", str(missing), "--script", str(missing), "--script-mode", "submission"),
            )
            for arguments in cases:
                with self.subTest(arguments=arguments):
                    actual = self.invoke(arguments)
                    self.assertEqual(actual.returncode, 2, actual.stderr)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("usage: larch3", actual.stderr)
                    self.assertNotIn("cannot open script", actual.stderr)
            self.assertFalse(missing.exists())

    def test_missing_and_directory_read_errors_have_no_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-submission-read-") as temporary:
            missing = self.invoke(("--script-mode", "submission", "--script",
                                   str(Path(temporary) / "missing.l3")))
            self.assertEqual(missing.returncode, 1, missing.stderr)
            self.assertEqual(missing.stdout, "")
            self.assertIn("cannot open script", missing.stderr)
            directory = self.invoke(("--script", temporary, "--script-mode", "submission"))
            self.rejected(directory, "command stream read failed")

    def test_empty_declarations_and_counted_eof_newline(self):
        with tempfile.TemporaryDirectory(prefix="ogi-submission-eof-") as temporary:
            for source, cap in (("", "1"), ("const n=1;\nconst twice=n+n;\n", "64")):
                actual = self.submission(temporary, source, ("--max-source-bytes", cap))
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertEqual(actual.stderr, "")
            no_newline = self.submission(temporary, "help;", ("--max-source-bytes", "6"))
            self.assertEqual(no_newline.returncode, 0, no_newline.stderr)
            self.assertTrue(no_newline.stdout)
            self.assertEqual(no_newline.stderr, "")
            self.rejected(self.submission(temporary, "help;", ("--max-source-bytes", "5")),
                          "command source exceeds submission cap")
            terminated = self.submission(temporary, "help;\n", ("--max-source-bytes", "6"))
            self.assertEqual(terminated.returncode, 0, terminated.stderr)
            self.assertEqual(terminated.stdout, no_newline.stdout)
            self.assertEqual(terminated.stderr, "")
            self.rejected(self.submission(temporary, "help; sample("), "EOF in incomplete command")

    def test_constant_scope_is_one_submission_not_persistent_lines(self):
        actual = self.invoke(source="const n=1; help;\nconst m=n;\n")
        self.rejected(actual, committed=1)
        self.assertTrue(actual.stdout)
        with tempfile.TemporaryDirectory(prefix="ogi-submission-scope-") as temporary:
            whole = self.submission(temporary, "const n=1;\nconst m=n+2;\nhelp;\n")
            self.assertEqual(whole.returncode, 0, whole.stderr)
            self.assertTrue(whole.stdout)
            self.assertEqual(whole.stderr, "")

    def test_read_all_and_global_caps_prevent_prior_load_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-submission-caps-") as temporary:
            fixture = Path(temporary) / "tiny.pb"
            fixture.write_bytes(feedback_fixture())
            load = f'load(source,"{fixture}");\n'
            # A valid file crosses the private 4096-byte reader boundary.
            valid = self.submission(temporary, "help;" + " " * 5000 + "help;\n")
            self.assertEqual(valid.returncode, 0, valid.stderr)
            one = self.invoke(source="help;\n")
            self.assertEqual(valid.stdout, one.stdout * 2)
            self.assertEqual(valid.stderr, "")
            self.rejected(self.submission(temporary, load + " " * 5000 + "help;\n",
                                          ("--max-source-bytes", "4096")),
                          "command source exceeds submission cap")
            # Both defaults are global to this file, rather than resetting after load.
            owner_cap = load + "help;" * 257 + "\n"
            self.rejected(self.submission(temporary, owner_cap), "exhausted")
            token_cap = load + "sample(tree,source," + "+".join(["1"] * 17000) + ",0);\n"
            self.rejected(self.submission(temporary, token_cap), "exhausted")
            # Read/refine the late bytes even after a syntactically valid quit.
            for tail in ("unknown;", "const bad=missing;", "const bad=0-1;",
                         "quit; unknown;", "quit; const bad=missing;"):
                with self.subTest(tail=tail):
                    output = Path(temporary) / "not-written.pb"
                    source = load + f'save(source,"{output}");\n' + " " * 5000 + tail + "\n"
                    self.rejected(self.submission(temporary, source))
                    self.assertFalse(output.exists())

    def test_runtime_failure_preserves_exact_loaded_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-submission-prefix-") as temporary:
            fixture = Path(temporary) / "tiny.pb"
            fixture.write_bytes(feedback_fixture())
            output = Path(temporary) / "not-written.pb"
            source = (f'load(source,"{fixture}");\nconst n=1;\nstats(missing);\n'
                      f'save(source,"{output}");\n')
            actual = self.submission(temporary, source)
            self.rejected(actual, committed=1)
            self.assertEqual(len(self.rows(actual, "loaded ")), 1)
            self.assertNotIn("saved ", actual.stdout)
            self.assertFalse(output.exists())

    def test_four_constant_submission_feedbacks_match_literal_projected_bytes(self):
        mib = 1 << 20
        limits = (
            "--memory-bytes", str(64 * mib), "--aggregate-bytes", str(512 * mib),
            "--controller-bytes", str(64 * mib), "--seed-bytes", str(8 * mib),
            "--working-bytes", str(8 * mib), "--score-bytes", str(8 * mib),
            "--merge-bytes", str(32 * mib), "--output-bytes", str(32 * mib),
            "--max-search-nodes", "64", "--max-search-leaves", "8", "--tile-sites", "2",
            "--fitch-genome-access", "stream-bulk", "--fitch-emission", "journal",
        )
        with tempfile.TemporaryDirectory(prefix="ogi-submission-feedback-") as temporary:
            root = Path(temporary)
            fixture = root / "feedback.pb"
            fixture.write_bytes(feedback_fixture())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    outputs = []
                    for constants in (False, True):
                        tag = f"{storage}-{workers}-{'const' if constants else 'literal'}"
                        before, after, final = (root / f"{tag}-{name}.pb" for name in ("before", "after", "final"))
                        source = ["const seed=(2000-\n21);", "const start=3*4;", "const count=1+2;",
                                  "const trial=2-1;", "const searchseed=2700+18;"] if constants else []
                        seed, start, count, trial, searchseed = (("seed", "start", "count", "trial", "searchseed")
                                                               if constants else ("1979", "12", "3", "1", "2718"))
                        source += [f'load(dag0,"{fixture}");', f'save(dag0,"{before}");',
                                   f"sample(probe,dag0,{seed},{start});", "fitch(check,probe);",
                                   f"begin(run,probe,1,2,3,1,1,{trial},{searchseed});", "advance(run);",
                                   "finish(saved,run);", "retire(run);", "drop(probe);", "drop(check_0);", "drop(saved);"]
                        for round_number in range(2):
                            offset = f"{start}+{count}*{round_number}" if constants else str(12 + 3 * round_number)
                            source += [f"sample_batch(s{round_number},dag{round_number},{seed},{offset},{count});",
                                       f"spr(a{round_number},{searchseed},{offset},{trial},s{round_number}_0,s{round_number}_1,s{round_number}_2);",
                                       f"merge(dag{round_number+1},dag{round_number},a{round_number}_0,a{round_number}_1,a{round_number}_2);"]
                            if round_number == 0:
                                source.append(f'save(dag0,"{after}");')
                            source += [f"drop({prefix}{round_number}_{i});" for prefix in ("s", "a") for i in range(3)]
                            source.append(f"drop(dag{round_number});")
                        source.append(f'save(dag2,"{final}");')
                        script = root / f"{tag}.l3"
                        script.write_text("\n".join(source) + "\n", encoding="ascii")
                        arguments = (*limits, "--storage", storage, "--workers", workers, "--script", str(script))
                        if constants:
                            arguments += ("--script-mode", "submission")
                        with self.subTest(storage=storage, workers=workers, constants=constants):
                            actual = self.invoke(arguments)
                            self.assertEqual(actual.returncode, 0, actual.stderr)
                            self.assertEqual(actual.stderr, "")
                            self.assertEqual(len(self.rows(actual, "loaded ")), 1)
                            self.assertEqual(len(self.rows(actual, "saved ")), 3)
                            self.assertEqual(len(self.rows(actual, "advanced ")), 1)
                            self.assertEqual(len(self.rows(actual, "retired ")), 1)
                            self.assertEqual([int(x["id"]) for x in self.rows(actual, "sample_job ")], list(range(12, 18)))
                            self.assertEqual(len(self.rows(actual, "spr_trial ")), 6)
                            fitch = self.rows(actual, "fitch_job ")
                            self.assertEqual(len(fitch), 1)
                            self.assertEqual([int(fitch[0][k]) for k in ("score", "ua_score", "dp_passes")], [7, 1, 1])
                            for row in self.rows(actual, "spr_job "):
                                self.assertEqual(int(row["problem"]), 0)
                                self.assertEqual(int(row["completed_trials"]), 1)
                                self.assertEqual(int(row["assigned_dp_passes"]), 1)
                                self.assertEqual(row["final_score"], row["validation_score"])
                            self.assertEqual(len(self.rows(actual, "spr_job ")), 6)
                            merges = self.rows(actual, "merged ")
                            self.assertEqual(len(merges), 2)
                            for row in merges:
                                self.assertEqual([int(row[k]) for k in ("added", "published", "validated")], [4, 1, 1])
                            self.assertTrue(final.read_bytes())
                            self.assertEqual(before.read_bytes(), after.read_bytes())
                            outputs.append((before.read_bytes(), final.read_bytes()))
                    # Complete projected wire bytes, not archival cached-genome equality.
                    self.assertEqual(outputs[0], outputs[1])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
