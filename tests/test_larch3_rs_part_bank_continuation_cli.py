#!/usr/bin/env python3
"""Resident and saved RS continuation checked from independent current trees."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_continuation_oracle as oracle

sampled, fixed = oracle.sampled, oracle.fixed
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(64 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(8 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "2")
CALL_MATRIX = {"shared_fresh_format3_acquisition": 1,
               "strict_and_sampled_resident_fresh_legacy_sequences": 8,
               "cursorless_round_and_opt_in_checkpoint": 2,
               "available_state_zero_is_valid": 1,
               "max_lineage_rejects_and_explicit_seed_resets": 2,
               "complete_neutral_family_duplicates_adds_and_named_seed_constants": 1,
               "ten_format3_corruptions_and_valid_recovery": 11,
               "malformed_submission_arity_and_policy": 6,
               "continued_round_cumulative_work_cap": 3}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0


def invoke(source="", flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=45)


def load(path, target="carrier"):
    return f'load(raw,"{path}");rs_fold_input({target},raw);drop(raw);'


def begin(path, mode=1):
    policy = ",partitioned" if mode else ""
    return load(path) + f'rs_part_bank_begin(bank,carrier,clade("{sampled.name(6)}",6){policy});'


def first_fixture(mode):
    source, domain = sampled.three_loci(), sampled.data(18, 6)
    anchor = frozenset(map(sampled.name, range(6, 12)))
    before = oracle.initial(source, domain, anchor, mode)
    first, report, _ = oracle.run(before, seed=sampled.INCREMENT)
    return source, domain, before, first, report


class RsPartBankContinuationCli(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # One NEW acquisition shared read-only by the small file-mutation
        # controls. All expected science is established before the child.
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-continuation-shared-")
        cls.root = Path(cls.temporary.name)
        cls.source, cls.domain, cls.before, cls.first, cls.first_report = first_fixture(0)
        cls.original, cls.saved = cls.root / "source.pb", cls.root / "initial.bank"
        cls.original.write_bytes(fixed.encode(cls.source, cls.domain))
        cls.acquisition = invoke(begin(cls.original, 0)
                                 + f'rs_part_bank_round(first,bank,{sampled.INCREMENT},2);'
                                 + 'rs_drop(carrier);rs_drop(first);'
                                 + f'rs_part_bank_checkpoint(bank,"{cls.saved}",continuation);'
                                 + 'rs_part_bank_retire(bank);objects;')
        if (cls.acquisition.returncode, cls.acquisition.stderr) != (0, ""):
            raise AssertionError(cls.acquisition.stdout + cls.acquisition.stderr)
        cls.payload = cls.saved.read_bytes()
        actual = oracle.decode(cls.payload)
        if actual["cursor"] != (cls.first["next_rng_state"], 1):
            raise AssertionError("shared acquisition cursor differs from independently generated model")
        if actual["frames"] != tuple((source, cls.domain) for source in (cls.first["carrier"], *cls.first["donors"])):
            raise AssertionError("shared acquisition full named sources differ from literal model")

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="part-bank-continuation-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX), sort_keys=True))
        cls.temporary.cleanup()
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def rows(self, actual, prefix, unique=False):
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                fields = [word.split("=", 1) for word in line.split() if "=" in word]
                if unique:
                    self.assertEqual(len(fields), len({key for key, _ in fields}), line)
                result.append(dict(fields))
        return result

    def one(self, actual, prefix, unique=False):
        rows = self.rows(actual, prefix, unique)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def empty(self, actual):
        row = self.rows(actual, "objects ")[-1]
        keys = ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes")
        self.assertEqual(tuple(row[key] for key in keys), ("0",) * len(keys), actual.stdout)

    def cursor(self, row, state):
        expected = dict(cursor_available=str(int(state["cursor_available"])),
                        next_rng_state=str(state["next_rng_state"]), lineage_rounds=str(state["lineage_rounds"]))
        self.assertEqual({key: row[key] for key in expected}, expected)

    def round_fields(self, row, before, after, report, continued):
        domain = before["domain"]
        self.cursor(row, after)
        expected = dict(status="complete", continued=str(int(continued)),
                        topology_mode="partitioned" if after["mode"] else "strict",
                        before_version=str(len(before["donors"]) + 1), bank_version=str(len(after["donors"]) + 1),
                        donor_count=str(len(after["donors"])), partition_count="1",
                        left_options=str(len(report["options"][0])), right_options=str(len(report["options"][1])),
                        derivations=str(len(report["displays"])), classes=str(len(fixed.columns(domain)[1])),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                        seed=str(report["initial_rng_state"]), initial_rng_state=str(report["initial_rng_state"]),
                        final_rng_state=str(report["final_rng_state"]), rng_draws=str(report["rng_draws"]),
                        round_seed_total=str(report["seed_total"]), round_seed_ua=str(report["seed_ua"]), round_seed_verified="1",
                        total=str(report["total"]), ua=str(report["ua"]), verified_total=str(report["total"]), verified_ua=str(report["ua"]),
                        selected_derivation=str(report["selected"]), bnb="1", scoped_optimal="1",
                        proposals_completed=str(len(report["trace"])), proposals_retained=str(report["retained"]),
                        duplicates=str(report["duplicates"]), eligible_left_moves=str(report["eligible"][0]),
                        eligible_right_moves=str(report["eligible"][1]), adopted=str(report["adopted"]),
                        context_rebuilt=str(report["adopted"]), completed="1", published="1", query_current_bytes="0")
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(report["displays"]))
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                         ("seed_work", "proposal_work", "enrichment_work", "probe_work", "rebase_work", "final_work", "control_work")))
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        for index, proposal in enumerate(report["trace"]):
            for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "retained"):
                self.assertEqual(int(row[f"proposal{index}_{key}"]), proposal[key], key)
            self.assertGreater(int(row[f"proposal{index}_work"]), 0)

    def saved_fields(self, path, state, version=3):
        saved, declared = oracle.decode(path.read_bytes()), oracle.declaration(state)
        self.assertEqual((saved["version"], saved["mode"]), (version, state["mode"]))
        self.assertEqual(saved["header"][2:4], (len(state["donors"]) + 1, len(state["donors"])))
        self.assertEqual(saved["cursor"], (state["next_rng_state"], state["lineage_rounds"]) if version == 3 else None)
        self.assertEqual(saved["rows"], declared["rows"])
        self.assertEqual(saved["total"], len(declared["displays"]))
        self.assertEqual(saved["normalizations"], state["normalizations"])
        sources = state["carrier"], *state["donors"]
        self.assertEqual(saved["frames"], tuple((source, state["domain"]) for source in sources))
        children = fixed.find(state["carrier"], state["anchor"])
        self.assertEqual(saved["groups"], tuple(tuple(sorted(group)) for group in
                         (state["anchor"], *(fixed.members(child) for child in children))))
        self.assertEqual(saved["header"][10:], (len(state["domain"][2]), len(state["domain"][0]),
                         len(fixed.columns(state["domain"])[1]), len(declared["options"][0]),
                         len(declared["options"][1]), *fixed.score(state["carrier"], state["domain"])[:2]))
        actual_sources = tuple(frame[0] for frame in saved["frames"])
        self.assertEqual(frozenset(fixed.family(actual_sources[0], actual_sources[1:], state["anchor"])[1]),
                         frozenset(declared["displays"]))
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        return saved

    def persisted(self, row, state, *, restored, version=3):
        self.cursor(row, state)
        expected = dict(format=f"larch3_part_bank_v{version}", wire_version=str(version),
                        continuation_restored="1" if restored and version == 3 else "0") if restored else dict(
                        format=f"larch3_part_bank_v{version}", wire_version=str(version),
                        continuation_saved="1" if version == 3 else "0")
        self.assertEqual({key: row[key] for key in expected}, expected)

    def owned(self, path, state):
        tree, domain = fixed.checkpoint(path)
        self.assertEqual((tree, domain), (state["carrier"], state["domain"]))
        self.assertEqual(fixed.score(tree, domain), fixed.score_fitch(tree, domain))

    def test_strict_and_sampled_resident_fresh_legacy_sequences(self):
        for mode, backend in ((0, "chain"), (1, "cdra")):
            source, domain, before, first, first_report = first_fixture(mode)
            second, second_report, _ = oracle.run(first)
            self.assertEqual(tuple(value[:2] for value in first_report["values"]), ((4, 0), (3, 0), (3, 0), (2, 0)))
            self.assertEqual((first_report["adopted"], first_report["selected"], first["normalizations"]), (1, 3, (2, 2, 2, 1)))
            original_rows, _ = fixed.records(source)
            current_rows, _ = fixed.records(first["carrier"])
            self.assertNotEqual(original_rows, current_rows)
            wrong_original = fixed.proposal_plan(source, first["anchor"], first["next_rng_state"], 2)[1]
            self.assertNotEqual(tuple(item["tree"] for item in wrong_original), tuple(item["tree"] for item in second_report["trace"]))
            for value, display in zip(second_report["values"], second_report["displays"]):
                self.assertEqual(value, fixed.score_fitch(display, domain))
            with tempfile.TemporaryDirectory(prefix="ogi-continuation-sequence-") as temporary:
                root = Path(temporary)
                original, saved, legacy, resident_saved, fresh_saved, owned, fresh_owned = (
                    root / name for name in ("source.pb", "initial.bank", "legacy.bank", "resident.bank", "fresh.bank", "resident.pb", "fresh.pb"))
                original.write_bytes(fixed.encode(source, domain))
                if mode:
                    prefix = load(original) + f'rs_sampled_round(first,bank,carrier,{sampled.REJECTION_SEED},2,6,6);'
                    save = f'const cursor_path="{saved}";rs_part_bank_checkpoint(bank,cursor_path,continuation);'
                else:
                    prefix = begin(original, 0) + f'rs_part_bank_round(first,bank,{sampled.INCREMENT},2);'
                    save = f'rs_part_bank_checkpoint(bank,"{saved}",continuation);'
                resident = invoke(prefix + 'rs_drop(carrier);rs_drop(first);' + save
                                  + f'rs_part_bank_checkpoint(bank,"{legacy}");'
                                  + 'rs_part_bank_round(resident,bank,1+1);'
                                  + f'rs_part_bank_checkpoint(bank,"{resident_saved}",continuation);rs_part_bank_retire(bank);'
                                  + f'rs_score(resident);rs_checkpoint(resident,"{owned}");rs_drop(resident);objects;', ("--storage", backend))
                self.success(resident)
                initial_row = self.one(resident, "rs_sampled_round first " if mode else "rs_part_bank_round first ", unique=True)
                self.round_fields(initial_row, before, first, first_report, False)
                resident_row = self.one(resident, "rs_part_bank_round resident ", unique=True)
                self.round_fields(resident_row, first, second, second_report, True)
                saves = self.rows(resident, "rs_part_bank_checkpoint bank ")
                self.assertEqual(len(saves), 3)
                self.persisted(saves[0], first, restored=False)
                self.persisted(saves[1], first, restored=False, version=2 if mode else 1)
                self.persisted(saves[2], second, restored=False)
                self.saved_fields(saved, first)
                self.saved_fields(resident_saved, second)
                self.saved_fields(legacy, first, 2 if mode else 1)
                self.assertEqual(legacy.read_bytes(), oracle.legacy_bytes(saved.read_bytes()))
                self.owned(owned, second)
                self.empty(resident)
                fresh = invoke(f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_round(fresh,bank,2);'
                               + f'rs_part_bank_checkpoint(bank,"{fresh_saved}",continuation);rs_part_bank_retire(bank);'
                               + f'rs_score(fresh);rs_checkpoint(fresh,"{fresh_owned}");rs_drop(fresh);'
                               + load(owned, "old_owned") + 'rs_score(old_owned);rs_drop(old_owned);objects;', ("--storage", backend))
                self.success(fresh)
                self.persisted(self.one(fresh, "rs_part_bank_restore bank "), first, restored=True)
                fresh_row = self.one(fresh, "rs_part_bank_round fresh ", unique=True)
                self.round_fields(fresh_row, first, second, second_report, True)
                replay_keys = ("seed", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "selected_derivation",
                               "bank_version", "donor_count", "derivations", "next_rng_state", "lineage_rounds")
                self.assertEqual(tuple(fresh_row[key] for key in replay_keys), tuple(resident_row[key] for key in replay_keys))
                self.saved_fields(fresh_saved, second)
                self.owned(fresh_owned, second)
                self.empty(fresh)
                legacy_payload = legacy.read_bytes()
                denied = invoke(f'rs_part_bank_restore(bank,"{legacy}");rs_part_bank_round(out,bank,2);', ("--storage", backend))
                self.assertEqual(denied.returncode, 1, denied.stdout + denied.stderr)
                self.assertIn("RS bank has no continuation cursor; supply an explicit seed", denied.stderr)
                self.assertFalse(self.rows(denied, "rs_part_bank_round "))
                self.assertEqual(self.one(denied, "rs_part_bank_restore bank ")["cursor_available"], "0")
                self.assertEqual(legacy.read_bytes(), legacy_payload)
                self.assertNotIn("ownership imbalance", denied.stderr)
                cursorless = dict(first, cursor_available=False, next_rng_state=0, lineage_rounds=0)
                reset, reset_report, _ = oracle.run(cursorless, seed=0)
                recovered = invoke(f'rs_part_bank_restore(bank,"{legacy}");rs_part_bank_round(reset,bank,0,2);'
                                   + 'rs_part_bank_retire(bank);rs_score(reset);rs_drop(reset);objects;', ("--storage", backend))
                self.success(recovered)
                self.round_fields(self.one(recovered, "rs_part_bank_round reset ", unique=True), cursorless, reset, reset_report, False)
                self.empty(recovered)

    def test_cursorless_round_and_opt_in_checkpoint(self):
        with tempfile.TemporaryDirectory(prefix="ogi-continuation-cursorless-") as temporary:
            forbidden = Path(temporary) / "forbidden.bank"
            for tail, reason in (('rs_part_bank_round(out,bank,2);', "RS bank has no continuation cursor; supply an explicit seed"),
                                 (f'rs_part_bank_checkpoint(bank,"{forbidden}",continuation);', "RS bank has no continuation cursor to save")):
                actual = invoke(begin(self.original, 0) + tail)
                self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                self.assertIn(reason, actual.stderr)
                self.assertFalse(forbidden.exists())
                self.assertEqual(list(Path(temporary).glob("*.tmp.*")), [])
                self.assertNotIn("ownership imbalance", actual.stderr)

    def test_available_state_zero_is_valid(self):
        state = dict(self.first, next_rng_state=0)
        after, report, _ = oracle.run(state)
        with tempfile.TemporaryDirectory(prefix="ogi-continuation-zero-") as temporary:
            path = Path(temporary) / "zero.bank"
            path.write_bytes(oracle.word_at(self.payload, 152, 0))
            self.assertEqual(oracle.decode(path.read_bytes())["cursor"], (0, 1))
            actual = invoke(f'rs_part_bank_restore(bank,"{path}");rs_part_bank_round(out,bank,2);'
                            + 'rs_part_bank_retire(bank);rs_drop(out);objects;')
            self.success(actual)
            self.persisted(self.one(actual, "rs_part_bank_restore bank "), state, restored=True)
            self.round_fields(self.one(actual, "rs_part_bank_round out ", unique=True), state, after, report, True)
            self.empty(actual)

    def test_max_lineage_rejects_and_explicit_seed_resets(self):
        state = dict(self.first, lineage_rounds=oracle.MAX64)
        with self.assertRaisesRegex(ValueError, "overflow before round work"):
            oracle.run(state)
        with tempfile.TemporaryDirectory(prefix="ogi-continuation-overflow-") as temporary:
            path = Path(temporary) / "max.bank"
            payload = oracle.word_at(self.payload, 160, oracle.MAX64)
            path.write_bytes(payload)
            self.assertEqual(oracle.decode(payload)["cursor"], (state["next_rng_state"], oracle.MAX64))
            denied = invoke(f'rs_part_bank_restore(bank,"{path}");rs_part_bank_round(out,bank,2);')
            self.assertEqual(denied.returncode, 1, denied.stdout + denied.stderr)
            self.assertIn("RS bank continuation lineage exhausted; supply an explicit seed", denied.stderr)
            self.assertFalse(self.rows(denied, "rs_part_bank_round "))
            self.assertEqual(path.read_bytes(), payload)
            self.assertNotIn("ownership imbalance", denied.stderr)
            reset, report, _ = oracle.run(state, seed=0)
            actual = invoke(f'rs_part_bank_restore(bank,"{path}");rs_part_bank_round(reset,bank,0,2);'
                            + 'rs_part_bank_retire(bank);rs_drop(reset);objects;')
            self.success(actual)
            self.round_fields(self.one(actual, "rs_part_bank_round reset ", unique=True), state, reset, report, False)
            self.empty(actual)

    def test_complete_neutral_family_duplicates_adds_and_named_seed_constants(self):
        source, domain = sampled.singleton_locus(), sampled.data(8, neutral=True)
        anchor = frozenset(map(sampled.name, range(6)))
        before = oracle.initial(source, domain, anchor, 1)
        first, first_report, _ = oracle.run(before, seed=0)
        donors = oracle.full_pair_donors(first)
        saturated = first
        add_states, changes = [], []
        for donor in donors:
            saturated, changed = oracle.add(saturated, donor)
            add_states.append(saturated)
            changes.append(changed)
        self.assertTrue(any(changes))
        states, reports = [saturated], []
        for seed in (None, 0, 0, None):
            after, report, continued = oracle.run(states[-1], seed=seed)
            self.assertEqual((report["retained"], report["duplicates"], report["adopted"]), (0, 2, 0))
            states.append(after)
            reports.append((report, continued))
        with tempfile.TemporaryDirectory(prefix="ogi-continuation-duplicates-") as temporary:
            root = Path(temporary)
            original, old_default, new_default = root / "source.pb", root / "old.bank", root / "new.bank"
            original.write_bytes(fixed.encode(source, domain))
            script = load(original) + f'rs_part_bank_begin(bank,carrier,clade("{sampled.name(0)}",6),partitioned);'
            script += 'const continue=0;const continuation=0;rs_part_bank_round(first,bank,0,2);rs_drop(first);'
            for index, donor in enumerate(donors):
                path = root / f"donor-{index}.pb"
                path.write_bytes(fixed.encode(donor, domain))
                script += load(path, "donor") + 'rs_part_bank_add(bank,donor);rs_drop(donor);'
            script += f'rs_part_bank_checkpoint(bank,"{old_default}");'
            script += ('rs_part_bank_round(next,bank,2);rs_drop(next);'
                       'rs_part_bank_round(reset_a,bank,continue+0,2);rs_drop(reset_a);'
                       'rs_part_bank_round(reset_b,bank,continuation+0,2);rs_drop(reset_b);'
                       'rs_part_bank_round(last,bank,2);rs_drop(last);')
            script += f'rs_part_bank_checkpoint(bank,"{new_default}");rs_drop(carrier);rs_part_bank_retire(bank);objects;'
            actual = invoke(script)
            self.success(actual)
            self.round_fields(self.one(actual, "rs_part_bank_round first ", unique=True), before, first, first_report, False)
            add_rows = self.rows(actual, "rs_part_bank_add bank ")
            self.assertEqual(len(add_rows), len(donors))
            for row, state, changed in zip(add_rows, add_states, changes):
                self.cursor(row, first)
                self.assertEqual((int(row["bank_version"]), int(row["changed"])), (len(state["donors"]) + 1, int(changed)))
            for index, name in enumerate(("next", "reset_a", "reset_b", "last")):
                report, continued = reports[index]
                self.round_fields(self.one(actual, f"rs_part_bank_round {name} ", unique=True), states[index], states[index + 1], report, continued)
            self.assertEqual(old_default.read_bytes(), new_default.read_bytes())
            self.empty(actual)

    def test_ten_format3_corruptions_and_valid_recovery(self):
        self.saved_fields(self.saved, self.first)
        self.round_fields(self.one(self.acquisition, "rs_part_bank_round first ", unique=True), self.before, self.first, self.first_report, False)
        original = self.payload
        decoded = oracle.decode(original)
        mutations = {"unknown_cursor_policy": oracle.word_at(original, 144, 2),
                     "zero_lineage": oracle.word_at(original, 160, 0),
                     "unknown_topology": oracle.word_at(original, 168, 2),
                     "zero_partitions": oracle.word_at(original, 176, 0),
                     "nonzero_first_derivation_offset": oracle.word_at(original, 224, 1),
                     "class_count_mismatch": oracle.word_at(original, 104, decoded["header"][12] + 1),
                     "truncated_cursor": original[:160],
                     "truncated_last_frame": original[:-9],
                     "trailing_byte": original + b"x",
                     "unknown_frame_normalization": oracle.word_at(original, decoded["frame_offsets"][0] + 8, 3)}
        self.assertEqual(len(mutations), 10)
        with tempfile.TemporaryDirectory(prefix="ogi-continuation-corrupt-") as temporary:
            root = Path(temporary)
            for name, payload in mutations.items():
                with self.subTest(name=name):
                    with self.assertRaises((AssertionError, ValueError, UnicodeError)):
                        oracle.decode(payload)
                    path = root / f"{name}.bank"
                    path.write_bytes(payload)
                    actual = invoke(f'rs_part_bank_restore(bank,"{path}");')
                    self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                    self.assertFalse(self.rows(actual, "rs_part_bank_restore "))
                    self.assertEqual(path.read_bytes(), payload)
                    self.assertNotIn("ownership imbalance", actual.stderr)
            legacy = root / "legacy.bank"
            recovered = invoke(f'rs_part_bank_restore(bank,"{self.saved}");rs_part_bank_checkpoint(bank,"{legacy}");rs_part_bank_retire(bank);objects;')
            self.success(recovered)
            self.persisted(self.one(recovered, "rs_part_bank_restore bank "), self.first, restored=True)
            self.assertEqual(legacy.read_bytes(), oracle.legacy_bytes(original))
            self.assertEqual(self.saved.read_bytes(), original)
            self.empty(recovered)

    def test_malformed_submission_arity_and_policy(self):
        invalid = ('rs_part_bank_round(out,b);', 'rs_part_bank_round(out,b,1,2,3);',
                   'rs_part_bank_round(out,b,1+);', 'rs_part_bank_checkpoint(b,"x",unknown);',
                   'rs_part_bank_checkpoint(b,"x","continuation");',
                   'rs_part_bank_checkpoint(b,"x",continuation,continuation);')
        with tempfile.TemporaryDirectory(prefix="ogi-continuation-syntax-") as temporary:
            path = Path(temporary) / "invalid.l3"
            for source in invalid:
                path.write_text("help;" + source, encoding="ascii")
                actual = invoke(flags=("--script", str(path), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertNotIn("ownership imbalance", actual.stderr)

    def test_continued_round_cumulative_work_cap(self):
        # Reused primary preparation makes a two-draw round cheaper than the
        # preceding cold restore. Keep one cap per operation and the exact /
        # one-less round boundary, using a larger fixed independent workload.
        draws = 16
        after, report, _ = oracle.run(self.first, draws=draws)
        prefix = f'rs_part_bank_restore(bank,"{self.saved}");rs_part_bank_round(out,bank,{draws});'
        finish = 'rs_part_bank_retire(bank);rs_drop(out);objects;'
        baseline = invoke(prefix + finish)
        self.success(baseline)
        row = self.one(baseline, "rs_part_bank_round out ", unique=True)
        self.round_fields(row, self.first, after, report, True)
        work = int(row["work"])
        self.assertGreater(work, 1)
        restore_work = int(self.one(baseline, "rs_part_bank_restore bank ")["work"])
        self.assertGreaterEqual(work - 1, restore_work,
                                "fixture cannot isolate continued-round work from its prior restore")
        with tempfile.TemporaryDirectory(prefix="ogi-continuation-work-") as temporary:
            forbidden = Path(temporary) / "forbidden.pb"
            denied = invoke(prefix + f'rs_checkpoint(out,"{forbidden}");', ("--max-node-site-work", str(work - 1)))
            self.assertEqual(denied.returncode, 1, denied.stdout + denied.stderr)
            self.assertFalse(self.rows(denied, "rs_part_bank_round "))
            self.assertFalse(forbidden.exists())
            self.assertIn("work", denied.stderr)
            self.assertNotIn("ownership imbalance", denied.stderr)
        exact = invoke(prefix + finish, ("--max-node-site-work", str(work)))
        self.success(exact)
        self.round_fields(self.one(exact, "rs_part_bank_round out ", unique=True), self.first, after, report, True)
        self.assertEqual(self.saved.read_bytes(), self.payload)
        self.empty(baseline)
        self.empty(exact)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
