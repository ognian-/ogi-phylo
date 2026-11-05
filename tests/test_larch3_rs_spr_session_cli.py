#!/usr/bin/env python3
"""Independent App346 authored session lifecycle and owned scientific outputs.

Only frozen public response contracts and predecessor test oracles were read.
Root alone installs/builds/runs this original after the source-first barrier.
"""
import argparse
from functools import lru_cache
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
import test_larch3_rs_spr_descent_cli as held
from test_larch3_rs_joint_profiles_cli import encoded, objective
from test_larch3_rs_spr_sweep_cli import neighborhood, clades, named
from test_larch3_rs_checkpoint_cli import wire_checkpoint


WORK = 1000000000
NONE = (1 << 64) - 1
CLI_CALLS = 0
SEARCH_FIELDS = ("prepare_work", "seed_work", "search_work", "cuts", "moves",
                 "cuts_completed", "moves_scored", "classes_completed", "target_class_cells",
                 "reuse_work", "reuse_copy_bytes", "reuse_buffer_bytes", "frozen_cache_bytes",
                 "frozen_cache_ready", "frozen_cache_hits", "frozen_outside_cache_bytes",
                 "frozen_outside_cache_ready", "frozen_outside_reuse_cells")
PURE_FIELDS = (*SEARCH_FIELDS, "next_source", "advances", "completed_batches", "work",
               "neighborhood_complete", "retained", "retained_total", "retained_ua")


@lru_cache(maxsize=1)
def independent():
    reference, masks = held.data()
    answer = neighborhood(held.SOURCE, reference, masks)
    assert (answer["seed"], answer["score"], answer["cut"], answer["target"],
            answer["cuts"], answer["moves"]) == ((7, 1), (5, 1), 0, 2, 10, 68)
    return answer


def prefix(path, drop_raw=True):
    return f'load(raw,"{path}");rs_fold_input(carrier,raw);' + ("drop(raw);" if drop_raw else "")


