#!/usr/bin/env python3
"""Completed-boundary search continuation across an actual fresh process.

The tiny whole-tree model is chosen before native execution. Envelope history
and diagnostic scores are inspected as data, never used as scoring authority.
"""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_sampled_search_oracle as oracle
import rs_sampled_search_checkpoint_oracle as wire

fixed = oracle.fixed
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(64 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(8 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "2")
CALL_MATRIX = {"strict_shared_producer_uninterrupted_resident_branch_fresh_reset": 1,
               "strict_fresh_process_restore_then_continue": 1,
               "declared_history_changes_no_scientific_authority": 1,
               "lexical_zero_lineage_initial_checkpoint_producer_and_restore": 2,
               "neutral_eight_rounds_producer_and_fresh_process_resume": 2,
               "ordinary_PB_refused_as_search_envelope": 1,
               "diagnostic_TOTAL_UA_policy_flags_truncation_trailing_rejected": 6,
               "exclusive_existing_path_preserved_and_temp_cleaned": 1,
               "cursorless_optin_save_refused": 1}
EXPECTED_CLI_CALLS, CLI_CALLS, CURSOR_BYTES = sum(CALL_MATRIX.values()), 0, None
CURSOR_FIELDS = ("available", "next_rng_state", "lineage_rounds", "lineage_calls", "lineage_work",
                 "draws", "min_leaves", "max_leaves", "max_work", "max_classes", "tile_classes",
                 "bnb", "cache_right", "bound_early_cut", "last_outcome", "last_stop", "declared_history")
PROPOSAL_FIELDS = ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state",
                   "rng_draws", "total", "ua", "retained")


def invoke(source="", flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                          text=True, capture_output=True, timeout=45)


def load(path, target="carrier", lexical=False):
    fold = "rs_fold" if lexical else "rs_fold_input"
    return f'load(raw,"{path}");{fold}({target},raw);drop(raw);'


def fresh(name, source, seed, rounds, draws=2, minimum=6, maximum=6):
    return f'rs_sampled_search({name},{source},{seed},{rounds},{draws},{minimum},{maximum});'


def continued(name, source, rounds):
    return f'rs_sampled_search({name},{source},{rounds});'


def saved(name, path):
    return f'rs_checkpoint({name},"{path}",continuation);'


def restored(name, path):
    return f'rs_search_restore({name},"{path}");'


def literal_header_cursor(header):
    result = {key: header[key] for key in CURSOR_FIELDS
              if key in header and key not in ("last_outcome", "last_stop")}
    result.update(available=1, bnb=int(bool(header["option_bits"] & 1)),
                  cache_right=int(bool(header["option_bits"] & 2)),
                  bound_early_cut=int(bool(header["option_bits"] & 4)),
                  last_outcome=header["last_outcome"], last_stop=header["last_stop"], declared_history=1)
    return result


