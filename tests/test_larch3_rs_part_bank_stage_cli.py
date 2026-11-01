#!/usr/bin/env python3
"""Certified whole hits skip only idempotent family staging."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_stage_oracle as oracle

objective, continuation, sampled, fixed = oracle.objective, oracle.continuation, oracle.sampled, oracle.fixed
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(64 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(8 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "2")
CALL_MATRIX = {"grow_hit_and_hit_right_growth_warm_cold_two_modes_backends": 8,
               "continued_all_hit_zero_stage_warm_cold_two_modes_backends": 4,
               "strict_changed_opposite_misses_two_backends": 2,
               "manual_publicly_scored_whole_stays_cold": 1,
               "manual_later_partition_offset_shifts_after_right_growth": 1}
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
    return (tuple(tuple(item[key] for key in keys) for item in report["trace"]), report["displays"], report["values"],
            report["selected"], report["carrier"], report["donors"], report["final_rng_state"], report["rng_draws"])


class RsPartBankStageCli(unittest.TestCase):
    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="part-bank-stage-cli", cli_invocations=CLI_CALLS,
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
                        donor_count=str(len(after["donors"])), partition_count=str(len(report.get("partition_rows", (None,)))),
                        left_options=str(len(report["options"][0])), right_options=str(len(report["options"][1])),
                        derivations=str(len(report["displays"])), classes=str(len(fixed.columns(domain)[1])),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                        seed=str(report["initial_rng_state"]), initial_rng_state=str(report["initial_rng_state"]),
                        final_rng_state=str(report["final_rng_state"]), rng_draws=str(report["rng_draws"]),
                        round_seed_total=str(report["seed_total"]), round_seed_ua=str(report["seed_ua"]), round_seed_verified="1",
                        total=str(report["total"]), ua=str(report["ua"]), verified_total=str(report["total"]), verified_ua=str(report["ua"]),
                        selected_derivation=str(report["selected"]), bnb="1", scoped_optimal="1",
                        proposals_completed=str(len(report["trace"])), proposals_retained=str(report["retained"]),
                        duplicates=str(report["duplicates"]), adopted=str(report["adopted"]), context_rebuilt=str(report["adopted"]),
                        completed="1", published="1", query_current_bytes="0", cursor_available="1",
                        next_rng_state=str(after["next_rng_state"]), lineage_rounds=str(after["lineage_rounds"]),
                        proposals_objective_reused=str(report["proposals_objective_reused"]),
                        proposals_fresh_scored=str(report["proposals_fresh_scored"]),
                        family_stages_skipped=str(report["family_stages_skipped"]))
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(report["displays"]))
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                         ("seed_work", "proposal_work", "enrichment_work", "probe_work", "rebase_work", "final_work", "control_work")))
        self.assertGreater(int(row["seed_work"]), 0)
        self.assertGreater(int(row["final_work"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        matches = fresh_scores = stages = proposal_work = 0
        for index, proposal in enumerate(report["trace"]):
            prefix = f"proposal{index}_"
            for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "retained",
                        "objective_reused", "objective_source", "family_stage_skipped"):
                self.assertEqual(int(row[prefix + key]), proposal[key], key)
            match, fresh = int(row[prefix + "objective_match_work"]), int(row[prefix + "fresh_score_work"])
            stage = int(row[prefix + "family_stage_work"])
            self.assertGreater(match, 0)
            self.assertEqual(proposal["family_stage_skipped"], proposal["objective_reused"])
            if proposal["family_stage_skipped"]:
                self.assertEqual((stage, fresh, proposal["retained"]), (0, 0, 0))
            else:
                self.assertGreater(stage, 0)  # also for a fresh part duplicate
                self.assertGreater(fresh, 0)
                self.assertEqual(proposal["objective_source"], objective.MAX64)
            self.assertLessEqual(match + fresh, int(row[prefix + "work"]))
            matches += match
            fresh_scores += fresh
            stages += stage
            proposal_work += int(row[prefix + "work"])
        self.assertEqual(int(row["proposal_objective_match_work"]), matches)
        self.assertEqual(int(row["proposal_fresh_score_work"]), fresh_scores)
        self.assertEqual(int(row["enrichment_work"]), stages)
        self.assertLessEqual(proposal_work, int(row["proposal_work"]))
        self.assertEqual(int(row["family_stages_skipped"]), int(row["proposals_objective_reused"]))

    def vectors(self, report, domain):
        for tree, value in zip(report["displays"], report["values"]):
            self.assertEqual(fixed.score_fitch(tree, domain), value)
        for proposal in report["trace"]:
            self.assertEqual(fixed.score_fitch(proposal["tree"], domain)[:2], (proposal["total"], proposal["ua"]))

    def saved(self, path, state):
        decoded, declared = continuation.decode(path.read_bytes()), oracle.declaration(state)
        self.assertEqual((decoded["version"], decoded["mode"]), (3, state["mode"]))
        self.assertEqual(decoded["cursor"], (state["next_rng_state"], state["lineage_rounds"]))
        self.assertEqual(decoded["header"][2:4], (len(state["donors"]) + 1, len(state["donors"])))
        self.assertEqual(decoded["normalizations"], state["normalizations"])
        self.assertEqual(decoded["rows"], declared["rows"])
        self.assertEqual(decoded["total"], len(declared["displays"]))
        self.assertEqual(decoded["frames"], tuple((tree, state["domain"]) for tree in (state["carrier"], *state["donors"])))
        children = fixed.find(state["carrier"], state["anchor"])
        self.assertEqual(decoded["groups"], tuple(tuple(sorted(group)) for group in
                         (state["anchor"], *(fixed.members(child) for child in children))))
        actual_trees = tuple(frame[0] for frame in decoded["frames"])
        # The complete CURRENT ordered enumeration is reconstructed from every
        # actual retained source. No flattened-prefix assumption is made.
        actual_displays = (oracle.partitioned_family(actual_trees[0], actual_trees[1:], state["anchor"])["displays"]
                           if state.get("manual_partition") else fixed.family(actual_trees[0], actual_trees[1:], state["anchor"])[1])
        self.assertEqual(actual_displays, declared["displays"])
        self.assertEqual(decoded["header"][10:], (len(state["domain"][2]), len(state["domain"][0]),
                         len(fixed.columns(state["domain"])[1]), len(declared["options"][0]), len(declared["options"][1]),
                         *fixed.score(state["carrier"], state["domain"])[:2]))
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])

    def owned(self, actual, name, path, state):
        tree, domain = fixed.checkpoint(path)
        self.assertEqual((tree, domain), (state["carrier"], state["domain"]))
        value = fixed.score(tree, domain)
        self.assertEqual(value, fixed.score_fitch(tree, domain))
        row = self.one(actual, f"rs_score {name} ")
        self.assertEqual((int(row["total"]), int(row["ua"])), value[:2])

    def off(self, actual, state, name="off"):
        declared = oracle.declaration(state)
        selected = declared["selected"]
        row = self.one(actual, f"rs_part_bank_joint {name} ")
        expected = dict(total=str(declared["values"][selected][0]), ua=str(declared["values"][selected][1]),
                        selected_derivation=str(selected), derivations=str(len(declared["displays"])),
                        bnb="0", candidates_scored=str(len(declared["displays"])), covered_derivations="0", bounds="0")
        self.assertEqual({key: row[key] for key in expected}, expected)

    def test_grow_hit_and_hit_right_growth_warm_cold_two_modes_backends(self):
        for direction in ("grow_hit", "hit_right_growth"):
            for mode, backend in ((0, "chain"), (1, "cdra")):
                before, seed, first, first_report, warm, warm_report = oracle.direction_fixture(direction, mode)
                cold_before = objective.restore(first)
                cold, cold_report, _ = oracle.run(cold_before)
                self.assertEqual(science(warm_report), science(cold_report))
                self.assertEqual(cold_report["family_stages_skipped"], 0)
                self.vectors(first_report, before["domain"])
                self.vectors(warm_report, before["domain"])
                skipped = tuple(item["family_stage_skipped"] for item in warm_report["trace"])
                self.assertEqual(skipped, (0, 1) if direction == "grow_hit" else (1, 0))
                if direction == "grow_hit":
                    self.assertEqual(warm_report["stage_domains"][0][1], warm_report["stage_domains"][1][0])
                    self.assertEqual(warm_report["stage_domains"][1][0], warm_report["stage_domains"][1][1])
                else:
                    old, new = warm_report["before_displays"], warm_report["displays"]
                    self.assertEqual((len(old), len(new)), (4, 6))
                    self.assertEqual(new[:2], old[:2])
                    self.assertEqual(new[3:5], old[2:])
                    self.assertNotIn(new[2], old)
                    self.assertEqual(tuple(new.index(tree) for tree in old), (0, 1, 3, 4))
                    self.assertEqual(warm_report["values"][3], fixed.score(old[2], before["domain"]))
                with tempfile.TemporaryDirectory(prefix="ogi-stage-direction-") as temporary:
                    root = Path(temporary)
                    original, mid, warm_bank, cold_bank, warm_owned, cold_owned, off_owned = (
                        root / name for name in ("source.pb", "mid.bank", "warm.bank", "cold.bank", "warm.pb", "cold.pb", "off.pb"))
                    original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
                    resident = invoke(begin(original, before) + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);rs_drop(carrier);'
                                      + f'rs_part_bank_checkpoint(bank,"{mid}",continuation);rs_part_bank_round(warm,bank,2);'
                                      + f'rs_part_bank_checkpoint(bank,"{warm_bank}",continuation);rs_part_bank_joint(off,bank);rs_part_bank_retire(bank);'
                                      + f'rs_score(warm);rs_checkpoint(warm,"{warm_owned}");rs_drop(warm);'
                                      + f'rs_score(off);rs_checkpoint(off,"{off_owned}");rs_drop(off);objects;', ("--storage", backend))
                    self.success(resident)
                    self.round_fields(self.one(resident, "rs_part_bank_round first ", True), before, first, first_report, False)
                    self.round_fields(self.one(resident, "rs_part_bank_round warm ", True), first, warm, warm_report, True)
                    self.saved(mid, first)
                    self.saved(warm_bank, warm)
                    self.off(resident, warm)
                    self.owned(resident, "warm", warm_owned, warm)
                    self.owned(resident, "off", off_owned, warm)
                    self.empty(resident)
                    restored = invoke(f'rs_part_bank_restore(bank,"{mid}");rs_part_bank_round(cold,bank,2);'
                                      + f'rs_part_bank_checkpoint(bank,"{cold_bank}",continuation);rs_part_bank_joint(off,bank);rs_drop(off);rs_part_bank_retire(bank);'
                                      + f'rs_score(cold);rs_checkpoint(cold,"{cold_owned}");rs_drop(cold);objects;', ("--storage", backend))
                    self.success(restored)
                    self.round_fields(self.one(restored, "rs_part_bank_round cold ", True), cold_before, cold, cold_report, True)
                    self.saved(cold_bank, cold)
                    self.off(restored, cold)
                    self.assertEqual(warm_bank.read_bytes(), cold_bank.read_bytes())
                    self.owned(restored, "cold", cold_owned, cold)
                    self.assertEqual(fixed.checkpoint(warm_owned), fixed.checkpoint(cold_owned))
                    self.empty(restored)

    def test_continued_all_hit_zero_stage_warm_cold_two_modes_backends(self):
        for mode, backend in ((0, "chain"), (1, "cdra")):
            before, seed, first, first_report, warm, warm_report = oracle.all_hit_fixture(mode)
            cold_before = objective.restore(first)
            cold, cold_report, _ = oracle.run(cold_before)
            self.assertEqual(science(warm_report), science(cold_report))
            self.assertEqual((warm_report["family_stages_skipped"], warm_report["retained"], warm_report["duplicates"]), (2, 0, 2))
            self.assertEqual((warm["donors"], warm["carrier"]), (first["donors"], first["carrier"]))
            self.assertEqual(warm["lineage_rounds"], first["lineage_rounds"] + 1)
            with tempfile.TemporaryDirectory(prefix="ogi-stage-all-hit-") as temporary:
                root = Path(temporary)
                original, mid, warm_bank, cold_bank = (root / name for name in ("source.pb", "mid.bank", "warm.bank", "cold.bank"))
                original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
                resident = invoke(begin(original, before) + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);rs_drop(carrier);'
                                  + f'rs_part_bank_checkpoint(bank,"{mid}",continuation);rs_part_bank_round(warm,bank,2);'
                                  + f'rs_part_bank_checkpoint(bank,"{warm_bank}",continuation);rs_part_bank_retire(bank);rs_score(warm);rs_drop(warm);objects;', ("--storage", backend))
                self.success(resident)
                self.round_fields(self.one(resident, "rs_part_bank_round first ", True), before, first, first_report, False)
                row = self.one(resident, "rs_part_bank_round warm ", True)
                self.round_fields(row, first, warm, warm_report, True)
                self.assertEqual(row["enrichment_work"], "0")
                self.saved(mid, first)
                self.saved(warm_bank, warm)
                self.empty(resident)
                restored = invoke(f'rs_part_bank_restore(bank,"{mid}");rs_part_bank_round(cold,bank,2);'
                                  + f'rs_part_bank_checkpoint(bank,"{cold_bank}",continuation);rs_part_bank_retire(bank);rs_score(cold);rs_drop(cold);objects;', ("--storage", backend))
                self.success(restored)
                cold_row = self.one(restored, "rs_part_bank_round cold ", True)
                self.round_fields(cold_row, cold_before, cold, cold_report, True)
                self.assertGreater(int(cold_row["enrichment_work"]), 0)
                self.saved(cold_bank, cold)
                self.assertEqual(warm_bank.read_bytes(), cold_bank.read_bytes())
                self.empty(restored)

    def test_strict_changed_opposite_misses_two_backends(self):
        before, first, first_report, second, second_report, third, third_report = oracle.opposite_fixture()
        for report in (second_report, third_report):
            self.assertEqual((report["trace"][0]["family_stage_skipped"], report["trace"][0]["retained"]), (0, 0))
            self.vectors(report, before["domain"])
        for backend in ("chain", "cdra"):
            with tempfile.TemporaryDirectory(prefix="ogi-stage-opposite-") as temporary:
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

    def test_manual_publicly_scored_whole_stays_cold(self):
        before, seed, _, first_report, _, _ = objective.duplicate_fixture()
        donor = first_report["trace"][0]["tree"]
        manual, changed = objective.manual_add(before, donor)
        self.assertTrue(changed)
        first, report, _ = oracle.run(manual, seed=seed)
        second, second_report, _ = oracle.run(first, seed=seed)
        self.assertEqual((report["family_stages_skipped"], second_report["family_stages_skipped"]), (0, 0))
        with tempfile.TemporaryDirectory(prefix="ogi-stage-manual-") as temporary:
            root = Path(temporary)
            original, external, owned = root / "source.pb", root / "donor.pb", root / "owned.pb"
            original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
            external.write_bytes(fixed.encode(donor, before["domain"]))
            actual = invoke(begin(original, before) + load(external, "donor")
                            + 'rs_score(donor);rs_part_bank_add(bank,donor);rs_drop(donor);rs_drop(carrier);'
                            + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);'
                            + f'rs_part_bank_round(second,bank,{seed},2);rs_part_bank_retire(bank);'
                            + f'rs_score(second);rs_checkpoint(second,"{owned}");rs_drop(second);objects;')
            self.success(actual)
            self.round_fields(self.one(actual, "rs_part_bank_round first ", True), manual, first, report, False)
            self.round_fields(self.one(actual, "rs_part_bank_round second ", True), first, second, second_report, False)
            self.owned(actual, "second", owned, second)
            self.empty(actual)

    def test_manual_later_partition_offset_shifts_after_right_growth(self):
        before, seed, first, first_report, manual, full_before, after, report = oracle.offset_fixture()
        old, new = oracle.declaration(full_before), oracle.declaration(after)
        self.assertEqual(old["rows"], ((3, 3, 2, 2, 0, 4), (2, 4, 1, 1, 4, 1)))
        self.assertEqual(new["rows"], ((3, 3, 2, 3, 0, 6), (2, 4, 1, 1, 6, 1)))
        self.assertEqual(tuple(new["displays"].index(tree) for tree in old["displays"]), (0, 1, 3, 4, 6))
        self.assertEqual(after["donors"][:3], (*first["donors"], manual))
        self.assertIsNone(full_before["certificates"][2])
        self.assertEqual(tuple(row["family_stage_skipped"] for row in report["trace"]), (1, 0))
        self.vectors(report, before["domain"])
        with tempfile.TemporaryDirectory(prefix="ogi-stage-offset-") as temporary:
            root = Path(temporary)
            original, donor, mid, grown, owned, off_owned = (root / name for name in
                ("source.pb", "p1.pb", "mid.bank", "grown.bank", "owned.pb", "off.pb"))
            original.write_bytes(fixed.encode(before["carrier"], before["domain"]))
            donor.write_bytes(fixed.encode(manual, before["domain"]))
            actual = invoke(begin(original, before) + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);'
                            + load(donor, "p1") + 'rs_part_bank_add(bank,p1);rs_drop(p1);rs_drop(carrier);'
                            + f'rs_part_bank_checkpoint(bank,"{mid}",continuation);rs_part_bank_round(out,bank,2);'
                            + f'rs_part_bank_checkpoint(bank,"{grown}",continuation);rs_part_bank_joint(off,bank);rs_part_bank_retire(bank);'
                            + f'rs_score(out);rs_checkpoint(out,"{owned}");rs_drop(out);'
                            + f'rs_score(off);rs_checkpoint(off,"{off_owned}");rs_drop(off);objects;')
            self.success(actual)
            self.round_fields(self.one(actual, "rs_part_bank_round first ", True), before, first, first_report, False)
            added = self.one(actual, "rs_part_bank_add bank ")
            self.assertEqual(tuple(added[key] for key in ("partition_count", "derivations", "donor_count", "bank_version")),
                             ("2", "5", "3", "4"))
            self.round_fields(self.one(actual, "rs_part_bank_round out ", True), full_before, after, report, True)
            self.saved(mid, full_before)
            self.saved(grown, after)
            self.off(actual, after)
            self.owned(actual, "out", owned, after)
            self.owned(actual, "off", off_owned, after)
            self.empty(actual)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
