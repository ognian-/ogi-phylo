#!/usr/bin/env python3
"""Private logical seed authority is distinct from a newly executed whole."""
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
CALL_MATRIX = {"shared_strict_two_round_private_search": 1,
               "public_sampled_explicit_and_continued_rounds_stay_fresh": 1,
               "saved_reload_public_control_then_new_search_fresh_initial": 1,
               "lexical_source_two_round_private_search": 1,
               "neutral_eight_physical_owned_checkpoints": 1,
               "initial_noeligible_share_union_checkpoint": 1,
               "public_score_then_new_search_with_nonzero_logical_UA": 1,
               "eligible_zero_and_full_unsigned_seed": 2}
EXPECTED_CLI_CALLS, CLI_CALLS, PACKET_BYTES = sum(CALL_MATRIX.values()), 0, None


def invoke(source="", flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=45)


def load(path, target="carrier", lexical=False):
    fold = "rs_fold" if lexical else "rs_fold_input"
    return f'load(raw,"{path}");{fold}({target},raw);drop(raw);'


def search_command(seed, rounds=2, draws=2, minimum=6, maximum=6):
    return f'rs_sampled_search(out,carrier,{seed},{rounds},{draws},{minimum},{maximum});'


class RsSampledSeedAuthorityCli(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # The independent bounded literal fixture is chosen BEFORE the first
        # native invocation; no native row chooses its seed or expected tree.
        cls.seed, cls.model = oracle.distinct_fixture()
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-seed-authority-")
        cls.root = Path(cls.temporary.name)
        cls.original, cls.saved = cls.root / "source.pb", cls.root / "search.pb"
        cls.original.write_bytes(fixed.encode(cls.model["source"], cls.model["domain"]))
        cls.strict = invoke(load(cls.original) + search_command(cls.seed) + 'rs_drop(carrier);'
                            + f'rs_score(out);rs_checkpoint(out,"{cls.saved}");rs_drop(out);objects;')
        if (cls.strict.returncode, cls.strict.stderr) != (0, ""):
            print(json.dumps(dict(case="seed-authority-setup-failure", cli_invocations=CLI_CALLS,
                                  expected_cli_invocations=EXPECTED_CLI_CALLS), sort_keys=True))
            raise AssertionError(cls.strict.stdout + cls.strict.stderr)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="sampled-seed-authority-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX), sort_keys=True))
        cls.temporary.cleanup()
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def rows(self, actual, prefix, unique=False):
        rows = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                entries = [word.split("=", 1) for word in line.split() if "=" in word]
                if unique:
                    self.assertEqual(len(entries), len({key for key, _ in entries}), line)
                rows.append(dict(entries))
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

    def score(self, actual, name, tree, domain):
        value = fixed.score(tree, domain)
        self.assertEqual(value, fixed.score_fitch(tree, domain))
        row = self.one(actual, f"rs_score {name} ")
        expected = dict(total=str(value[0]), ua=str(value[1]), classes=str(len(fixed.columns(domain)[1])),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])))
        self.assertEqual({key: row[key] for key in expected}, expected)

    def owned(self, actual, name, path, model):
        self.assertEqual(fixed.checkpoint(path), (model["current"], model["domain"]))
        self.score(actual, name, model["current"], model["domain"])

    def proposals(self, row, local):
        self.assertEqual(int(row["proposals_completed"]), len(local["trace"]))
        for index, proposal in enumerate(local["trace"]):
            for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "retained"):
                self.assertEqual(int(row[f"proposal{index}_{key}"]), proposal[key], key)

    def search(self, actual, model):
        global PACKET_BYTES
        top = self.one(actual, "rs_sampled_search out ", True)
        domain = model["domain"]
        expected = dict(outcome=model["outcome"], stop=model["stop"], seed=str(model["initial_rng_state"]),
                        rounds_attempted=str(model["rounds_attempted"]), rounds_completed=str(model["rounds_completed"]),
                        improvements=str(model["improvements"]), local_banks_retired=str(model["local_banks_retired"]),
                        committed_rng_state=str(model["committed_rng_state"]), attempted_rng_state=str(model["attempted_rng_state"]),
                        rng_draws_completed=str(model["rng_draws_completed"]), rng_draws_attempted=str(model["rng_draws_attempted"]),
                        seed_total=str(model["seed_value"][0]), seed_ua=str(model["seed_value"][1]), seed_verified="1",
                        total=str(model["checkpoint_value"][0]), ua=str(model["checkpoint_value"][1]), checkpoint_verified="1",
                        checkpoint_is_initial=str(model["checkpoint_is_initial"]), retained="1", published="1", cancelled="0",
                        seed_reuses=str(model["rounds_completed"]), classes=str(len(fixed.columns(domain)[1])),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])))
        self.assertEqual({key: top[key] for key in expected}, expected)
        self.assertGreater(int(top["seed_work"]), 0)  # every NEW search starts fresh
        self.assertEqual(int(top["work"]), sum(int(top[key]) for key in
                         ("seed_work", "selection_work", "binding_work", "preparation_work", "round_work", "control_work")))
        self.assertLessEqual(int(top["work"]), int(top["max_work"]))
        handoffs = 1 + model["rounds_completed"]
        copied = int(top["seed_witness_copy_bytes"])
        self.assertGreater(copied, 0)
        self.assertEqual(copied % handoffs, 0)
        if PACKET_BYTES is None:
            PACKET_BYTES = copied // handoffs
        self.assertEqual(copied, PACKET_BYTES * handoffs)
        rows = self.rows(actual, "rs_sampled_search_step out ", True)
        self.assertEqual(len(rows), len(model["steps"]))
        for index, (row, attempt) in enumerate(zip(rows, model["steps"])):
            selection, local = attempt["selection"], attempt["round"]
            expected_step = dict(index=str(index), scope="private_current_locus", published="0",
                                 eligible_loci=str(len(selection["eligible"])), selected_locus_ordinal=str(selection["ordinal"]),
                                 selected_locus_form=str(selection["selected"]["cut"] if selection["selected"] else oracle.MAX64),
                                 initial_rng_state=str(attempt["initial_rng_state"]), final_rng_state=str(attempt["final_rng_state"]),
                                 rng_draws=str(attempt["rng_draws"]), locus_final_rng_state=str(selection["final_rng_state"]),
                                 locus_rng_draws=str(selection["rng_draws"]))
            self.assertEqual({key: row[key] for key in expected_step}, expected_step)
            self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                             ("selection_work", "binding_work", "preparation_work", "round_work", "control_work")))
            if local is None:
                self.assertEqual(tuple(row[key] for key in ("status", "completed", "round_seed_verified", "round_seed_fresh_verified",
                                                            "round_seed_work", "round_seed_validation_work")),
                                 ("no_eligible", "0", "0", "0", "0", "0"))
                continue
            expected_seed = dict(status="complete", completed="1", round_seed_total=str(local["seed_total"]),
                                 round_seed_ua=str(local["seed_ua"]), round_seed_verified="1", round_seed_fresh_verified="0",
                                 round_seed_work="0", round_seed_authority="search_initial" if index == 0 else "search_previous_final",
                                 before_total=str(local["seed_total"]), before_ua=str(local["seed_ua"]),
                                 total=str(local["total"]), ua=str(local["ua"]), selected_derivation=str(local["selected"]),
                                 derivations=str(len(local["displays"])), donor_count=str(len(local["donors"])),
                                 bank_version=str(local["version"]), adopted=str(local["adopted"]), context_rebuilt=str(local["adopted"]))
            self.assertEqual({key: row[key] for key in expected_seed}, expected_seed)
            self.assertGreater(int(row["round_seed_validation_work"]), 0)
            # The inner validation is already within compact round_work;
            # it is not a seventh outer phase or another executed score.
            self.assertLessEqual(int(row["round_seed_validation_work"]), int(row["round_work"]))
            self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(local["displays"]))
            self.proposals(row, local)
            for tree, value in zip(local["displays"], local["values"]):
                self.assertEqual(value, fixed.score_fitch(tree, domain))
        return top

    def fresh_round(self, row, local, *, continued=False, lineage=1):
        expected = dict(round_seed_authority="fresh", round_seed_verified="1", round_seed_fresh_verified="1",
                        round_seed_total=str(local["seed_total"]), round_seed_ua=str(local["seed_ua"]), seed_validation_work="0",
                        continued=str(int(continued)), total=str(local["total"]), ua=str(local["ua"]),
                        verified_total=str(local["total"]), verified_ua=str(local["ua"]),
                        initial_rng_state=str(local["initial_rng_state"]), final_rng_state=str(local["final_rng_state"]),
                        rng_draws=str(local["rng_draws"]), selected_derivation=str(local["selected"]),
                        derivations=str(len(local["displays"])), bank_version=str(local["version"]), donor_count=str(len(local["donors"])),
                        next_rng_state=str(local["final_rng_state"]), lineage_rounds=str(lineage), completed="1", published="1")
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertGreater(int(row["seed_work"]), 0)
        self.assertGreater(int(row["final_work"]), 0)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                         ("seed_work", "proposal_work", "enrichment_work", "probe_work", "rebase_work", "final_work", "control_work")))
        self.proposals(row, local)

    def test_strict_private_two_rounds(self):
        self.assertTrue(self.model["steps"][0]["round"]["adopted"])
        self.assertNotEqual(self.model["steps"][0]["selection"]["selected"]["members"],
                            self.model["steps"][1]["selection"]["selected"]["members"])
        self.search(self.strict, self.model)
        self.owned(self.strict, "out", self.saved, self.model)
        self.empty(self.strict)

    def test_public_sampled_explicit_and_continued_rounds_stay_fresh(self):
        first, second = self.model["steps"]
        anchor = second["selection"]["selected"]["members"]
        local = second["round"]
        explicit = fixed.round_model(local["carrier"], local["donors"], 0, 2, self.model["domain"], anchor=anchor)
        continued = fixed.round_model(explicit["carrier"], explicit["donors"], explicit["final_rng_state"], 2,
                                       self.model["domain"], anchor=anchor)
        path = self.root / "public-control.pb"
        actual = invoke(load(self.original) + f'rs_sampled_round(first,bank,carrier,{self.seed},2,6,6);'
                        + 'rs_part_bank_retire(bank);rs_drop(carrier);'
                        + f'rs_sampled_round(second,bank,first,{first["final_rng_state"]},2,6,6);rs_drop(first);'
                        + f'rs_score(second);rs_checkpoint(second,"{path}");rs_drop(second);'
                        + 'rs_part_bank_round(explicit,bank,0,2);rs_drop(explicit);'
                        + 'rs_part_bank_round(continued,bank,2);rs_drop(continued);rs_part_bank_retire(bank);objects;')
        self.success(actual)
        self.fresh_round(self.one(actual, "rs_sampled_round first ", True), first["round"])
        self.fresh_round(self.one(actual, "rs_sampled_round second ", True), second["round"])
        self.fresh_round(self.one(actual, "rs_part_bank_round explicit ", True), explicit)
        self.fresh_round(self.one(actual, "rs_part_bank_round continued ", True), continued, continued=True, lineage=2)
        self.owned(actual, "second", path, self.model)
        self.empty(actual)

    def test_saved_reload_public_control_then_new_search_fresh_initial(self):
        follow = oracle.model(self.model["current"], self.model["domain"], 0, 1)
        control = follow["steps"][0]["round"]
        path = self.root / "restarted.pb"
        actual = invoke(load(self.saved) + 'rs_score(carrier);rs_sampled_round(control,bank,carrier,0,2,6,6);'
                        + 'rs_drop(control);rs_part_bank_retire(bank);'
                        + search_command(0, rounds=1) + 'rs_drop(carrier);'
                        + f'rs_score(out);rs_checkpoint(out,"{path}");rs_drop(out);objects;')
        self.success(actual)
        self.score(actual, "carrier", follow["source"], follow["domain"])
        self.fresh_round(self.one(actual, "rs_sampled_round control ", True), control)
        self.search(actual, follow)
        self.owned(actual, "out", path, follow)
        self.empty(actual)

    def test_lexical_source_two_round_private_search(self):
        path = self.root / "lexical.pb"
        actual = invoke(load(self.original, lexical=True) + search_command(self.seed) + 'rs_drop(carrier);'
                        + f'rs_score(out);rs_checkpoint(out,"{path}");rs_drop(out);objects;', ("--storage", "cdra"))
        self.success(actual)
        self.search(actual, self.model)
        self.owned(actual, "out", path, self.model)
        self.empty(actual)

    def test_neutral_eight_physical_owned_checkpoints(self):
        seed, neutral = oracle.repeated_neutral_fixture()
        model = oracle.model(neutral["source"], neutral["domain"], seed, 8)
        self.assertEqual((model["rounds_completed"], model["improvements"], model["checkpoint_is_initial"]), (8, 0, 0))
        original, path = self.root / "neutral-source.pb", self.root / "neutral-owned.pb"
        original.write_bytes(fixed.encode(model["source"], model["domain"]))
        actual = invoke(load(original) + search_command(seed, rounds=8) + 'rs_drop(carrier);'
                        + f'rs_score(out);rs_checkpoint(out,"{path}");rs_drop(out);objects;')
        self.success(actual)
        self.search(actual, model)
        self.owned(actual, "out", path, model)
        self.empty(actual)

    def test_initial_noeligible_share_union_checkpoint(self):
        model = oracle.model(self.model["source"], self.model["domain"], 0, 2, minimum=18, maximum=18)
        path = self.root / "initial-composed.pb"
        actual = invoke(load(self.original) + search_command(0, minimum=18, maximum=18)
                        + 'rs_share(alias,out);rs_union(composed,out,alias);rs_drop(carrier);rs_drop(out);rs_drop(alias);objects;'
                        + f'rs_score(composed);rs_checkpoint(composed,"{path}");rs_drop(composed);objects;', ("--storage", "cdra"))
        self.success(actual)
        self.search(actual, model)
        self.assertEqual(self.one(actual, "rs_union composed ")["shared_fast_path"], "1")
        self.owned(actual, "composed", path, model)
        self.empty(actual)

    def test_public_score_then_new_search_with_nonzero_logical_ua(self):
        reference = bytearray(self.model["domain"][0])
        reference[0] = reference[6] = ord("C")
        domain = bytes(reference), self.model["domain"][1], self.model["domain"][2]
        model = oracle.model(self.model["source"], domain, self.seed, 2)
        self.assertGreater(model["seed_value"][1], 0)
        original, path = self.root / "ua-source.pb", self.root / "ua-owned.pb"
        original.write_bytes(fixed.encode(model["source"], model["domain"]))
        actual = invoke(load(original) + 'rs_score(carrier);' + search_command(self.seed) + 'rs_drop(carrier);'
                        + f'rs_score(out);rs_checkpoint(out,"{path}");rs_drop(out);objects;')
        self.success(actual)
        self.score(actual, "carrier", model["source"], domain)
        self.search(actual, model)
        self.owned(actual, "out", path, model)
        self.empty(actual)

    def test_eligible_zero_and_full_unsigned_seed(self):
        for seed in (0, oracle.MAX64):
            model = oracle.model(self.model["source"], self.model["domain"], seed, 1, draws=1)
            path = self.root / f"seed-{seed}.pb"
            actual = invoke(load(self.original) + search_command(seed, rounds=1, draws=1) + 'rs_drop(carrier);'
                            + f'rs_score(out);rs_checkpoint(out,"{path}");rs_drop(out);objects;')
            self.success(actual)
            self.search(actual, model)
            self.owned(actual, "out", path, model)
            self.empty(actual)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
