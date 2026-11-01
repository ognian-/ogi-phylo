#!/usr/bin/env python3
"""Current multi-locus search versus independently generated fresh controls."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_sampled_search_oracle as oracle

sampled, fixed = oracle.sampled, oracle.fixed
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(64 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(8 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "2")
CALL_MATRIX = {"two_round_search_fresh_public_controls_owned_reload_two_backends": 6,
               "one_round_one_draw": 1, "complete_initial_noeligible_owned_seed": 1,
               "existing_public_bank_and_generation_preserved": 1,
               "neutral_repeated_current_locus_is_allowed": 1,
               "runtime_round_band_destination_and_source_rejections": 5,
               "wrong_arity_before_submission_effects": 1}
EXPECTED_CLI_CALLS, CLI_CALLS = sum(CALL_MATRIX.values()), 0


def invoke(source="", flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=45)


def load(path, target="carrier"):
    return f'load(raw,"{path}");rs_fold_input({target},raw);drop(raw);'


def command(seed, rounds=2, draws=2, minimum=6, maximum=6, destination="out", source="carrier"):
    return f'rs_sampled_search({destination},{source},{seed},{rounds},{draws},{minimum},{maximum});'


class RsSampledSearchCli(unittest.TestCase):
    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="sampled-search-cli", cli_invocations=CLI_CALLS,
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

    def inventories(self, actual):
        return [tuple(row[key] for key in ("graphs", "folds", "has_part_bank")) for row in self.rows(actual, "objects ")]

    def empty(self, actual):
        row = self.rows(actual, "objects ")[-1]
        keys = ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes")
        self.assertEqual(tuple(row[key] for key in keys), ("0",) * len(keys), actual.stdout)

    def score(self, actual, name, value, domain):
        row = self.one(actual, f"rs_score {name} ")
        expected = dict(total=str(value[0]), ua=str(value[1]), classes=str(len(fixed.columns(domain)[1])),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])))
        self.assertEqual({key: row[key] for key in expected}, expected)

    def owned(self, actual, name, path, result):
        tree, domain = fixed.checkpoint(path)
        self.assertEqual((tree, domain), (result["current"], result["domain"]))
        value = fixed.score(tree, domain)
        self.assertEqual(value, fixed.score_fitch(tree, domain))
        self.assertEqual(value, result["checkpoint_value"])
        self.score(actual, name, value, domain)

    def vectors(self, result):
        self.assertEqual(result["seed_value"], fixed.score_fitch(result["source"], result["domain"]))
        for attempt in result["steps"]:
            if attempt["round"] is None:
                continue
            for tree, value in zip(attempt["round"]["displays"], attempt["round"]["values"]):
                self.assertEqual(value, fixed.score_fitch(tree, result["domain"]))
            for proposal in attempt["round"]["trace"]:
                self.assertEqual(fixed.score_fitch(proposal["tree"], result["domain"])[:2], (proposal["total"], proposal["ua"]))

    def search_fields(self, actual, name, result):
        top = self.one(actual, f"rs_sampled_search {name} ", True)
        domain = result["domain"]
        classes = len(fixed.columns(domain)[1])
        expected = dict(status="complete" if result["outcome"] == "no_eligible" else "incomplete",
                        outcome=result["outcome"], stop=result["stop"], scope="bounded_current_locus_search",
                        seed=str(result["initial_rng_state"]), initial_rng_state=str(result["initial_rng_state"]),
                        max_rounds=str(result["rounds_requested"]), draws_requested=str(result["draws_requested"]),
                        min_leaves=str(result["minimum"]), max_leaves=str(result["maximum"]),
                        rounds_attempted=str(result["rounds_attempted"]), rounds_completed=str(result["rounds_completed"]),
                        improvements=str(result["improvements"]), local_banks_retired=str(result["local_banks_retired"]),
                        committed_rng_state=str(result["committed_rng_state"]), attempted_rng_state=str(result["attempted_rng_state"]),
                        rng_draws_completed=str(result["rng_draws_completed"]), rng_draws_attempted=str(result["rng_draws_attempted"]),
                        seed_total=str(result["seed_value"][0]), seed_ua=str(result["seed_value"][1]), seed_verified="1",
                        total=str(result["checkpoint_value"][0]), ua=str(result["checkpoint_value"][1]), checkpoint_verified="1",
                        classes=str(classes), sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                        retained="1", published="1", checkpoint_is_initial=str(result["checkpoint_is_initial"]), cancelled="0",
                        # Public errc order in base.hpp: none0,resource_limit4.
                        stop_error_code="0" if result["outcome"] == "no_eligible" else "4")
        self.assertEqual({key: top[key] for key in expected}, expected)
        self.assertIn("handle", top)
        phases = ("seed_work", "selection_work", "binding_work", "preparation_work", "round_work", "control_work")
        self.assertEqual(int(top["work"]), sum(int(top[key]) for key in phases))
        self.assertGreater(int(top["seed_work"]), 0)
        self.assertLessEqual(int(top["work"]), int(top["max_work"]))
        self.assertTrue(0 < int(top["report_bytes"]) <= 256 * 1024)
        rows = self.rows(actual, f"rs_sampled_search_step {name} ", True)
        self.assertEqual(len(rows), len(result["steps"]))
        lines = actual.stdout.splitlines()
        top_position = next(i for i, line in enumerate(lines) if line.startswith(f"rs_sampled_search {name} "))
        self.assertTrue(all(i < top_position for i, line in enumerate(lines)
                            if line.startswith(f"rs_sampled_search_step {name} ")))
        for phase in ("selection_work", "binding_work", "preparation_work", "round_work"):
            self.assertEqual(int(top[phase]), sum(int(row[phase]) for row in rows))
        self.assertGreaterEqual(int(top["control_work"]), sum(int(row["control_work"]) for row in rows))
        proposal_rows = 0
        for index, (row, attempt) in enumerate(zip(rows, result["steps"])):
            selection, local = attempt["selection"], attempt["round"]
            locus = selection["selected"]
            before_value = fixed.score(attempt["before"], domain)
            expected_step = dict(index=str(index), status="complete" if local is not None else "no_eligible",
                                 scope="private_current_locus", published="0",
                                 initial_rng_state=str(attempt["initial_rng_state"]), final_rng_state=str(attempt["final_rng_state"]),
                                 rng_draws=str(attempt["rng_draws"]), locus_initial_rng_state=str(attempt["initial_rng_state"]),
                                 locus_final_rng_state=str(selection["final_rng_state"]), locus_rng_draws=str(selection["rng_draws"]),
                                 eligible_loci=str(len(selection["eligible"])), selected_locus_ordinal=str(selection["ordinal"]),
                                 selected_locus_form=str(locus["cut"] if locus else oracle.MAX64),
                                 part_leaves=str(locus["part_leaves"] if locus else 0),
                                 left_leaves=str(locus["child_leaves"][0] if locus else 0),
                                 right_leaves=str(locus["child_leaves"][1] if locus else 0),
                                 classes=str(classes), sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                                 locus_completed="1", locus_selected=str(int(locus is not None)),
                                 before_total=str(before_value[0]), before_ua=str(before_value[1]),
                                 completed=str(int(local is not None)), no_eligible_proposals="0", cancelled="0",
                                 budget_scope="private_attempt_before_bank_retirement")
            self.assertEqual({key: row[key] for key in expected_step}, expected_step)
            self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                             ("selection_work", "binding_work", "preparation_work", "round_work", "control_work")))
            self.assertGreater(int(row["locus_scan_work"]), 0)
            self.assertGreaterEqual(int(row["selection_work"]), sum(int(row[key]) for key in
                                    ("locus_scan_work", "locus_draw_work", "locus_select_work")))
            for prefix in ("preparation_controller", "preparation_query", "local_controller", "local_query", "local_output"):
                self.assertLessEqual(int(row[prefix + "_current_bytes"]), int(row[prefix + "_peak_bytes"]))
                self.assertLessEqual(int(row[prefix + "_peak_bytes"]), int(row[prefix + "_limit_bytes"]))
            if local is None:
                self.assertEqual(tuple(row[key] for key in ("bank_version", "donor_count", "derivations", "proposals_completed",
                                                            "proposals_retained", "duplicates", "binding_work", "preparation_work", "round_work")),
                                 ("0",) * 9)
                self.assertFalse(any(key.startswith("proposal0_") for key in row))
                continue
            expected_round = dict(total=str(local["total"]), ua=str(local["ua"]), bank_version=str(local["version"]),
                                  donor_count=str(len(local["donors"])), derivations=str(len(local["displays"])),
                                  selected_partition="0", selected_derivation=str(local["selected"]),
                                  proposals_completed=str(len(local["trace"])), proposals_retained=str(local["retained"]),
                                  duplicates=str(local["duplicates"]), adopted=str(local["adopted"]), context_rebuilt=str(local["adopted"]))
            self.assertEqual({key: row[key] for key in expected_round}, expected_round)
            self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(local["displays"]))
            for proposal_index, proposal in enumerate(local["trace"]):
                prefix = f"proposal{proposal_index}_"
                for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "retained"):
                    self.assertEqual(int(row[prefix + key]), proposal[key], key)
                # Every CURRENT locus starts a new empty family, including a
                # repeated locus. Previous donor certificates never carry over.
                self.assertEqual(tuple(row[prefix + key] for key in ("objective_reused", "objective_source", "family_stage_skipped")),
                                 ("0", str(oracle.MAX64), "0"))
                self.assertGreater(int(row[prefix + "fresh_score_work"]), 0)
                self.assertGreater(int(row[prefix + "family_stage_work"]), 0)
                proposal_rows += 1
        copied = int(top["trace_row_copy_bytes"])
        if proposal_rows:
            self.assertGreater(copied, 0)
            self.assertEqual(copied % proposal_rows, 0)
            self.assertLessEqual(copied, int(top["report_bytes"]))
        else:
            self.assertEqual(copied, 0)

    def public_control(self, row, attempt, domain):
        selection, local = attempt["selection"], attempt["round"]
        locus = selection["selected"]
        expected = dict(status="complete", topology_mode="partitioned", before_version="1",
                        bank_version=str(local["version"]), donor_count=str(len(local["donors"])),
                        partition_count="1", derivations=str(len(local["displays"])),
                        left_options=str(len(local["options"][0])), right_options=str(len(local["options"][1])),
                        classes=str(len(fixed.columns(domain)[1])), sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                        sampled_seed=str(attempt["initial_rng_state"]), sampled_final_rng_state=str(attempt["final_rng_state"]),
                        sampled_rng_draws=str(attempt["rng_draws"]), eligible_loci=str(len(selection["eligible"])),
                        selected_locus_ordinal=str(selection["ordinal"]), selected_locus_form=str(locus["cut"]),
                        selected_locus_leaves=str(locus["part_leaves"]), selected_left_leaves=str(locus["child_leaves"][0]),
                        selected_right_leaves=str(locus["child_leaves"][1]),
                        locus_initial_rng_state=str(attempt["initial_rng_state"]), locus_final_rng_state=str(selection["final_rng_state"]),
                        locus_rng_draws=str(selection["rng_draws"]), seed=str(selection["final_rng_state"]),
                        initial_rng_state=str(selection["final_rng_state"]), final_rng_state=str(local["final_rng_state"]),
                        rng_draws=str(local["rng_draws"]), round_seed_total=str(local["seed_total"]), round_seed_ua=str(local["seed_ua"]),
                        round_seed_verified="1", total=str(local["total"]), ua=str(local["ua"]),
                        verified_total=str(local["total"]), verified_ua=str(local["ua"]), selected_derivation=str(local["selected"]),
                        adopted=str(local["adopted"]), context_rebuilt=str(local["adopted"]), completed="1", published="1",
                        proposals_objective_reused="0", proposals_fresh_scored=str(len(local["trace"])), family_stages_skipped="0")
        self.assertEqual({key: row[key] for key in expected}, expected)
        for index, proposal in enumerate(local["trace"]):
            for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "retained"):
                self.assertEqual(int(row[f"proposal{index}_{key}"]), proposal[key], key)

    def test_two_round_search_fresh_public_controls_owned_reload_two_backends(self):
        seed, result = oracle.distinct_fixture()
        first, second = result["steps"]
        self.assertEqual(result["seed_value"][:2], (14, 0))
        self.assertTrue(first["round"]["adopted"])
        self.assertNotEqual(first["selection"]["selected"]["members"], second["selection"]["selected"]["members"])
        self.assertNotEqual(fixed.replace(result["source"], second["selection"]["selected"]["members"],
                                         "<independent-current-search-anchor>"), second["outside"])
        self.vectors(result)
        for backend in ("chain", "cdra"):
            with tempfile.TemporaryDirectory(prefix="ogi-search-current-") as temporary:
                root = Path(temporary)
                original, owned, first_owned, control_owned = (root / name for name in
                    ("source.pb", "owned.pb", "first-control.pb", "final-control.pb"))
                original.write_bytes(fixed.encode(result["source"], result["domain"]))
                search = (f'rs_sampled_search(out,carrier,{seed}+0,1+1,1+1,2*3,3+3);'
                          if backend == "chain" else command(seed))
                actual = invoke(load(original) + search + 'objects;rs_drop(carrier);objects;'
                                + f'rs_score(out);rs_checkpoint(out,"{owned}");rs_drop(out);objects;', ("--storage", backend))
                self.success(actual)
                self.search_fields(actual, "out", result)
                self.assertEqual(self.inventories(actual), [("0", "2", "0"), ("0", "1", "0"), ("0", "0", "0")])
                self.owned(actual, "out", owned, result)
                self.empty(actual)
                controls = invoke(load(original) + f'rs_sampled_round(first,bank,carrier,{seed},2,6,6);'
                                  + f'rs_part_bank_retire(bank);rs_checkpoint(first,"{first_owned}");rs_drop(carrier);'
                                  + f'rs_sampled_round(second,bank,first,{first["final_rng_state"]},2,6,6);'
                                  + 'rs_part_bank_retire(bank);rs_drop(first);'
                                  + f'rs_score(second);rs_checkpoint(second,"{control_owned}");rs_drop(second);objects;', ("--storage", backend))
                self.success(controls)
                self.public_control(self.one(controls, "rs_sampled_round first ", True), first, result["domain"])
                self.public_control(self.one(controls, "rs_sampled_round second ", True), second, result["domain"])
                self.assertEqual(fixed.checkpoint(first_owned), (first["after"], result["domain"]))
                self.owned(controls, "second", control_owned, result)
                self.assertEqual(fixed.checkpoint(owned), fixed.checkpoint(control_owned))
                self.empty(controls)
                reloaded = invoke(f'load(raw,"{owned}");rs_score(raw);rs_fold_input(reloaded,raw);drop(raw);'
                                  + 'rs_score(reloaded);rs_drop(reloaded);objects;', ("--storage", backend))
                self.success(reloaded)
                self.score(reloaded, "raw", result["checkpoint_value"], result["domain"])
                self.owned(reloaded, "reloaded", owned, result)
                self.empty(reloaded)

    def test_one_round_one_draw(self):
        seed, _ = oracle.distinct_fixture()
        result = oracle.model(oracle.tree(), oracle.data(), seed, 1, draws=1)
        self.assertEqual(len(result["steps"][0]["round"]["displays"]), 2)
        with tempfile.TemporaryDirectory(prefix="ogi-search-one-") as temporary:
            root = Path(temporary)
            original, owned = root / "source.pb", root / "owned.pb"
            original.write_bytes(fixed.encode(result["source"], result["domain"]))
            actual = invoke(load(original) + command(seed, rounds=1, draws=1) + 'rs_drop(carrier);'
                            + f'rs_score(out);rs_checkpoint(out,"{owned}");rs_drop(out);objects;')
            self.success(actual)
            self.search_fields(actual, "out", result)
            self.owned(actual, "out", owned, result)
            self.empty(actual)

    def test_complete_initial_noeligible_owned_seed(self):
        result = oracle.model(oracle.tree(), oracle.data(), 0, 2, minimum=18, maximum=18)
        self.assertEqual((result["outcome"], result["rounds_completed"], result["committed_rng_state"]), ("no_eligible", 0, 0))
        with tempfile.TemporaryDirectory(prefix="ogi-search-empty-") as temporary:
            root = Path(temporary)
            original, owned = root / "source.pb", root / "owned.pb"
            original.write_bytes(fixed.encode(result["source"], result["domain"]))
            actual = invoke(load(original) + command(0, minimum=18, maximum=18)
                            + 'rs_share(alias,out);rs_union(composed,out,alias);rs_drop(carrier);rs_drop(out);rs_drop(alias);objects;'
                            + f'rs_score(composed);rs_checkpoint(composed,"{owned}");rs_drop(composed);objects;')
            self.success(actual)
            self.search_fields(actual, "out", result)
            self.assertEqual(self.inventories(actual), [("0", "1", "0"), ("0", "0", "0")])
            union = self.one(actual, "rs_union composed ")
            self.assertEqual(tuple(union[key] for key in ("shared_fast_path", "output_limit_bytes", "query_limit_bytes")), ("1", "0", "0"))
            self.owned(actual, "composed", owned, result)
            self.empty(actual)

    def test_existing_public_bank_and_generation_preserved(self):
        seed, result = oracle.distinct_fixture()
        with tempfile.TemporaryDirectory(prefix="ogi-search-held-bank-") as temporary:
            root = Path(temporary)
            original, old, after, owned = (root / name for name in ("source.pb", "before.bank", "after.bank", "owned.pb"))
            original.write_bytes(fixed.encode(result["source"], result["domain"]))
            actual = invoke(load(original) + f'rs_part_bank_begin(held,carrier,clade("{sampled.name(0)}",6),partitioned);'
                            + f'rs_part_bank_stats(held);rs_part_bank_checkpoint(held,"{old}");'
                            + command(seed) + f'rs_part_bank_stats(held);rs_part_bank_checkpoint(held,"{after}");objects;'
                            + 'rs_part_bank_retire(held);rs_drop(carrier);'
                            + f'rs_score(out);rs_checkpoint(out,"{owned}");rs_drop(out);objects;')
            self.success(actual)
            self.search_fields(actual, "out", result)
            stats = self.rows(actual, "rs_part_bank_stats held ")
            self.assertEqual(len(stats), 2)
            for key in ("bank_generation", "bank_version", "donor_count", "anchor_cut", "part_leaves", "derivations",
                        "seed_total", "seed_ua", "cursor_available", "next_rng_state", "lineage_rounds"):
                self.assertEqual(stats[0][key], stats[1][key], key)
            self.assertEqual(old.read_bytes(), after.read_bytes())
            self.assertEqual(self.inventories(actual), [("0", "2", "1"), ("0", "0", "0")])
            self.owned(actual, "out", owned, result)
            self.empty(actual)

    def test_neutral_repeated_current_locus_is_allowed(self):
        seed, result = oracle.repeated_neutral_fixture()
        self.vectors(result)
        with tempfile.TemporaryDirectory(prefix="ogi-search-repeat-") as temporary:
            root = Path(temporary)
            original, owned = root / "source.pb", root / "owned.pb"
            original.write_bytes(fixed.encode(result["source"], result["domain"]))
            actual = invoke(load(original) + command(seed) + 'rs_drop(carrier);'
                            + f'rs_score(out);rs_checkpoint(out,"{owned}");rs_drop(out);objects;', ("--storage", "cdra"))
            self.success(actual)
            self.search_fields(actual, "out", result)
            self.owned(actual, "out", owned, result)
            self.empty(actual)

    def test_runtime_round_band_destination_and_source_rejections(self):
        with tempfile.TemporaryDirectory(prefix="ogi-search-invalid-") as temporary:
            original = Path(temporary) / "source.pb"
            original.write_bytes(fixed.encode(oracle.tree(), oracle.data()))
            tails = (command(0, rounds=0), command(0, rounds=9), command(0, minimum=0),
                     command(0, destination="carrier"), 'rs_drop(carrier);' + command(0))
            for tail in tails:
                actual = invoke(load(original) + tail)
                self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                self.assertFalse(self.rows(actual, "rs_sampled_search "))
                self.assertNotIn("ownership imbalance", actual.stderr)

    def test_wrong_arity_before_submission_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-search-arity-") as temporary:
            path = Path(temporary) / "invalid.l3"
            path.write_text("help;rs_sampled_search(out,carrier,0,2,2,6);", encoding="ascii")
            actual = invoke(flags=("--script", str(path), "--script-mode", "submission"))
            self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
            self.assertIn("committed_commands=0;", actual.stderr)
            self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