class RsSprSessionCli(unittest.TestCase):
    def invoke(self, program="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        actual = subprocess.run([str(OPTIONS.larch3), *LIMITS,
                                 "--max-node-site-work", str(WORK), "--tile-sites", "1", *flags],
                                input=program, text=True, capture_output=True, timeout=45)
        print(f"rs_spr_session_cli attempt={CLI_CALLS} exit={actual.returncode}", flush=True)
        return actual

    @staticmethod
    def rows(actual, command):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(command + " ")]

    def row(self, actual, command):
        rows = self.rows(actual, command)
        self.assertEqual(len(rows), 1, actual.stdout)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        final = self.rows(actual, "objects")[-1]
        self.assertEqual(tuple(final[k] for k in ("graphs", "folds", "private_owned_bytes",
                                                  "private_reserved_bytes")), ("0",) * 4)

    def session(self, row, cap=WORK):
        self.assertEqual(row["scope"], "full_legal_rooted_binary_spr")
        self.assertIn(row["phase"], ("unavailable", "paused", "scanned", "stopped", "finished"))
        self.assertIn(row["stop"], ("none", "early_finish", "resource_limit", "cancelled", "invalid"))
        self.assertEqual(row["status"], "complete" if row["completed"] == "1" else "incomplete")
        self.assertGreaterEqual(int(row["session"]), 0)
        self.assertLessEqual(int(row["session"]), NONE)
        self.assertLessEqual(int(row["work"]), cap)
        self.assertLessEqual(int(row["query_current_bytes"]), int(row["query_limit_bytes"]))
        self.assertLessEqual(int(row["query_peak_bytes"]), int(row["query_limit_bytes"]))
        self.assertTrue(all(name not in row for name in ("global_optimal", "all_optimal", "converged")))

    def score(self, actual, total, ua, name="winner"):
        rows = [r for r in self.rows(actual, "rs_score")]
        self.assertEqual(len(rows), 1, actual.stdout)
        row = rows[0]
        self.assertEqual(tuple(row[k] for k in ("status", "completed", "total", "ua")),
                         ("complete", "1", str(total), str(ua)))
        return row

    def checkpoint(self, actual, path, tree, total, ua, domain=None):
        row = self.row(actual, "rs_checkpoint")
        self.assertEqual(tuple(row[k] for k in ("completed", "verified", "published", "total", "ua",
                                                "verified_total", "verified_ua")),
                         ("1", "1", "1", str(total), str(ua), str(total), str(ua)))
        reference, masks = held.data() if domain is None else domain
        ref, identity, observations, actual_tree = wire_checkpoint(path)
        self.assertEqual((ref, identity), (reference.encode(), b"synthetic-rs-stage1"))
        self.assertEqual(observations,
                         {named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(masks)})
        self.assertEqual(clades(actual_tree), clades(named(tree)))
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(child) for child in part)
        self.assertEqual(objective(unname(actual_tree), reference, masks), (total, ua))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(row["encoded_bytes"], row["bytes_written"])
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])

    def produce(self, path, batch, chunk, checkpoint=None):
        answer = independent()
        batches = (answer["eligible"] + batch - 1) // batch
        remaining = (batches + chunk - 1) // chunk if chunk != NONE else 1
        advances = f"rs_spr_advance(search,1);rs_spr_status(search);"
        advances += f"rs_spr_advance(search,{chunk});" * (remaining + 1)
        save = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return (prefix(path) + f"rs_spr_begin(search,carrier,{batch});rs_spr_status(search);"
                "rs_drop(carrier);rs_spr_advance(search,0);rs_spr_status(search);" + advances +
                "rs_spr_status(search);rs_spr_finish(winner,search);rs_spr_status(search);"
                "rs_spr_drop(search);rs_score(winner);" + save + "rs_drop(winner);objects;")

    def test_completed_full_pattern_search_and_owned_checkpoint_across_calls(self):
        answer = independent()
        with tempfile.TemporaryDirectory(prefix="ogi-rs-session-cli-") as temporary:
            root = Path(temporary)
            path = root / "source.pb"
            reference, masks = held.data()
            path.write_bytes(encoded(held.SOURCE, reference, masks))
            for storage, workers in (("chain", "1"), ("cdra", "4")):
                reference_rows = {}
                for batch in (1, 2, 64):
                    for chunk in (1, 2, 7, NONE):
                        with self.subTest(storage=storage, workers=workers, batch=batch, chunk=chunk):
                            checkpoint = root / f"b{batch}-c{chunk}-{storage}.pb"
                            actual = self.invoke(self.produce(path, batch, chunk, checkpoint),
                                                 ("--storage", storage, "--workers", workers))
                            self.retired(actual)
                            begin = self.row(actual, "rs_spr_begin")
                            status = self.rows(actual, "rs_spr_status")
                            self.assertEqual(len(status), 5, actual.stdout)
                            zero = self.rows(actual, "rs_spr_advance")[0]
                            finish = self.row(actual, "rs_spr_finish")
                            drop = self.row(actual, "rs_spr_drop")
                            for row in (begin, *status, *self.rows(actual, "rs_spr_advance"), finish, drop):
                                self.session(row)
                                self.assertEqual(row["session"], begin["session"])
                                self.assertEqual((row["source_slot"], row["source_generation"]),
                                                 (begin["source_slot"], begin["source_generation"]))
                            self.assertEqual((begin["phase"], begin["published"], begin["source_current"],
                                              begin["seed_total"], begin["seed_ua"]),
                                             ("paused", "0", "1", "7", "1"))
                            self.assertEqual({key: status[0][key] for key in PURE_FIELDS},
                                             {key: zero[key] for key in PURE_FIELDS})
                            self.assertEqual({key: status[0][key] for key in PURE_FIELDS},
                                             {key: status[1][key] for key in PURE_FIELDS})
                            self.assertEqual(zero["source_current"], "0")
                            self.assertEqual((status[-2]["phase"], status[-2]["neighborhood_complete"],
                                              status[-2]["retained"], status[-2]["completed"],
                                              status[-2]["verified"], status[-2]["published"]),
                                             ("scanned", "1", "0", "0", "0", "0"))
                            wanted = {"phase": "finished", "stop": "none", "status": "complete",
                                      "published": "1", "retained": "1", "retained_is_seed": "0",
                                      "retained_total": "5", "retained_ua": "1", "total": "5", "ua": "1",
                                      "completed": "1", "verified": "1", "improved": "1", "plateau": "0",
                                      "no_eligible": "0", "source_current": "0", "selected_cut": "0",
                                      "selected_target": "2", "cuts_completed": "10", "moves_scored": "68",
                                      "classes_completed": "3", "target_class_cells": "204"}
                            self.assertEqual({key: finish[key] for key in wanted}, wanted)
                            self.assertEqual(int(finish["completed_batches"]),
                                             (answer["eligible"] + batch - 1) // batch)
                            self.assertEqual((status[-1]["phase"], status[-1]["retained"],
                                              status[-1]["published"]), ("finished", "1", "0"))
                            self.assertEqual(drop["query_current_bytes"], "0")
                            self.assertLessEqual(int(drop["reserved_bytes"]), int(status[-1]["reserved_bytes"]))
                            observed = {key: finish[key] for key in SEARCH_FIELDS}
                            if batch in reference_rows:
                                self.assertEqual(observed, reference_rows[batch])
                            else:
                                reference_rows[batch] = observed
                            self.score(actual, 5, 1)
                            self.checkpoint(actual, checkpoint, answer["tree"], 5, 1)
                            if batch == 2 and chunk == 1:
                                fresh = self.invoke(f'load(raw,"{checkpoint}");rs_fold_input(winner,raw);'
                                                    'drop(raw);rs_score(winner);rs_drop(winner);objects;',
                                                    ("--storage", storage, "--workers", workers))
                                self.retired(fresh);self.score(fresh, 5, 1)

    def test_early_finish_and_hard_work_prefix_keep_the_verified_seed(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-session-stops-") as temporary:
            root = Path(temporary)
            path = root / "source.pb"
            reference, masks = held.data()
            path.write_bytes(encoded(held.SOURCE, reference, masks))
            full = self.invoke(self.produce(path, 1, 1))
            self.retired(full)
            status = self.rows(full, "rs_spr_status")
            first_work, scanned_work = int(status[2]["work"]), int(status[-2]["work"])
            self.assertLess(first_work, scanned_work)
            hard_cap = first_work + (scanned_work - first_work) // 2
            cases = (("early", "", WORK, "early_finish"),
                     ("cut-prefix", "rs_spr_advance(search,1);", WORK, "early_finish"),
                     ("hard", "rs_spr_advance(search,18446744073709551615);", hard_cap, "resource_limit"),
                     # An exact complete-search cap leaves no fresh terminal
                     # verification work. No measured finish-cost constant or
                     # interner/address-dependent work is used as an oracle.
                     ("late", "rs_spr_advance(search,18446744073709551615);", scanned_work, "resource_limit"))
            for name, advance, cap, stop in cases:
                with self.subTest(name=name):
                    checkpoint = root / f"{name}.pb"
                    program = (prefix(path) + "rs_spr_begin(search,carrier,1);rs_drop(carrier);" + advance +
                               "rs_spr_finish(winner,search);rs_spr_status(search);rs_spr_drop(search);"
                               f'rs_score(winner);rs_checkpoint(winner,"{checkpoint}");rs_drop(winner);objects;')
                    actual = self.invoke(program, ("--max-node-site-work", str(cap)))
                    self.retired(actual)
                    row = self.row(actual, "rs_spr_finish");self.session(row, cap)
                    self.assertEqual((row["phase"], row["stop"], row["status"], row["retained"],
                                      row["retained_is_seed"], row["retained_total"], row["retained_ua"],
                                      row["improved"], row["plateau"], row["published"]),
                                     ("finished", stop, "incomplete", "1", "1", "7", "1", "0", "0", "1"))
                    self.assertEqual(self.row(actual, "rs_spr_status")["published"], "0")
                    if name == "hard":
                        advance_row = self.row(actual, "rs_spr_advance")
                        self.assertEqual((advance_row["phase"], advance_row["stop"],
                                          advance_row["neighborhood_complete"]), ("stopped", "resource_limit", "0"))
                        self.assertGreaterEqual(int(advance_row["cuts_completed"]), 1)
                    if stop == "resource_limit":
                        self.assertGreater(int(row["stop_error"]), 0)
                    self.score(actual, 7, 1)
                    self.checkpoint(actual, checkpoint, held.SOURCE, 7, 1)

    def test_complete_zero_and_noeligible_remain_distinct(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-session-empty-") as temporary:
            root = Path(temporary)
            reference, _ = held.data()
            masks = [[1 << "ACGT".index(base) for base in reference] for _ in range(6)]
            cases = ((held.SOURCE, reference, masks, "plateau"), ("a", "G", [[15]], "no_eligible"))
            for index, (tree, ref, observations, flag) in enumerate(cases):
                path = root / f"source-{index}.pb"
                path.write_bytes(encoded(tree, ref, observations))
                actual = self.invoke(prefix(path) + 'rs_spr_begin(search,carrier,64);rs_drop(carrier);'
                                     'rs_spr_advance(search,18446744073709551615);rs_spr_finish(winner,search);'
                                     'rs_spr_drop(search);rs_score(winner);rs_drop(winner);objects;')
                self.retired(actual)
                row = self.row(actual, "rs_spr_finish")
                self.assertEqual((row["status"], row["completed"], row["verified"], row["improved"],
                                  row["retained_total"], row["retained_ua"], row[flag]),
                                 ("complete", "1", "1", "0", "0", "0", "1"))
                other = "no_eligible" if flag == "plateau" else "plateau"
                self.assertEqual(row[other], "0")
                self.score(actual, 0, 0)

    def test_standalone_name_with_all_graph_slots_occupied(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-session-slots-") as temporary:
            path = Path(temporary) / "source.pb"
            reference, masks = held.data();path.write_bytes(encoded(held.SOURCE, reference, masks))
            aliases = "".join(f"rs_share(alias{i},carrier);" for i in range(14))
            drops = "".join(f"rs_drop(alias{i});" for i in range(14))
            actual = self.invoke(prefix(path, drop_raw=False) + aliases +
                                 'rs_spr_begin(search,carrier,1);rs_spr_status(search);rs_spr_drop(search);' +
                                 drops + 'rs_drop(carrier);drop(raw);objects;')
            self.retired(actual)
            self.assertEqual(self.row(actual, "rs_spr_status")["phase"], "paused")
            self.assertEqual(self.row(actual, "rs_spr_drop")["query_current_bytes"], "0")

    def test_authored_expressions_grammar_atomicity_and_runtime_prefixes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-rs-session-grammar-") as temporary:
            root = Path(temporary);path = root / "source.pb";script = root / "query.l3"
            reference, masks = held.data();path.write_bytes(encoded(held.SOURCE, reference, masks))
            script.write_text('const batch=1+1;rs_spr_begin(s,c,batch);rs_spr_advance(s,3+4);'
                              'rs_spr_status(s);rs_spr_finish(w,s);rs_spr_drop(s);', encoding="ascii")
            checked = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
            self.assertEqual((checked.returncode, checked.stdout, checked.stderr), (0, "", ""))
            malformed = ("rs_spr_begin();", "rs_spr_begin(s,c);", "rs_spr_begin(s,c,1,2);",
                         'rs_spr_begin("s",c,1);', 'rs_spr_begin(s,c,"1");',
                         "rs_spr_advance(s);", 'rs_spr_advance(s,"1");',
                         "rs_spr_status();", "rs_spr_status(s,1);", "rs_spr_finish(w);",
                         'rs_spr_finish("w",s);', "rs_spr_drop();", "rs_spr_drop(s,1);",
                         "rs_spr_advance(s,18446744073709551616);", "rs_spr_begin(s,c,-1);")
            for command in malformed:
                with self.subTest(command=command):
                    script.write_text("help;" + command, encoding="ascii")
                    failed = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((failed.returncode, failed.stdout), (1, ""), failed.stderr)
                    self.assertIn("committed_commands=0;", failed.stderr)
            base = prefix(path)
            valid_begin = base + "rs_spr_begin(search,carrier,1);"
            cases = ((base + "rs_spr_begin(search,carrier,0);", 3),
                     (base + "rs_spr_begin(search,carrier,65);", 3),
                     (base + "rs_spr_begin(carrier,carrier,1);", 3),
                     (base + "rs_spr_status(carrier);", 3),
                     (base + "rs_spr_drop(carrier);", 3),
                     (valid_begin + "rs_spr_begin(second,carrier,1);", 4),
                     (valid_begin + f'load(search,"{path}");', 4),
                     (valid_begin + "rs_share(search,carrier);", 4),
                     (valid_begin + "rs_spr_finish(search,search);", 4),
                     (valid_begin + "rs_spr_drop(search);rs_spr_status(search);", 5),
                     (valid_begin + "rs_spr_advance(search,1000);rs_spr_finish(winner,search);"
                                    "rs_spr_advance(search,1);", 6))
            for program, committed in cases:
                with self.subTest(program=program):
                    failed = self.invoke(program + f'load(suffix,"{path}");')
                    self.assertEqual(failed.returncode, 1, failed.stderr)
                    self.assertIn(f"committed_commands={committed};", failed.stderr)
                    self.assertNotIn("loaded suffix ", failed.stdout)
                    self.assertNotIn("ownership imbalance", failed.stderr)
                    self.assertNotIn("ownership imbalance", failed.stdout)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
