#!/usr/bin/env python3
"""Actual setup-file -> resident stdin controls; no new language evaluator."""

import argparse
import os
from pathlib import Path
import pty
import select
import subprocess
import sys
import tempfile
import time
import unittest

from test_larch3_genome_access_cli import feedback_fixture


class StayCli(unittest.TestCase):
    def invoke(self, arguments=(), source=""):
        return subprocess.run([str(OPTIONS.larch3), *arguments], input=source,
                              text=True, capture_output=True, timeout=30)

    @staticmethod
    def rows(actual, prefix):
        return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                for line in actual.stdout.splitlines() if line.startswith(prefix)]

    def setup(self, root, source, arguments=(), stdin="", name="setup.l3", reverse=False):
        script = Path(root) / name
        script.write_text(source, encoding="ascii")
        flags = (("--stay", "--script-mode", "submission", "--script", str(script)) if reverse
                 else ("--script", str(script), "--script-mode", "submission", "--stay"))
        return self.invoke((*flags, *arguments), stdin)

    def okay(self, actual):
        self.assertEqual(actual.returncode, 0, actual.stderr)
        self.assertEqual(actual.stderr, "")
        self.assertNotIn("larch3> ", actual.stdout)
        self.assertNotIn("... ", actual.stdout)

    def stopped(self, actual, committed, message=None):
        self.assertEqual(actual.returncode, 1, actual.stderr)
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        if message:
            self.assertIn(message, actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)

    def test_flags_require_explicit_file_submission_before_open(self):
        with tempfile.TemporaryDirectory(prefix="ogi-stay-options-") as temporary:
            missing = str(Path(temporary) / "never-opened.l3")
            cases = (
                ("--stay",), ("--script", missing, "--stay"),
                ("--stay", "--script-mode", "submission"),
                ("--stay", "--script-mode", "lines", "--script", missing),
                ("--script", "-", "--script-mode", "submission", "--stay"),
                ("--stay", "--script-mode", "submission", "--script", ""),
                ("--script", missing, "--stay", "--script-mode", "submission", "--stay"),
                ("--stay", "--check", "--script", missing, "--script-mode", "submission"),
                ("--check", "--script-mode", "submission", "--script", missing, "--stay"),
                ("--stay", "true", "--script-mode", "submission", "--script", missing),
            )
            for flags in cases:
                with self.subTest(flags=flags):
                    actual = self.invoke(flags, "objects;\n")
                    self.assertEqual(actual.returncode, 2, actual.stderr)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("usage: larch3", actual.stderr)
                    self.assertNotIn("cannot open script", actual.stderr)
            for reverse in (False, True):
                actual = self.setup(temporary, "", stdin="objects;\nquit;\n", reverse=reverse)
                self.okay(actual)
                self.assertEqual(len(self.rows(actual, "objects ")), 1)
            help_result = self.invoke(("--help",))
            self.assertEqual(help_result.returncode, 0, help_result.stderr)
            self.assertIn("--stay", help_result.stdout)

    def test_empty_const_only_immediate_eof_and_counted_newline(self):
        with tempfile.TemporaryDirectory(prefix="ogi-stay-eof-") as temporary:
            for setup in ("", "const seed=1979; const path=\"missing.pb\";", "const n=1;\n"):
                self.okay(self.setup(temporary, setup))
                actual = self.setup(temporary, setup, stdin="objects;\nquit;\n")
                self.okay(actual)
                self.assertEqual(self.rows(actual, "objects ")[0]["graphs"], "0")
            actual = self.setup(temporary, "help;", ("--max-source-bytes", "6"))
            self.okay(actual)
            self.assertIn("sample_batch(PREFIX", actual.stdout)
            actual = self.setup(temporary, "help;", ("--max-source-bytes", "5"), stdin="quit;\n")
            self.stopped(actual, 0, "command source exceeds submission cap")
            self.assertEqual(actual.stdout, "")

    def test_setup_quit_and_all_setup_failures_suppress_stdin_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-stay-stop-") as temporary:
            root = Path(temporary)
            fixture = root / "tiny.pb"
            fixture.write_bytes(feedback_fixture())
            sentinel = root / "stdin-must-not-run.pb"
            stdin = f'save(source,"{sentinel}");\nobjects;\n'
            for source in ("quit;", f'load(source,"{fixture}"); quit; stats(absent);'):
                actual = self.setup(root, source, stdin=stdin)
                self.okay(actual)
                self.assertNotIn("objects ", actual.stdout)
                self.assertFalse(sentinel.exists())
            for tail in ("quit; unknown;", "quit; const bad=missing;", "const bad=0-1;", "sample("):
                actual = self.setup(root, f'load(source,"{fixture}"); {tail}', stdin=stdin)
                self.stopped(actual, 0)
                self.assertEqual(actual.stdout, "")
                self.assertFalse(sentinel.exists())
            actual = self.setup(root, f'load(source,"{fixture}"); stats(absent);', stdin=stdin)
            self.stopped(actual, 1)
            self.assertEqual(len(self.rows(actual, "loaded ")), 1)
            self.assertNotIn("objects ", actual.stdout)
            self.assertFalse(sentinel.exists())
            missing = self.invoke(("--script-mode", "submission", "--script", str(root / "absent"), "--stay"), stdin)
            self.assertEqual(missing.returncode, 1, missing.stderr)
            self.assertIn("cannot open script", missing.stderr)
            directory = self.invoke(("--stay", "--script-mode", "submission", "--script", temporary), stdin)
            self.stopped(directory, 0, "command stream read failed")

    def test_retired_bindings_and_checked_cumulative_runtime_prefix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-stay-scope-") as temporary:
            root = Path(temporary)
            fixture = root / "tiny.pb"
            fixture.write_bytes(feedback_fixture())
            sentinel = root / "not-written.pb"
            setup = f'const path="{fixture}"; const seed=1979; const output="{sentinel}"; load(source,path);'
            for stdin in ("sample(out,source,seed,12);\n", "save(source,output);\n"):
                actual = self.setup(root, setup, stdin=stdin)
                self.stopped(actual, 1, "unknown constant name")
                self.assertEqual(len(self.rows(actual, "loaded ")), 1)
                self.assertNotIn("sampled ", actual.stdout)
                self.assertFalse(sentinel.exists())
            actual = self.setup(root, setup, stdin=f'objects;\nstats(absent);\nsave(source,"{sentinel}");\n')
            self.stopped(actual, 2)
            self.assertEqual(self.rows(actual, "objects ")[0]["graphs"], "1")
            self.assertEqual(self.rows(actual, "objects ")[0]["loads"], "1")
            self.assertFalse(sentinel.exists())
            immediate = self.setup(root, setup)
            self.okay(immediate)
            self.assertEqual(len(self.rows(immediate, "loaded ")), 1)

    def test_setup_output_failure_never_enters_stdin(self):
        with tempfile.TemporaryDirectory(prefix="ogi-stay-output-") as temporary:
            root = Path(temporary)
            fixture = root / "tiny.pb"
            fixture.write_bytes(feedback_fixture())
            sentinel = root / "not-written.pb"
            script = root / "setup.l3"
            script.write_text(f'load(source,"{fixture}");', encoding="ascii")
            with open("/dev/full", "w", encoding="ascii") as sink:
                actual = subprocess.run([str(OPTIONS.larch3), "--stay", "--script", str(script), "--script-mode", "submission"],
                                        input=f'save(source,"{sentinel}");\n', text=True,
                                        stdout=sink, stderr=subprocess.PIPE, timeout=30)
            self.assertEqual(actual.returncode, 1, actual.stderr)
            self.assertIn("committed_commands=1;", actual.stderr)
            self.assertIn("command output failed", actual.stderr)
            self.assertFalse(sentinel.exists())
            self.assertNotIn("ownership imbalance", actual.stderr)

    def test_actual_terminal_recovery_and_setup_file_closed_before_prompt(self):
        with tempfile.TemporaryDirectory(prefix="ogi-stay-tty-") as temporary:
            root = Path(temporary)
            fixture = root / "tiny.pb"
            fixture.write_bytes(feedback_fixture())
            script = root / "setup.l3"
            script.write_text(f'load(source,"{fixture}");', encoding="ascii")
            master, slave = pty.openpty()
            process = None
            try:
                process = subprocess.Popen([str(OPTIONS.larch3), "--stay", "--script", str(script), "--script-mode", "submission"],
                                           stdin=slave, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                os.close(slave)
                slave = -1
                prefix = bytearray()
                deadline = time.monotonic() + 30
                while b"larch3> " not in prefix:
                    remaining = deadline - time.monotonic()
                    self.assertGreater(remaining, 0, "terminal prompt did not arrive")
                    ready, _, _ = select.select([process.stdout], [], [], remaining)
                    self.assertTrue(ready, "terminal prompt timed out")
                    piece = os.read(process.stdout.fileno(), 4096)
                    self.assertTrue(piece, "CLI exited before terminal prompt")
                    prefix.extend(piece)
                # Proves a successful CLOSE before resident reads; it does not
                # fabricate or claim an injected fclose-error branch.
                links = []
                for descriptor in Path(f"/proc/{process.pid}/fd").iterdir():
                    try:
                        links.append(os.readlink(descriptor))
                    except FileNotFoundError:
                        pass
                self.assertNotIn(str(script), links)
                os.write(master, b"unknown;\nobjects;\nquit;\n")
                remainder, errors = process.communicate(timeout=30)
                output = (bytes(prefix) + remainder).decode("ascii")
                errors = errors.decode("ascii")
                self.assertEqual(process.returncode, 0, errors)
                self.assertIn("committed_commands=1;", errors)
                self.assertIn("unknown command", errors)
                self.assertGreaterEqual(output.count("larch3> "), 3)
                self.assertIn("objects graphs=1", output)
                self.assertEqual(output.count("loaded source "), 1)
            finally:
                if process is not None and process.poll() is None:
                    process.kill()
                    process.communicate()
                if slave >= 0:
                    os.close(slave)
                os.close(master)

    def test_four_choice_rich_stay_workflows_match_literal_full_pb_controls(self):
        mib = 1 << 20
        limits = ("--memory-bytes", str(64 * mib), "--aggregate-bytes", str(512 * mib),
                  "--controller-bytes", str(32 * mib), "--output-bytes", str(32 * mib))
        with tempfile.TemporaryDirectory(prefix="ogi-stay-science-") as temporary:
            root = Path(temporary)
            fixture = root / "choices.pb"
            fixture.write_bytes(feedback_fixture())
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    exported = []
                    for stay in (False, True):
                        tag = f"{storage}-{workers}-{'stay' if stay else 'literal'}"
                        samples = [root / f"{tag}-{i}.pb" for i in range(4)]
                        before, after = root / f"{tag}-before.pb", root / f"{tag}-after.pb"
                        commands = ["objects;", "stats(source);", f'save(source,"{before}");',
                                    "sample_batch(out,source,1979,12,4);"]
                        commands += [f'save(out_{i},"{path}");' for i, path in enumerate(samples)]
                        commands += [f'save(source,"{after}");']
                        commands += [f"drop(out_{i});" for i in range(4)]
                        commands += ["drop(source);", "objects;", "quit;"]
                        flags = (*limits, "--storage", storage, "--workers", workers)
                        if stay:
                            actual = self.setup(root, f'const data="{fixture}"; const input=data; load(source,input);',
                                                flags, "\n".join(commands) + "\n", name=f"{tag}.l3")
                        else:
                            actual = self.invoke(flags, f'load(source,"{fixture}");\n' + "\n".join(commands) + "\n")
                        with self.subTest(storage=storage, workers=workers, stay=stay):
                            self.okay(actual)
                            self.assertEqual(len(self.rows(actual, "loaded ")), 1)
                            inventory = self.rows(actual, "objects ")
                            self.assertEqual([row["graphs"] for row in inventory], ["1", "0"])
                            self.assertEqual([row["loads"] for row in inventory], ["1", "1"])
                            jobs = self.rows(actual, "sample_job ")
                            self.assertEqual([int(row["id"]) for row in jobs], [12, 13, 14, 15])
                            for row in jobs:
                                self.assertEqual((row["selected_nodes"], row["selected_edges"], row["selected_mutations"]), ("16", "15", "19"))
                                self.assertEqual((row["choice_groups"], row["rng_draws"]), ("1", "1"))
                            self.assertEqual(before.read_bytes(), after.read_bytes())
                            exported.append([path.read_bytes() for path in samples] + [before.read_bytes()])
                    self.assertEqual(exported[0], exported[1])
                    # Known independent tiny-fixture choices1,1,0,1, not a claim
                    # that the real10k input supplies biological diversity.
                    self.assertEqual(exported[1][0], exported[1][1])
                    self.assertNotEqual(exported[1][0], exported[1][2])
                    self.assertEqual(exported[1][0], exported[1][3])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
