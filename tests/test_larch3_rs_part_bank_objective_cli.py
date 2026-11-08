#!/usr/bin/env python3
"""Exact resident objective reuse against independent whole-tree controls."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_objective_oracle as oracle

continuation, sampled, fixed = oracle.continuation, oracle.sampled, oracle.fixed
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(64 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(8 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "2")
CALL_MATRIX = {"resident_mixed_hit_miss_format3_and_legacy_cold_controls": 6,
               "same_round_duplicate_is_cold_resident_repeat_is_warm": 2,
               "strict_adoption_same_part_changed_opposite_stays_fresh": 2,
               "public_score_and_manual_add_do_not_certify": 2,
               "cold_restore_and_continued_round_work_boundary": 3}
EXPECTED_CLI_CALLS, CLI_CALLS = sum(CALL_MATRIX.values()), 0


def invoke(source="", flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=45)


def load(path, target="carrier"):
    return f'load(raw,"{path}");rs_fold_input({target},raw);drop(raw);'


def begin(path, state):
    mode = ",partitioned" if state["mode"] else ""
    return load(path) + f'rs_part_bank_begin(bank,carrier,clade("{min(state["anchor"])}",{len(state["anchor"])}){mode});'


def science(report):
    keys = ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "tree", "total", "ua", "retained")
    return (tuple(tuple(item[key] for key in keys) for item in report["trace"]),
            report["displays"], report["values"], report["selected"], report["carrier"], report["donors"],
            report["initial_rng_state"], report["final_rng_state"], report["rng_draws"])


class RsPartBankObjectiveCli(unittest.TestCase):
    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="part-bank-objective-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX), sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def rows(self, actual, prefix, unique=False):
        rows = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                fields = [word.split("=", 1) for word in line.split() if "=" in word]
                if unique:
                    self.assertEqual(len(fields), len({key for key, _ in fields}), line)
                rows.append(dict(fields))
        return rows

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

    def round_fields(self, row, before, after, report, continued):
        domain = before["domain"]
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
                        context_rebuilt=str(report["adopted"]), completed="1", published="1", query_current_bytes="0",
                        cursor_available="1", next_rng_state=str(after["next_rng_state"]), lineage_rounds=str(after["lineage_rounds"]),
                        proposals_objective_reused=str(report["proposals_objective_reused"]),
                        proposals_fresh_scored=str(report["proposals_fresh_scored"]))
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(report["displays"]))
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                         ("seed_work", "proposal_work", "enrichment_work", "probe_work", "rebase_work", "final_work", "control_work")))
        self.assertGreater(int(row["seed_work"]), 0)
        self.assertGreater(int(row["final_work"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        match_work = fresh_work = 0
        for index, proposal in enumerate(report["trace"]):
            prefix = f"proposal{index}_"
            for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "retained",
                        "objective_reused", "objective_source"):
                self.assertEqual(int(row[prefix + key]), proposal[key], key)
            match, fresh = int(row[prefix + "objective_match_work"]), int(row[prefix + "fresh_score_work"])
            self.assertGreater(match, 0)
            if proposal["objective_reused"]:
                self.assertEqual(fresh, 0)
            else:
                self.assertEqual(proposal["objective_source"], oracle.MAX64)
                self.assertGreater(fresh, 0)
            self.assertLessEqual(match + fresh, int(row[prefix + "work"]))
            match_work += match
            fresh_work += fresh
        self.assertEqual(int(row["proposal_objective_match_work"]), match_work)
        self.assertEqual(int(row["proposal_fresh_score_work"]), fresh_work)
        self.assertLessEqual(match_work + fresh_work, int(row["proposal_work"]))

    def independent_vectors(self, report, domain):
        for tree, value in zip(report["displays"], report["values"]):
            self.assertEqual(fixed.score_fitch(tree, domain), value)
        for proposal in report["trace"]:
            self.assertEqual(fixed.score_fitch(proposal["tree"], domain)[:2], (proposal["total"], proposal["ua"]))

    def saved(self, path, state, version=3):
        decoded = continuation.decode(path.read_bytes())
        declared = continuation.declaration(state)
        self.assertEqual((decoded["version"], decoded["mode"]), (version, state["mode"]))
        self.assertEqual(decoded["cursor"], (state["next_rng_state"], state["lineage_rounds"]) if version == 3 else None)
        self.assertEqual(decoded["header"][2:4], (len(state["donors"]) + 1, len(state["donors"])))
        self.assertEqual(decoded["normalizations"], state["normalizations"])
        self.assertEqual(decoded["rows"], declared["rows"])
        self.assertEqual(decoded["total"], len(declared["displays"]))
        self.assertEqual(decoded["frames"], tuple((tree, state["domain"]) for tree in (state["carrier"], *state["donors"])))
        children = fixed.find(state["carrier"], state["anchor"])
        self.assertEqual(decoded["groups"], tuple(tuple(sorted(group)) for group in
                         (state["anchor"], *(fixed.members(child) for child in children))))
        self.assertEqual(decoded["header"][10:], (len(state["domain"][2]), len(state["domain"][0]),
                         len(fixed.columns(state["domain"])[1]), len(declared["options"][0]), len(declared["options"][1]),
                         *fixed.score(state["carrier"], state["domain"])[:2]))
        actual_trees = tuple(frame[0] for frame in decoded["frames"])
        self.assertEqual(frozenset(fixed.family(actual_trees[0], actual_trees[1:], state["anchor"])[1]), frozenset(declared["displays"]))
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])

    def owned(self, actual, name, path, state):
        tree, domain = fixed.checkpoint(path)
        self.assertEqual((tree, domain), (state["carrier"], state["domain"]))
        value = fixed.score(tree, domain)
        self.assertEqual(value, fixed.score_fitch(tree, domain))
        row = self.one(actual, f"rs_score {name} ")
        self.assertEqual((int(row["total"]), int(row["ua"])), value[:2])

    def test_resident_mixed_hit_miss_format3_and_legacy_cold_controls(self):
        for mode, backend in ((0, "chain"), (1, "cdra")):
            before, seed, first, first_report, warm, warm_report = oracle.best_fixture(mode)
            cold_before = oracle.restore(first)
            cold, cold_report, _ = oracle.run(cold_before)
            self.assertEqual((warm_report["proposals_objective_reused"], warm_report["proposals_fresh_scored"]), (1, 1))
            self.assertEqual((cold_report["proposals_objective_reused"], cold_report["proposals_fresh_scored"]), (0, 2))
            self.assertEqual(science(warm_report), science(cold_report))
            self.independent_vectors(first_report, before["domain"])
            self.independent_vectors(warm_report, before["domain"])
            with tempfile.TemporaryDirectory(prefix="ogi-objective-warm-") as temporary:
                root = Path(temporary)
                original, mid, legacy, warm_bank, cold_bank, warm_owned, cold_owned, legacy_owned = (
                    root / name for name in ("source.pb", "mid.bank", "legacy.bank", "warm.bank", "cold.bank", "warm.pb", "cold.pb", "legacy.pb"))
                original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
                resident = invoke(begin(original, before) + f'rs_part_bank_round(first,bank,{seed},2);'
                                  + 'rs_drop(carrier);rs_drop(first);'
                                  + f'rs_part_bank_checkpoint(bank,"{mid}",continuation);rs_part_bank_checkpoint(bank,"{legacy}");'
                                  + 'rs_part_bank_round(warm,bank,2);'
                                  + f'rs_part_bank_checkpoint(bank,"{warm_bank}",continuation);rs_part_bank_retire(bank);'
                                  + f'rs_score(warm);rs_checkpoint(warm,"{warm_owned}");rs_drop(warm);objects;', ("--storage", backend))
                self.success(resident)
                self.round_fields(self.one(resident, "rs_part_bank_round first ", True), before, first, first_report, False)
                warm_row = self.one(resident, "rs_part_bank_round warm ", True)
                self.round_fields(warm_row, first, warm, warm_report, True)
                self.saved(mid, first)
                self.saved(legacy, first, 2 if mode else 1)
                self.saved(warm_bank, warm)
                self.assertEqual(legacy.read_bytes(), continuation.legacy_bytes(mid.read_bytes()))
                self.owned(resident, "warm", warm_owned, warm)
                self.empty(resident)
                restored = invoke(f'rs_part_bank_restore(bank,"{mid}");rs_part_bank_round(cold,bank,2);'
                                  + f'rs_part_bank_checkpoint(bank,"{cold_bank}",continuation);rs_part_bank_retire(bank);'
                                  + f'rs_score(cold);rs_checkpoint(cold,"{cold_owned}");rs_drop(cold);objects;', ("--storage", backend))
                self.success(restored)
                cold_row = self.one(restored, "rs_part_bank_round cold ", True)
                self.round_fields(cold_row, cold_before, cold, cold_report, True)
                self.saved(cold_bank, cold)
                self.assertEqual(warm_bank.read_bytes(), cold_bank.read_bytes())
                self.owned(restored, "cold", cold_owned, cold)
                self.assertEqual(fixed.checkpoint(warm_owned), fixed.checkpoint(cold_owned))
                self.empty(restored)
                legacy_before = dict(oracle.restore(first, "legacy-restored-owner"),
                                     cursor_available=False, next_rng_state=0, lineage_rounds=0)
                legacy_after, legacy_report, _ = oracle.run(legacy_before, seed=first["next_rng_state"])
                self.assertEqual(legacy_report["proposals_objective_reused"], 0)
                self.assertEqual(science(legacy_report), science(warm_report))
                legacy_run = invoke(f'rs_part_bank_restore(bank,"{legacy}");rs_part_bank_round(out,bank,{first["next_rng_state"]},2);'
                                    + 'rs_part_bank_retire(bank);'
                                    + f'rs_score(out);rs_checkpoint(out,"{legacy_owned}");rs_drop(out);objects;', ("--storage", backend))
                self.success(legacy_run)
                self.round_fields(self.one(legacy_run, "rs_part_bank_round out ", True), legacy_before, legacy_after, legacy_report, False)
                self.owned(legacy_run, "out", legacy_owned, legacy_after)
                self.empty(legacy_run)

    def test_same_round_duplicate_is_cold_resident_repeat_is_warm(self):
        before, seed, first, first_report, warm, warm_report = oracle.duplicate_fixture()
        self.assertEqual(tuple(item["objective_source"] for item in first_report["trace"]), (oracle.MAX64,) * 2)
        self.assertEqual(tuple(item["objective_source"] for item in warm_report["trace"]), (1, 1))
        cold_before = oracle.restore(first)
        cold, cold_report, _ = oracle.run(cold_before, seed=seed)
        again, again_report, _ = oracle.run(cold, seed=seed)
        self.assertEqual((cold_report["proposals_fresh_scored"], again_report["proposals_fresh_scored"]), (2, 2))
        self.assertTrue(all(certificate is None for certificate in again["certificates"]))
        self.assertEqual(science(warm_report), science(cold_report))
        with tempfile.TemporaryDirectory(prefix="ogi-objective-staged-") as temporary:
            root = Path(temporary)
            original, mid, warm_bank, cold_bank = (root / name for name in ("source.pb", "mid.bank", "warm.bank", "cold.bank"))
            original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
            resident = invoke(begin(original, before) + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);rs_drop(carrier);'
                              + f'rs_part_bank_checkpoint(bank,"{mid}",continuation);rs_part_bank_round(warm,bank,{seed},2);rs_drop(warm);'
                              + f'rs_part_bank_checkpoint(bank,"{warm_bank}",continuation);rs_part_bank_retire(bank);objects;')
            self.success(resident)
            self.round_fields(self.one(resident, "rs_part_bank_round first ", True), before, first, first_report, False)
            self.round_fields(self.one(resident, "rs_part_bank_round warm ", True), first, warm, warm_report, False)
            self.saved(mid, first)
            self.saved(warm_bank, warm)
            self.empty(resident)
            restored = invoke(f'rs_part_bank_restore(bank,"{mid}");rs_part_bank_round(cold,bank,{seed},2);rs_drop(cold);'
                              + f'rs_part_bank_round(again,bank,{seed},2);rs_drop(again);'
                              + f'rs_part_bank_checkpoint(bank,"{cold_bank}",continuation);rs_part_bank_retire(bank);objects;')
            self.success(restored)
            self.round_fields(self.one(restored, "rs_part_bank_round cold ", True), cold_before, cold, cold_report, False)
            self.round_fields(self.one(restored, "rs_part_bank_round again ", True), cold, again, again_report, False)
            self.saved(cold_bank, again)
            self.assertEqual(warm_bank.read_bytes(), cold_bank.read_bytes())
            self.empty(restored)

    def test_strict_adoption_same_part_changed_opposite_stays_fresh(self):
        for backend in ("chain", "cdra"):
            before, first, first_report, second, second_report, third, third_report = oracle.opposite_fixture()
            self.assertEqual((first_report["selected"], first_report["adopted"], first_report["total"]), (1, 1, 1))
            for report in (second_report, third_report):
                self.assertEqual((report["trace"][0]["objective_reused"], report["trace"][0]["objective_source"],
                                  report["trace"][0]["total"], report["trace"][0]["retained"]), (0, oracle.MAX64, 1, 0))
                self.independent_vectors(report, before["domain"])
            with tempfile.TemporaryDirectory(prefix="ogi-objective-opposite-") as temporary:
                root = Path(temporary)
                original, bank, owned = root / "source.pb", root / "final.bank", root / "owned.pb"
                original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
                actual = invoke(begin(original, before)
                                + f'rs_part_bank_round(first,bank,{sampled.INCREMENT},2);rs_drop(first);rs_drop(carrier);'
                                + f'rs_part_bank_round(second,bank,{sampled.INCREMENT},2);rs_drop(second);'
                                + f'rs_part_bank_round(third,bank,{sampled.INCREMENT},2);'
                                + f'rs_part_bank_checkpoint(bank,"{bank}",continuation);rs_part_bank_retire(bank);'
                                + f'rs_score(third);rs_checkpoint(third,"{owned}");rs_drop(third);objects;', ("--storage", backend))
                self.success(actual)
                self.round_fields(self.one(actual, "rs_part_bank_round first ", True), before, first, first_report, False)
                self.round_fields(self.one(actual, "rs_part_bank_round second ", True), first, second, second_report, False)
                self.round_fields(self.one(actual, "rs_part_bank_round third ", True), second, third, third_report, False)
                self.saved(bank, third)
                self.owned(actual, "third", owned, third)
                self.empty(actual)

    def test_public_score_and_manual_add_do_not_certify(self):
        before, seed, _, first_report, _, _ = oracle.duplicate_fixture()
        donor = first_report["trace"][0]["tree"]
        manual, changed = oracle.manual_add(before, donor)
        self.assertTrue(changed)
        self.assertEqual(manual["certificates"], (None,))
        first, report, _ = oracle.run(manual, seed=seed)
        second, second_report, _ = oracle.run(first, seed=seed)
        self.assertEqual((report["proposals_fresh_scored"], second_report["proposals_fresh_scored"]), (2, 2))
        for backend in ("chain", "cdra"):
            with tempfile.TemporaryDirectory(prefix="ogi-objective-manual-") as temporary:
                root = Path(temporary)
                original, external, owned = root / "source.pb", root / "donor.pb", root / "owned.pb"
                original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
                external.write_bytes(fixed.encode(donor, before["domain"]))
                actual = invoke(begin(original, before) + load(external, "donor")
                                + 'rs_score(donor);rs_part_bank_add(bank,donor);rs_drop(donor);rs_drop(carrier);'
                                + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);'
                                + f'rs_part_bank_round(second,bank,{seed},2);rs_part_bank_retire(bank);'
                                + f'rs_score(second);rs_checkpoint(second,"{owned}");rs_drop(second);objects;', ("--storage", backend))
                self.success(actual)
                self.round_fields(self.one(actual, "rs_part_bank_round first ", True), manual, first, report, False)
                self.round_fields(self.one(actual, "rs_part_bank_round second ", True), first, second, second_report, False)
                self.owned(actual, "second", owned, second)
                self.empty(actual)

    def test_cold_restore_and_continued_round_work_boundary(self):
        before, seed, first, first_report, _, _ = oracle.best_fixture()
        cold_before = oracle.restore(first)
        after, report, _ = oracle.run(cold_before)
        with tempfile.TemporaryDirectory(prefix="ogi-objective-work-") as temporary:
            root = Path(temporary)
            original, mid, forbidden = root / "source.pb", root / "mid.bank", root / "forbidden.pb"
            original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
            setup = begin(original, before) + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);rs_drop(carrier);'
            setup += f'rs_part_bank_checkpoint(bank,"{mid}",continuation);rs_part_bank_retire(bank);'
            prefix = f'rs_part_bank_restore(bank,"{mid}");rs_part_bank_round(out,bank,2);'
            finish = 'rs_part_bank_retire(bank);rs_drop(out);objects;'
            baseline = invoke(setup + prefix + finish)
            self.success(baseline)
            self.round_fields(self.one(baseline, "rs_part_bank_round first ", True), before, first, first_report, False)
            row = self.one(baseline, "rs_part_bank_round out ", True)
            self.round_fields(row, cold_before, after, report, True)
            work = int(row["work"])
            restore_work = int(self.one(baseline, "rs_part_bank_restore bank ")["work"])
            self.assertGreater(work, 0)
            self.assertGreater(restore_work, 0)
            # The authored commands share a configured per-operation ceiling.
            # Their composition requires max(restore, round), independently of
            # which legitimate operation is more expensive. The workspace API
            # controls isolate the round's own limit after generous restore.
            boundary = max(work, restore_work)
            saved = mid.read_bytes()
            denied = invoke(prefix + f'rs_checkpoint(out,"{forbidden}");', ("--max-node-site-work", str(boundary - 1)))
            self.assertEqual(denied.returncode, 1, denied.stdout + denied.stderr)
            restored = self.rows(denied, "rs_part_bank_restore bank ")
            self.assertEqual(len(restored), int(restore_work <= boundary - 1), denied.stdout + denied.stderr)
            if restored:
                self.assertEqual(int(restored[0]["work"]), restore_work)
                self.assertEqual(int(restored[0]["max_work"]), boundary - 1)
            self.assertFalse(self.rows(denied, "rs_part_bank_round "))
            self.assertFalse(forbidden.exists())
            self.assertEqual(mid.read_bytes(), saved)
            self.assertIn("work", denied.stderr)
            self.assertNotIn("ownership imbalance", denied.stderr)
            exact = invoke(prefix + finish, ("--max-node-site-work", str(boundary)))
            self.success(exact)
            exact_restore = self.one(exact, "rs_part_bank_restore bank ", True)
            exact_round = self.one(exact, "rs_part_bank_round out ", True)
            self.assertEqual((int(exact_restore["work"]), int(exact_restore["max_work"])), (restore_work, boundary))
            self.assertEqual((int(exact_round["work"]), int(exact_round["max_work"])), (work, boundary))
            self.round_fields(exact_round, cold_before, after, report, True)
            self.assertEqual(mid.read_bytes(), saved)
            self.empty(baseline)
            self.empty(exact)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
