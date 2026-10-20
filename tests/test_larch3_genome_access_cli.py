#!/usr/bin/env python3
"""Bounded policy parsing and tiny real CLI feedback; native full proofs are separate."""

import argparse
from itertools import product
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


def feedback_fixture():
    """Native PB encoding of the existing 23-node/two-topology feedback model."""
    def varint(value):
        result = bytearray()
        while value >= 128:
            result.append((value & 127) | 128)
            value >>= 7
        result.append(value)
        return bytes(result)

    def integer(field, value):
        return varint(field << 3) + varint(value)

    def message(field, value):
        return varint((field << 3) | 2) + varint(len(value)) + value

    parents = (0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
               8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14)
    children = (1, 8, 2, 3, 4, 5, 6, 7, 15, 16, 17, 18, 19, 20, 21, 22,
                9, 10, 11, 12, 13, 14, 15, 17, 16, 18, 19, 21, 20, 22)
    states = [(0, 0, 0)] + [(2, 1, 3)] * 14
    states += [(leaf % 2, 1, (leaf // 2) % 2) for leaf in range(8)]
    result = message(3, b"cli-feedback") + message(4, b"AAA")
    for edge, (parent, child) in enumerate(zip(parents, children)):
        record = (integer(1, edge) + integer(2, parent) +
                  integer(3, 0 if edge < 2 else edge % 2) + integer(4, child))
        for site, (before, after) in enumerate(zip(states[parent], states[child]), 1):
            if before != after:
                mutation = integer(1, site) + integer(2, before) + integer(3, after)
                record += message(5, mutation)
        result += message(1, record)
    for leaf in range(8):
        result += message(2, integer(1, 15 + leaf) + message(2, f"L{leaf}".encode("ascii")))
    return result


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
        for policy in ("point", "stream", "stream-events", "stream-bulk"):
            for workers in ("1", "4"):
                with self.subTest(policy=policy, workers=workers):
                    actual = self.invoke(("--fitch-genome-access", policy, "--workers", workers))
                    self.assertEqual(actual.returncode, 0, actual.stderr)
                    self.assertEqual(actual.stderr, "")
                    self.assertEqual(actual.stdout, default.stdout)

    def test_usage_documents_policy_without_replacing_commands(self):
        for arguments in (("--help",), ("--fitch-genome-access", "stream-events", "--help"),
                          ("--fitch-genome-access", "stream-bulk", "--help")):
            with self.subTest(arguments=arguments):
                actual = self.invoke(arguments, source="")
                self.assertEqual(actual.returncode, 0, actual.stderr)
                self.assertEqual(actual.stderr, "")
                self.assertIn("--fitch-genome-access point|stream|stream-events|stream-bulk", actual.stdout)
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
            for policy in ("", "invalid", "POINT", "Stream", "stream_events", "STREAM-EVENTS",
                           "stream-event", "events", "stream_bulk", "STREAM-BULK", "bulk", "1", "--help"):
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
        for access in ("point", "stream", "stream-events", "stream-bulk"):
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

    def test_numeric_errors_reject_before_any_command_effect(self):
        cases = (
            ("18446744073709551615+1", "uint64 addition overflow"),
            ("0-1", "uint64 subtraction underflow"),
            ("18446744073709551615*2", "uint64 multiplication overflow"),
            ("0*(18446744073709551615+1)", "uint64 addition overflow"),
            ("1/2", "unexpected token in numeric expression"),
            ("1+-2", "expected unsigned integer or parenthesized expression"),
        )
        for expression, diagnostic in cases:
            with self.subTest(expression=expression):
                actual = self.invoke(source=f"help; sample(tree,missing,{expression},0); quit;\n")
                self.assertEqual(actual.returncode, 1, actual.stderr)
                self.assertEqual(actual.stdout, "")
                self.assertIn(diagnostic, actual.stderr)
                self.assertIn("committed_commands=0", actual.stderr)

    def test_stream_policies_execute_tiny_feedback_and_all_assignment_seams(self):
        # Same explicit two-round workflow as test_larch3_feedback.cpp, with
        # real option/file/expression parsing. Literal science controls below
        # stay fixed; native tests own full expression/literal/direct proofs.
        mib = 1 << 20
        limits = (
            "--memory-bytes", str(64 * mib), "--aggregate-bytes", str(512 * mib),
            "--controller-bytes", str(64 * mib), "--seed-bytes", str(8 * mib),
            "--working-bytes", str(8 * mib), "--score-bytes", str(8 * mib),
            "--merge-bytes", str(32 * mib), "--output-bytes", str(32 * mib),
            "--max-search-nodes", "64", "--max-search-leaves", "8", "--tile-sites", "2",
        )
        with tempfile.TemporaryDirectory(prefix="ogi-larch3-stream-feedback-") as temporary:
            fixture = Path(temporary) / "feedback.pb"
            fixture.write_bytes(feedback_fixture())
            script = Path(temporary) / "feedback.l3"
            commands = [
                f'load(dag0,"{fixture}");', "sample(probe,dag0,2000-\n21,3*4);",
                "fitch(check,probe);", "begin(run,probe,(2-1),1+1,1+2,3-2,2-1,3-2,2700+3*6);",
                "advance(run);", "finish(saved,run);", "retire(run);",
                "drop(probe);", "drop(check_0);", "drop(saved);",
            ]
            for round_number in range(2):
                start = f"3*4+{round_number}*3"
                samples, assigned = f"s{round_number}", f"a{round_number}"
                source, destination = f"dag{round_number}", f"dag{round_number + 1}"
                commands += [
                    f"sample_batch({samples},{source},2000-21,{start},1+2);",
                    f"spr({assigned},2700+18,({start}),2-1,{samples}_0,{samples}_1,{samples}_2);",
                    f"merge({destination},{source},{assigned}_0,{assigned}_1,{assigned}_2);",
                ]
                commands += [f"drop({prefix}_{slot});" for prefix in (samples, assigned) for slot in range(3)]
                commands.append(f"drop({source});")
            commands += ["objects;", "drop(dag2);", "objects;", "quit;"]
            script.write_text("\n".join(commands) + "\n", encoding="ascii")
            for storage in ("chain", "cdra"):
                for workers in ("1", "4"):
                    for emission, policy in product(("two-pass", "journal"), ("stream-events", "stream-bulk")):
                        with self.subTest(storage=storage, workers=workers, emission=emission, policy=policy):
                            actual = self.invoke((*limits, "--script", str(script), "--storage", storage,
                                                  "--workers", workers, "--fitch-genome-access", policy,
                                                  "--fitch-emission", emission), source="")
                            self.assertEqual(actual.returncode, 0, actual.stderr)
                            self.assertEqual(actual.stderr, "")

                            def rows(prefix):
                                return [dict(item.split("=", 1) for item in line.split() if "=" in item)
                                        for line in actual.stdout.splitlines() if line.startswith(prefix)]

                            self.assertEqual(len(rows("loaded ")), 1)
                            begun = rows("begun ")
                            self.assertEqual(len(begun), 1)
                            self.assertEqual(int(begun[0]["seed"]), 2718)
                            self.assertEqual(int(begun[0]["waves"]), 1)
                            self.assertEqual(int(begun[0]["trials_per_anchor_wave"]), 1)
                            self.assertEqual(len(rows("advanced ")), 1)
                            self.assertEqual(len(rows("finished ")), 1)
                            self.assertEqual(len(rows("retired ")), 1)
                            fitch = rows("fitch_job ")
                            self.assertEqual(len(fitch), 1)
                            for key, expected in (("nodes", 16), ("edges", 15), ("leaves", 8),
                                                  ("source_score", 19), ("score", 7), ("ua_score", 1),
                                                  ("validation_score", 7), ("validation_ua_score", 1),
                                                  ("dp_passes", 1 if emission == "journal" else 2)):
                                self.assertEqual(int(fitch[0][key]), expected, key)
                            samples = rows("sample_job ")
                            self.assertEqual(len(samples), 6)
                            self.assertEqual([int(row["id"]) for row in samples], list(range(12, 18)))
                            batches = rows("sample_batch ")
                            self.assertEqual(len(batches), 2)
                            for round_number, row in enumerate(batches):
                                self.assertEqual(int(row["seed"]), 1979)
                                self.assertEqual(int(row["start"]), 12 + round_number * 3)
                                self.assertEqual(int(row["count"]), 3)
                            for row in samples[:3]:
                                self.assertEqual(int(row["selected_nodes"]), 16)
                                self.assertEqual(int(row["selected_edges"]), 15)
                                self.assertEqual(int(row["selected_mutations"]), 19)
                                self.assertEqual(int(row["choice_groups"]), 1)
                                self.assertEqual(int(row["validation_leaves"]), 8)
                            searches, jobs = rows("spr "), rows("spr_job ")
                            self.assertEqual(len(searches), 2)
                            self.assertEqual(len(jobs), 6)
                            self.assertEqual(len(rows("spr_trial ")), 6)
                            for round_number, row in enumerate(searches):
                                self.assertEqual(int(row["seed"]), 2718)
                                self.assertEqual(int(row["start"]), 12 + round_number * 3)
                                self.assertEqual(int(row["trials"]), 1)
                                self.assertEqual(int(row["count"]), 3)
                                self.assertEqual(int(row["published"]), 3)
                                self.assertEqual(int(row["search_succeeded"]), 3)
                                self.assertEqual(int(row["publication_succeeded"]), 3)
                                self.assertEqual(int(row["runtime_workers_requested"]), int(workers))
                            for row in jobs:
                                self.assertEqual(int(row["problem"]), 0)
                                self.assertEqual(int(row["completed_trials"]), 1)
                                self.assertEqual(int(row["initial_dp_passes"]), 1)
                                self.assertEqual(int(row["assigned_dp_passes"]), 1 if emission == "journal" else 2)
                                self.assertEqual(row["final_score"], row["assigned_score"])
                                self.assertEqual(row["final_score"], row["validation_score"])
                                self.assertEqual(row["final_ua_score"], row["validation_ua_score"])
                                self.assertLessEqual(int(row["final_score"]), int(row["initial_score"]))
                                self.assertEqual(int(row["working_current_bytes"]), 0)
                                self.assertGreater(int(row["output_current_bytes"]), 0)
                            merges = rows("merged ")
                            self.assertEqual(len(merges), 2)
                            for row in merges:
                                self.assertEqual(int(row["added"]), 4)
                                self.assertEqual(int(row["published"]), 1)
                                self.assertEqual(int(row["validated"]), 1)
                            inventories = rows("objects ")
                            self.assertEqual(len(inventories), 2)
                            for row, count in zip(inventories, (1, 0)):
                                self.assertEqual(int(row["graphs"]), count)
                                self.assertEqual(int(row["has_run"]), 0)
                                self.assertEqual(int(row["loads"]), 1)
                                self.assertEqual(int(row["inspections"]), 0)
                                self.assertEqual(int(row["private_reserved_bytes"]), count * 32 * mib)
                                self.assertEqual(int(row["run_reserved_bytes"]), 0)
                            self.assertEqual(len(rows("object dag2 ")), 1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