class RsSampledSearchContinuationCli(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Complete scientific expectations precede the first native child.
        cls.seed, cls.full = oracle.distinct_fixture()
        cls.first = oracle.model(cls.full["source"], cls.full["domain"], cls.seed, 1)
        cls.tail = oracle.model(cls.first["current"], cls.first["domain"], cls.first["committed_rng_state"], 1)
        cls.reset = oracle.model(cls.first["current"], cls.first["domain"], cls.seed, 1)
        assert cls.first["steps"][0] == cls.full["steps"][0]
        assert cls.tail["steps"][0] == cls.full["steps"][1]
        assert cls.tail["current"] == cls.full["current"]
        assert cls.tail["checkpoint_value"] == cls.full["checkpoint_value"]
        assert cls.first["steps"][0]["round"]["adopted"]
        assert (cls.first["steps"][0]["selection"]["selected"]["members"]
                != cls.tail["steps"][0]["selection"]["selected"]["members"])
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-search-cursor-")
        cls.root = Path(cls.temporary.name)
        cls.original = cls.root / "strict-source.pb"
        cls.mid, cls.plain = cls.root / "strict-mid.search", cls.root / "strict-mid.pb"
        cls.full_pb, cls.resident_pb, cls.branch_pb, cls.reset_pb = (cls.root / name for name in
            ("strict-full.pb", "strict-resident.pb", "strict-branch.pb", "strict-reset.pb"))
        cls.original.write_bytes(fixed.encode(cls.full["source"], cls.full["domain"]))
        script = (load(cls.original) + fresh("full", "carrier", cls.seed, 2)
                  + fresh("first", "carrier", cls.seed, 1) + saved("first", cls.mid)
                  + f'rs_checkpoint(first,"{cls.plain}");' + continued("resident", "first", "1+0")
                  + continued("branch", "first", 1) + fresh("reset", "first", cls.seed, 1)
                  + 'rs_drop(carrier);rs_drop(first);objects;')
        for name, path in (("full", cls.full_pb), ("resident", cls.resident_pb),
                           ("branch", cls.branch_pb), ("reset", cls.reset_pb)):
            script += f'rs_score({name});rs_checkpoint({name},"{path}");rs_drop({name});'
        cls.producer = invoke(script + "objects;")
        if (cls.producer.returncode, cls.producer.stderr) != (0, ""):
            print(json.dumps(dict(case="search-cursor-setup-failure", cli_invocations=CLI_CALLS,
                                  expected_cli_invocations=EXPECTED_CLI_CALLS), sort_keys=True))
            raise AssertionError(cls.producer.stdout + cls.producer.stderr)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="sampled-search-continuation-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX), sort_keys=True))
        cls.temporary.cleanup()
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def rows(self, actual, prefix, unique=False):
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                pairs = [word.split("=", 1) for word in line.split() if "=" in word]
                if unique:
                    self.assertEqual(len(pairs), len({key for key, _ in pairs}), line)
                result.append(dict(pairs))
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

    def cursor(self, row, prefix):
        return {key: int(row[prefix + key]) for key in CURSOR_FIELDS}

    def search(self, actual, name, model, before=None):
        global CURSOR_BYTES
        top = self.one(actual, f"rs_sampled_search {name} ", True)
        domain = model["domain"]
        expected = dict(status="complete" if model["outcome"] == "no_eligible" else "incomplete",
                        outcome=model["outcome"], stop=model["stop"], scope="bounded_current_locus_search",
                        continued=str(int(before is not None)), seed=str(model["initial_rng_state"]),
                        initial_rng_state=str(model["initial_rng_state"]), max_rounds=str(model["rounds_requested"]),
                        draws_requested=str(model["draws_requested"]), min_leaves=str(model["minimum"]), max_leaves=str(model["maximum"]),
                        rounds_attempted=str(model["rounds_attempted"]), rounds_completed=str(model["rounds_completed"]),
                        improvements=str(model["improvements"]), local_banks_retired=str(model["local_banks_retired"]),
                        committed_rng_state=str(model["committed_rng_state"]), attempted_rng_state=str(model["attempted_rng_state"]),
                        rng_draws_completed=str(model["rng_draws_completed"]), rng_draws_attempted=str(model["rng_draws_attempted"]),
                        seed_total=str(model["seed_value"][0]), seed_ua=str(model["seed_value"][1]), seed_verified="1",
                        total=str(model["checkpoint_value"][0]), ua=str(model["checkpoint_value"][1]), checkpoint_verified="1",
                        classes=str(len(fixed.columns(domain)[1])), sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                        checkpoint_is_initial=str(model["checkpoint_is_initial"]), retained="1", published="1", cancelled="0",
                        seed_reuses=str(model["rounds_completed"]))
        self.assertEqual({key: top[key] for key in expected}, expected)
        self.assertGreater(int(top["seed_work"]), 0)  # continuation starts a NEW verifier
        self.assertEqual(int(top["work"]), sum(int(top[key]) for key in
                         ("seed_work", "selection_work", "binding_work", "preparation_work", "round_work", "control_work")))
        self.assertLessEqual(int(top["work"]), int(top["max_work"]))
        base = before or {key: 0 for key in CURSOR_FIELDS}
        self.assertEqual(self.cursor(top, "before_cursor_"), base)
        after = dict(available=1, next_rng_state=model["committed_rng_state"],
                     lineage_rounds=base["lineage_rounds"] + model["rounds_completed"],
                     lineage_calls=base["lineage_calls"] + 1, lineage_work=base["lineage_work"] + int(top["work"]),
                     draws=model["draws_requested"], min_leaves=model["minimum"], max_leaves=model["maximum"],
                     max_work=base["max_work"] if before else int(top["max_work"]),
                     max_classes=base["max_classes"] if before else int(top["max_classes"]),
                     tile_classes=base["tile_classes"] if before else int(top["tile_classes"]),
                     bnb=1, cache_right=0, bound_early_cut=0,
                     last_outcome=2 if model["outcome"] == "no_eligible" else 1,
                     last_stop=4 if model["stop"] == "no_eligible" else 1,
                     declared_history=base["declared_history"])
        self.assertEqual(self.cursor(top, "after_cursor_"), after)
        copies = 3 if before else 2
        copied = int(top["cursor_copy_bytes"])
        self.assertGreater(copied, 0)
        self.assertEqual(copied % copies, 0)
        if CURSOR_BYTES is None:
            CURSOR_BYTES = copied // copies
        self.assertEqual(copied, CURSOR_BYTES * copies)
        steps = self.rows(actual, f"rs_sampled_search_step {name} ", True)
        self.assertEqual(len(steps), len(model["steps"]))
        for index, (row, attempt) in enumerate(zip(steps, model["steps"])):
            selection, local = attempt["selection"], attempt["round"]
            locus = selection["selected"]
            before_value = fixed.score(attempt["before"], domain)
            expected_step = dict(index=str(index), scope="private_current_locus", published="0",
                                 status="complete" if local else "no_eligible",
                                 initial_rng_state=str(attempt["initial_rng_state"]), final_rng_state=str(attempt["final_rng_state"]),
                                 rng_draws=str(attempt["rng_draws"]), locus_initial_rng_state=str(attempt["initial_rng_state"]),
                                 locus_final_rng_state=str(selection["final_rng_state"]), locus_rng_draws=str(selection["rng_draws"]),
                                 eligible_loci=str(len(selection["eligible"])), selected_locus_ordinal=str(selection["ordinal"]),
                                 selected_locus_form=str(locus["cut"] if locus else oracle.MAX64),
                                 part_leaves=str(locus["part_leaves"] if locus else 0),
                                 left_leaves=str(locus["child_leaves"][0] if locus else 0),
                                 right_leaves=str(locus["child_leaves"][1] if locus else 0),
                                 before_total=str(before_value[0]), before_ua=str(before_value[1]), completed=str(int(local is not None)))
            self.assertEqual({key: row[key] for key in expected_step}, expected_step)
            self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                             ("selection_work", "binding_work", "preparation_work", "round_work", "control_work")))
            if local is None:
                self.assertEqual(tuple(row[key] for key in ("proposals_completed", "binding_work", "preparation_work", "round_work")), ("0",) * 4)
                self.assertFalse(any(key.startswith("proposal0_") for key in row))
                continue
            expected_local = dict(total=str(local["total"]), ua=str(local["ua"]), bank_version=str(local["version"]),
                                  donor_count=str(len(local["donors"])), derivations=str(len(local["displays"])),
                                  selected_partition="0", selected_derivation=str(local["selected"]),
                                  proposals_completed=str(len(local["trace"])), proposals_retained=str(local["retained"]),
                                  duplicates=str(local["duplicates"]), adopted=str(local["adopted"]), context_rebuilt=str(local["adopted"]),
                                  round_seed_total=str(before_value[0]), round_seed_ua=str(before_value[1]),
                                  round_seed_verified="1", round_seed_fresh_verified="0", round_seed_work="0",
                                  round_seed_validation_work="1", round_seed_authority="search_initial" if index == 0 else "search_previous_final")
            self.assertEqual({key: row[key] for key in expected_local}, expected_local)
            self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(local["displays"]))
            self.assertEqual(local["selected"], min(range(len(local["values"])), key=lambda ordinal: local["values"][ordinal][0]))
            for tree, value in zip(local["displays"], local["values"]):
                self.assertEqual(value, fixed.score_fitch(tree, domain))
            for i, proposal in enumerate(local["trace"]):
                for key in PROPOSAL_FIELDS:
                    self.assertEqual(int(row[f"proposal{i}_{key}"]), proposal[key], key)
                self.assertEqual(fixed.score_fitch(proposal["tree"], domain)[:2], (proposal["total"], proposal["ua"]))
                self.assertEqual(row[f"proposal{i}_objective_reused"], "0")
                self.assertGreater(int(row[f"proposal{i}_fresh_score_work"]), 0)
        return top, after

    def owned(self, actual, name, path, model):
        tree, domain = fixed.checkpoint(path)
        self.assertEqual((tree, domain), (model["current"], model["domain"]))
        value = fixed.score(tree, domain)
        self.assertEqual(value, fixed.score_fitch(tree, domain))
        self.assertEqual(value, model["checkpoint_value"])
        row = self.one(actual, f"rs_score {name} ")
        expected = dict(total=str(value[0]), ua=str(value[1]), classes=str(len(fixed.columns(domain)[1])),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])))
        self.assertEqual({key: row[key] for key in expected}, expected)

    def envelope(self, path, model, cursor, normalization, plain=None):
        actual = wire.decode(path)
        self.assertEqual((actual["tree"], actual["domain"]), (model["current"], model["domain"]))
        h = actual["header"]
        expected = dict(next_rng_state=model["committed_rng_state"], lineage_rounds=cursor["lineage_rounds"],
                        lineage_calls=cursor["lineage_calls"], lineage_work=cursor["lineage_work"],
                        draws=model["draws_requested"], min_leaves=model["minimum"], max_leaves=model["maximum"],
                        max_work=cursor["max_work"], max_classes=cursor["max_classes"], tile_classes=cursor["tile_classes"],
                        option_bits=1, last_outcome=cursor["last_outcome"], last_stop=cursor["last_stop"], normalization=normalization,
                        diagnostic_total=model["checkpoint_value"][0], diagnostic_ua=model["checkpoint_value"][1])
        self.assertEqual({key: h[key] for key in expected}, expected)
        if plain is not None:
            self.assertEqual(actual["payload"], plain.read_bytes())
        return actual

    def restore_fields(self, actual, name, envelope):
        row = self.one(actual, f"rs_search_restore {name} ", True)
        expected = dict(status="ready", scope="sampled_search_completed_boundary", format="larch3_search_v1",
                        completed="1", published="1", verified="1", continuation_restored="1", wire_version="1",
                        total=str(envelope["header"]["diagnostic_total"]), ua=str(envelope["header"]["diagnostic_ua"]))
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(self.cursor(row, "cursor_"), literal_header_cursor(envelope["header"]))
        self.assertGreater(int(row["verification_work"]), 0)
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in ("decode_work", "preparation_work", "verification_work")))
        self.assertEqual(int(row["wire_bytes"]), len(envelope["raw"]))
        self.assertGreater(int(row["cursor_copy_bytes"]), 0)
        return literal_header_cursor(envelope["header"])

    def save_fields(self, actual, name, envelope, cursor):
        rows = [row for row in self.rows(actual, f"rs_checkpoint {name} ", True)
                if row["format"] == "larch3_search_v1"]
        self.assertEqual(len(rows), 1, actual.stdout)
        row = rows[0]
        expected = dict(status="complete", scope="sampled_search_completed_boundary", format="larch3_search_v1",
                        wire_version="1", completed="1", published="1", continuation_saved="1",
                        temporary_created="1", temporary_cleaned="1", source_score_completed="1", reload_score_completed="1",
                        total=str(envelope["header"]["diagnostic_total"]), ua=str(envelope["header"]["diagnostic_ua"]),
                        verified_total=str(envelope["header"]["diagnostic_total"]), verified_ua=str(envelope["header"]["diagnostic_ua"]))
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(self.cursor(row, "cursor_"), cursor)
        self.assertEqual(int(row["wire_bytes"]), len(envelope["raw"]))
        self.assertEqual(int(row["work"]), int(row["native_work"]) + int(row["frame_work"]))
        for key in ("native_work", "frame_work", "source_score_work", "reload_score_work", "cursor_copy_bytes"):
            self.assertGreater(int(row[key]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))

    def test_strict_uninterrupted_resident_branch_and_reset(self):
        self.success(self.producer)
        _, first_cursor = self.search(self.producer, "first", self.first)
        self.search(self.producer, "full", self.full)
        self.search(self.producer, "resident", self.tail, first_cursor)
        self.search(self.producer, "branch", self.tail, first_cursor)
        _, reset_cursor = self.search(self.producer, "reset", self.reset)
        self.assertEqual(reset_cursor["lineage_calls"], 1)
        self.assertEqual(reset_cursor["lineage_rounds"], 1)
        env = self.envelope(self.mid, self.first, first_cursor, 2, self.plain)
        self.save_fields(self.producer, "first", env, first_cursor)
        for name, path, model in (("full", self.full_pb, self.full), ("resident", self.resident_pb, self.tail),
                                  ("branch", self.branch_pb, self.tail), ("reset", self.reset_pb, self.reset)):
            self.owned(self.producer, name, path, model)
        self.assertEqual(self.full_pb.read_bytes(), self.resident_pb.read_bytes())
        self.assertEqual(self.full_pb.read_bytes(), self.branch_pb.read_bytes())
        inventories = self.rows(self.producer, "objects ")
        self.assertEqual(tuple(inventories[0][key] for key in ("graphs", "folds", "has_part_bank")), ("0", "4", "0"))
        self.empty(self.producer)

    def test_strict_fresh_process_saved_restored_continuation(self):
        env = wire.decode(self.mid)
        path, second_envelope = self.root / "strict-restored.pb", self.root / "strict-restored.search"
        actual = invoke(restored("mid", self.mid) + continued("resumed", "mid", 1) + 'rs_drop(mid);'
                        + f'rs_score(resumed);rs_checkpoint(resumed,"{path}");' + saved("resumed", second_envelope)
                        + 'rs_drop(resumed);objects;')
        self.success(actual)
        before = self.restore_fields(actual, "mid", env)
        _, cursor = self.search(actual, "resumed", self.tail, before)
        self.owned(actual, "resumed", path, self.tail)
        final_env = self.envelope(second_envelope, self.tail, cursor, 2, path)
        self.save_fields(actual, "resumed", final_env, cursor)
        self.assertEqual(path.read_bytes(), self.full_pb.read_bytes())
        self.empty(actual)

    def test_valid_but_declared_history_does_not_authorize_a_score(self):
        path, owned = self.root / "declared-history.search", self.root / "declared-history.pb"
        path.write_bytes(wire.changed_words(self.mid.read_bytes(), lineage_calls=101, lineage_rounds=73, lineage_work=12345))
        env = wire.decode(path)
        actual = invoke(restored("mid", path) + continued("resumed", "mid", 1) + 'rs_drop(mid);'
                        + f'rs_score(resumed);rs_checkpoint(resumed,"{owned}");rs_drop(resumed);objects;')
        self.success(actual)
        before = self.restore_fields(actual, "mid", env)
        _, after = self.search(actual, "resumed", self.tail, before)
        self.assertEqual((after["lineage_calls"], after["lineage_rounds"], after["declared_history"]), (102, 74, 1))
        self.owned(actual, "resumed", owned, self.tail)
        self.assertEqual(owned.read_bytes(), self.full_pb.read_bytes())
        self.empty(actual)

    def test_lexical_zero_lineage_and_zero_raw_rng_survive_fresh_restore(self):
        model = oracle.model(oracle.tree(), oracle.data(), 0, 1, minimum=18, maximum=18)
        env_path, plain = self.root / "zero-lineage.search", self.root / "zero-lineage.pb"
        first = invoke(load(self.original, lexical=True) + fresh("initial", "carrier", 0, 1, minimum=18, maximum=18)
                       + 'rs_drop(carrier);' + saved("initial", env_path)
                       + f'rs_score(initial);rs_checkpoint(initial,"{plain}");rs_drop(initial);objects;', ("--storage", "cdra"))
        self.success(first)
        _, cursor = self.search(first, "initial", model)
        self.assertEqual((cursor["lineage_rounds"], cursor["lineage_calls"], cursor["next_rng_state"]), (0, 1, 0))
        env = self.envelope(env_path, model, cursor, 0, plain)
        self.save_fields(first, "initial", env, cursor)
        self.owned(first, "initial", plain, model)
        self.empty(first)
        final = self.root / "zero-lineage-restored.pb"
        second = invoke(restored("mid", env_path) + continued("again", "mid", 1) + 'rs_drop(mid);'
                        + f'rs_score(again);rs_checkpoint(again,"{final}");rs_drop(again);objects;', ("--storage", "cdra"))
        self.success(second)
        before = self.restore_fields(second, "mid", env)
        _, after = self.search(second, "again", model, before)
        self.assertEqual((after["lineage_rounds"], after["lineage_calls"], after["next_rng_state"]), (0, 2, 0))
        self.owned(second, "again", final, model)
        self.assertEqual(final.read_bytes(), plain.read_bytes())
        self.empty(second)

    def test_neutral_eight_complete_rounds_split_across_fresh_processes(self):
        seed, fixture = oracle.repeated_neutral_fixture()
        full = oracle.model(fixture["source"], fixture["domain"], seed, 8)
        first = oracle.model(fixture["source"], fixture["domain"], seed, 4)
        tail = oracle.model(first["current"], first["domain"], first["committed_rng_state"], 4)
        self.assertEqual(full["steps"][:4], first["steps"])
        self.assertEqual(full["steps"][4:], tail["steps"])
        self.assertEqual((full["rounds_completed"], full["improvements"]), (8, 0))
        original, env_path = self.root / "neutral-source.pb", self.root / "neutral-mid.search"
        full_pb, restored_pb = self.root / "neutral-full.pb", self.root / "neutral-restored.pb"
        original.write_bytes(fixed.encode(full["source"], full["domain"]))
        producer = invoke(load(original) + fresh("full", "carrier", seed, 8) + fresh("first", "carrier", seed, 4)
                          + saved("first", env_path) + 'rs_drop(carrier);rs_drop(first);'
                          + f'rs_score(full);rs_checkpoint(full,"{full_pb}");rs_drop(full);objects;')
        self.success(producer)
        self.search(producer, "full", full)
        _, first_cursor = self.search(producer, "first", first)
        env = self.envelope(env_path, first, first_cursor, 2)
        self.save_fields(producer, "first", env, first_cursor)
        self.owned(producer, "full", full_pb, full)
        self.empty(producer)
        consumer = invoke(restored("mid", env_path) + continued("resumed", "mid", 4) + 'rs_drop(mid);'
                          + f'rs_score(resumed);rs_checkpoint(resumed,"{restored_pb}");rs_drop(resumed);objects;')
        self.success(consumer)
        before = self.restore_fields(consumer, "mid", env)
        _, after = self.search(consumer, "resumed", tail, before)
        self.assertEqual((after["lineage_rounds"], after["lineage_calls"]), (8, 2))
        self.owned(consumer, "resumed", restored_pb, tail)
        self.assertEqual(restored_pb.read_bytes(), full_pb.read_bytes())
        self.empty(consumer)

    def rejected_restore(self, path, reason):
        original = path.read_bytes()
        actual = invoke(restored("denied", path))
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertFalse(self.rows(actual, "rs_search_restore "))
        self.assertFalse(self.rows(actual, "rs_sampled_search "))
        self.assertIn(reason, actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertEqual(path.read_bytes(), original)
        return actual

    def test_plain_native_PB_is_not_a_search_checkpoint(self):
        self.rejected_restore(self.plain, "invalid RS sampled-search marker")

    def test_malformed_envelope_and_diagnostic_scores_publish_nothing(self):
        raw = self.mid.read_bytes()
        h = wire.decode(self.mid)["header"]
        invalid = (("total", wire.changed_words(raw, diagnostic_total=h["diagnostic_total"] + 1),
                    "RS sampled-search fresh whole disagrees with saved diagnostics"),
                   ("ua", wire.changed_words(raw, diagnostic_ua=h["diagnostic_ua"] + 1),
                    "RS sampled-search fresh whole disagrees with saved diagnostics"),
                   ("policy", wire.changed_words(raw, policy=2), "unsupported RS sampled-search version or policy"),
                   ("flags", wire.changed_words(raw, option_bits=8), "invalid RS sampled-search flags, outcome or normalization"),
                   ("truncated", raw[:-9] + raw[-8:], "truncated RS sampled-search record"),
                   ("trailing", raw + b"!", "invalid RS sampled-search end or trailing bytes"))
        for name, payload, reason in invalid:
            with self.subTest(case=name):
                path = self.root / ("invalid-" + name + ".search")
                path.write_bytes(payload)
                self.rejected_restore(path, reason)

    def test_existing_destination_file_and_temporary_ownership(self):
        original = self.mid.read_bytes()
        before = {path.name for path in self.root.iterdir()}
        actual = invoke(restored("mid", self.mid) + saved("mid", self.mid))
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertEqual(len(self.rows(actual, "rs_search_restore mid ")), 1)
        self.assertFalse(self.rows(actual, "rs_checkpoint mid "))
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertEqual(self.mid.read_bytes(), original)
        self.assertEqual({path.name for path in self.root.iterdir()}, before)

    def test_cursorless_optin_save_refused_without_file(self):
        path = self.root / "cursorless-must-not-exist.search"
        self.assertFalse(path.exists())
        actual = invoke(load(self.original) + saved("carrier", path))
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertIn("RS fold has no sampled-search continuation cursor", actual.stderr)
        self.assertFalse(self.rows(actual, "rs_checkpoint carrier "))
        self.assertFalse(path.exists())
        self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
