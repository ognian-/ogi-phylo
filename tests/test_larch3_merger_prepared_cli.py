#!/usr/bin/env python3
"""Actual prepared-publication commands; literal DAG science, not timing gates."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import test_larch3_merger_cli as old

PLAN = tuple("plan_" + key for key in (
    "attempted hit built invalidated valid source_nodes source_edges active_edges mutations "
    "bytes prepare_ns total_ns key_ns order_ns clade_ns edge_sort_ns mutation_count_ns "
    "emit_ns mutation_write_ns transfer_ns transfer_plan_ns seed_check_ns finalize_ns "
    "clade_assignments sort_calls mutation_count_edges mutation_write_edges transfer_calls "
    "transfer_roots problem problem_offset").split())
PREPARED = old.SCHEMAS["merger_publish"] + PLAN


class PreparedCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"merger_prepared_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    def assert_schema(self, actual):
        for tag, fields in {**old.SCHEMAS, "merger_publish_prepared": PREPARED}.items():
            for row in old.MergerCli.rows(actual, tag):
                self.assertEqual(set(row), set(fields), tag)

    def test_waiting_build_hit_growth_rebuild_old_path_and_source_free_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-science-") as temporary:
            root = Path(temporary)
            paths = old.MergerCli.fixtures(root)
            for storage, workers in (("chain", 1), ("cdra", 4)):
                with self.subTest(storage=storage, workers=workers):
                    ab, frozen, legacy, abc, again = [root / f"{name}-{storage}.pb"
                        for name in ("ab", "frozen", "legacy", "abc", "again")]
                    script = (old.MergerCli.setup(paths) +
                        "merger_begin(grow,base); merger_stage(grow,a,8); drop(a);\n"
                        "merger_publish_prepared(out,grow); objects;\n"
                        "merger_stage(grow,b,6); drop(b); merger_publish_prepared(out,grow);\n"
                        f'save(out,"{ab}"); merger_publish_prepared(twin,grow);\n'
                        f'merger_publish(legacy,grow); save(legacy,"{legacy}");\n'
                        "merger_stage(grow,c,1); drop(c); drop(base);\n"
                        f'merger_publish_prepared(joined,grow); save(joined,"{abc}");\n'
                        f'save(out,"{frozen}"); merger_publish_prepared(again,grow); save(again,"{again}");\n'
                        "objects; merger_retire(grow); validate(out,twin,legacy,joined); validate(again);\n"
                        "drop(out); drop(twin); drop(legacy); drop(joined); drop(again); objects; quit;\n")
                    actual = self.invoke(script, ("--storage", storage, "--workers", str(workers)))
                    self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
                    self.assert_schema(actual)
                    rows = old.MergerCli.rows(actual, "merger_publish_prepared")
                    self.assertEqual(len(rows), 5)
                    self.assertEqual([row["published"] for row in rows], ["0", "1", "1", "1", "1"])
                    self.assertEqual([row["plan_built"] for row in rows], ["0", "1", "0", "1", "0"])
                    self.assertEqual([row["plan_hit"] for row in rows], ["0", "0", "1", "0", "1"])
                    self.assertEqual([row["plan_invalidated"] for row in rows], ["0", "0", "0", "1", "0"])
                    waiting = rows[0]
                    for key, value in dict(result="none", waiting="1", ready="0", plan_attempted="0",
                            snapshot_attempted="0", output_current_bytes="0", plan_bytes="0").items():
                        self.assertEqual(waiting[key], value, key)
                    self.assertEqual([row["output_nodes"] for row in rows], ["0", "15", "15", "17", "17"])
                    self.assertEqual([row["output_edges"] for row in rows], ["0", "23", "23", "32", "32"])
                    self.assertEqual([row["output_mutations"] for row in rows], ["0", "23", "23", "38", "38"])
                    for row in rows[1:]:
                        self.assertEqual(row["plan_valid"], "1")
                        self.assertGreater(int(row["plan_bytes"]), 0)
                        self.assertLessEqual(int(row["plan_bytes"]), int(row["merger_current_bytes"]))
                        self.assertEqual(row["plan_mutation_write_edges"], row["output_edges"])
                        self.assertEqual(row["plan_transfer_calls"], "1")
                        self.assertEqual(row["plan_transfer_roots"], row["output_nodes"])
                        self.assertLessEqual(int(row["plan_transfer_plan_ns"]), int(row["plan_transfer_ns"]))
                        self.assertLessEqual(int(row["plan_seed_check_ns"]), int(row["plan_finalize_ns"]))
                        self.assertLessEqual(int(row["plan_total_ns"]), int(row["snapshot_ns"]))
                        if row["plan_hit"] == "1":
                            for key in ("key_ns", "order_ns", "clade_ns", "edge_sort_ns", "mutation_count_ns",
                                        "clade_assignments", "sort_calls", "mutation_count_edges"):
                                self.assertEqual(row["plan_" + key], "0", key)
                    self.assertEqual(len(old.MergerCli.rows(actual, "merger_publish")), 1)
                    self.assertEqual(len(old.MergerCli.rows(actual, "merger_publish", "out")), 0)
                    self.assertEqual(ab.read_bytes(), frozen.read_bytes())
                    self.assertEqual(ab.read_bytes(), legacy.read_bytes())
                    self.assertEqual(abc.read_bytes(), again.read_bytes())
                    for path, expected in ((ab, old.prerequisite_projection()),
                                           (abc, old.historical_projection()), (again, old.historical_projection())):
                        _, nodes, arcs = old.actual_projection(path)
                        self.assertEqual((nodes, arcs), expected)
                    retired = old.MergerCli.rows(actual, "merger_retire")
                    self.assertEqual(len(retired), 1)
                    self.assertEqual(retired[0]["released_current_bytes"], "0")
                    objects = old.MergerCli.rows(actual, "objects")
                    self.assertEqual([row["graphs"] for row in objects], ["3", "5", "0"])
                    self.assertTrue(all(len(row) == 13 for row in objects))

    def test_whole_command_check_only_and_malformed_forms(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-grammar-") as temporary:
            script = Path(temporary) / "source.larch"
            script.write_text('load(base,"must-not-open.pb"); const environment=1;\n'
                'merger_begin(grow,base); merger_publish_prepared(/* destination */ out,\n grow);\n'
                'merger_publish(old,grow); merger_retire(grow); quit;\n')
            actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission", "--check"))
            self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            for source in ("merger_publish_prepared(out);", "merger_publish_prepared(out,grow,extra);",
                           "merger_publish_prepared(1,grow);", 'merger_publish_prepared(out,"grow");',
                           "merger_publish_prepared(out,grow", "merger_publish_prepared(out grow);"):
                with self.subTest(source=source):
                    script.write_text(source + "\n")
                    actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission", "--check"))
                    self.assertEqual(actual.returncode, 1)
                    self.assertEqual(actual.stdout, "")
                    self.assertIn("larch3:", actual.stderr)

    def test_cheap_guards_and_unchanged_limit_admission(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-limits-") as temporary:
            base = old.MergerCli.fixtures(Path(temporary))[0]
            setup = f'load(base,"{base}"); merger_begin(grow,base); '
            flags = ("--controller-bytes", "1", "--score-bytes", "1")
            for source in ("merger_publish_prepared(base,grow);", "merger_publish_prepared(grow,grow);",
                           "merger_publish_prepared(out,missing);"):
                actual = self.invoke(setup + source + "\n")
                self.assertEqual(actual.returncode, 1)
                self.assertEqual(old.MergerCli.rows(actual, "merger_publish_prepared"), [])
                self.assertNotIn("ownership imbalance", actual.stderr)
            actual = self.invoke(setup + "merger_publish_prepared(out,grow); merger_retire(grow); "
                "drop(base); drop(out); objects; quit;\n",
                flags + ("--aggregate-bytes", str(128 * old.MIB)))
            self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stderr)
            self.assert_schema(actual)
            self.assertEqual(old.MergerCli.rows(actual, "merger_publish_prepared")[0]["plan_built"], "1")
            short = self.invoke(setup + "merger_publish_prepared(out,grow);\n",
                flags + ("--aggregate-bytes", str(128 * old.MIB - 1)))
            self.assertEqual(short.returncode, 1)
            self.assertEqual(old.MergerCli.rows(short, "merger_publish_prepared"), [])

    def test_streamed_needinput_waiting_response_commits_once_on_output_failure(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prepared-output-") as temporary:
            root = Path(temporary)
            base, a, *_ = old.MergerCli.fixtures(root)
            never = root / "never.pb"
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3), *old.LIMITS], stdin=subprocess.PIPE,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, restore_signals=False)
            try:
                process.stdin.write(f'load(base,"{base}");\nload(a,"{a}");\n'
                    'merger_begin(grow,base);\nmerger_stage(grow,a,8);\n')
                process.stdin.flush()
                for prefix in ("loaded base ", "loaded a ", "merger_begin grow ", "merger_stage grow "):
                    self.assertTrue(process.stdout.readline().startswith(prefix))
                process.stdin.write("merger_publish_prepared(waited,")
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                process.stdin.write(f'grow); save(base,"{never}");\n')
                process.stdin.close()
                process.stdin = None
                _, errors = process.communicate(timeout=30)
                self.assertEqual(process.returncode, 1, errors)
                self.assertIn("committed_commands=5;", errors)
                self.assertIn("command output failed", errors)
                self.assertFalse(never.exists())
                self.assertNotIn("ownership imbalance", errors)
            finally:
                if process.poll() is None:
                    process.kill()
                    process.communicate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
