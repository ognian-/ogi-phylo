#!/usr/bin/env python3
"""Resident completed-boundary scheduling over independent preserving streams.

ROOT alone executes this original. The held oracle constructs every legal
whole SPR transform and tests exact protected member clades; no new producer
implementation, printed proposal, score or private cursor is an oracle input.
"""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_preserving_oracle as literal
import rs_part_bank_continuation_oracle as continuation


MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64*MIB), "--aggregate-bytes", str(512*MIB),
          "--controller-bytes", str(32*MIB), "--score-bytes", str(16*MIB),
          "--output-bytes", str(16*MIB), "--merge-bytes", str(32*MIB),
          "--seed-bytes", str(16*MIB), "--working-bytes", str(16*MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
BEGIN = "rs_part_bank_accumulation_begin"
NEXT = "rs_part_bank_accumulation_next"
BATCH = NEXT+"_batch"
DIRECT = "rs_part_bank_accumulate_preserving"
CALL_MATRIX = {"chunk_control_restored_boundary_and_fresh_owned_two_backends": 6,
               "zero_empty_reset_and_PRIMARY_cursor": 1,
               "stale_before_MAX0": 1,
               "explicit_stale_reset_and_duplicate_readonly_current": 1,
               "default_PRIMARY_save_and_two_unconfigured_restores": 3,
               "malformed_numeric_arity_and_actual_early_caps": 13}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = CLI_RETURNED = 0
CLI_VERIFIED = set()
CENSORS = []
REFERENCE = None


def stream_value(seed=0, draws=0, band=(0, 0), version=0, configured=False):
    return dict(rng=seed, draws=draws, min_leaves=band[0], max_leaves=band[1],
                basis_version=version, configured=configured)


class StreamReference:
    """Only logical scalar boundaries; independent held whole-transform batches."""
    def __init__(self, data, mode="partitioned", contributors=None):
        self.data, self.mode = data, mode
        self.sources = tuple(contributors) if contributors is not None else (data["tree"],)
        self.value = stream_value()

    def current(self):
        return self.value["configured"] and self.value["basis_version"] == len(self.sources)

    def begin(self, seed, draws, band):
        assert 0 <= seed <= literal.MASK64 and 1 <= draws <= 64 and 0 < band[0] <= band[1]
        before, was_current = dict(self.value), self.current()
        self.value = stream_value(seed, draws, band, len(self.sources), True)
        return dict(command=BEGIN, before=before, after=dict(self.value), before_current=was_current,
                    after_current=True, attempted=True, completed=True, committed=True,
                    status="complete", stop="initialized", batch=None)

    def next(self, loci):
        before, was_current = dict(self.value), self.current()
        if not self.value["configured"] or not was_current:
            unconfigured = not self.value["configured"]
            return dict(command=NEXT, before=before, after=dict(self.value), before_current=was_current,
                        after_current=was_current, attempted=False, completed=False, committed=False,
                        status="unsupported" if unconfigured else "invalid",
                        stop="unconfigured" if unconfigured else "stale", batch=None)
        batch = literal.model(self.data, self.value["rng"], loci, self.value["draws"], self.mode,
                              contributors=self.sources,
                              band=(self.value["min_leaves"], self.value["max_leaves"]))
        if batch["completed"]:
            self.sources = batch["after"]
            self.value["rng"] = batch["next_rng_state"]
            self.value["basis_version"] = len(self.sources)
        return dict(command=NEXT, before=before, after=dict(self.value), before_current=was_current,
                    after_current=self.current(), attempted=True, completed=batch["completed"],
                    committed=batch["completed"], status="complete" if batch["completed"] else "incomplete",
                    stop=batch["stop"], batch=batch)

    def external(self, batch):
        assert batch["completed"] and batch["before"] == self.sources
        self.sources = batch["after"]


def structural_reference():
    # A bounded ROOT-time choice, frozen BEFORE any objective computation.
    # The predicate is two distinct admitted OUTSIDE-primary wholes, never gain.
    data = literal.fixture()
    for seed in range(4096):
        whole = literal.model(data, seed, 2, 1)
        if whole["sources_staged"] != 2:
            continue
        for mode in ("strict", "partitioned"):
            model = StreamReference(data, mode)
            model.begin(seed, 1, data["band"])
            first, second = model.next(1), model.next(1)
            direct = literal.model(data, seed, 2, 1, mode)
            assert model.sources == direct["after"]
            assert model.value["rng"] == direct["next_rng_state"]
            assert tuple(p["tree"] for p in first["batch"]["proposals"]+second["batch"]["proposals"]) == tuple(p["tree"] for p in direct["proposals"])
        return dict(seed=seed, finite_seed_limit=4096,
                    predicate="two distinct admitted outside-primary named wholes; no score/gain",
                    source="held exact whole-SPR transform/member-clade oracle; scalar stream model only")
    raise AssertionError("finite structure-only chunk fixture selection did not finish")


def invoke(program, flags=()):
    global CLI_CALLS, CLI_RETURNED
    CLI_CALLS += 1
    print(f"bank_accumulation_stream_cli_attempt={CLI_CALLS}", flush=True)
    actual = subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=program,
                            text=True, capture_output=True, timeout=90)
    actual.cli_attempt = CLI_CALLS
    CLI_RETURNED += 1
    print(f"bank_accumulation_stream_cli_returned={actual.cli_attempt} exit={actual.returncode}", flush=True)
    return actual


def verified(actual):
    assert actual.cli_attempt not in CLI_VERIFIED
    CLI_VERIFIED.add(actual.cli_attempt)
    print(f"bank_accumulation_stream_cli_verified={actual.cli_attempt}", flush=True)


def load(path, name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def input_file(root, data):
    path = root/(data["kind"]+"-input.pb")
    path.write_bytes(literal.held().whole.wire.encode(data["tree"], data["masks"]))
    return path


def begin_bank(path, data, mode="partitioned"):
    policy = ",partitioned" if mode == "partitioned" else ""
    return load(path, "carrier")+f'rs_part_bank_begin(bank,carrier,clade("{data["anchor"]}",{data["primary_size"]}){policy});rs_drop(carrier);'


def begin_stream(seed, draws=1, band=(6, 6)):
    return f'{BEGIN}(bank,{seed},{draws},{band[0]},{band[1]});'


def next_stream(loci):
    return f'{NEXT}(bank,{loci});'


def direct(seed, loci, draws=1, band=(6, 6)):
    return f'{DIRECT}(bank,{seed},{loci},{draws},{band[0]},{band[1]});'


class AccumulationStreamCli(unittest.TestCase):
    @staticmethod
    def rows(actual, tag, name="bank"):
        prefix = tag+" "+(name+" " if name is not None else "")
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                fields = [word.split("=", 1) for word in line.split() if "=" in word]
                if len(fields) != len({key for key, _ in fields}):
                    raise AssertionError("duplicate response key: "+line)
                result.append(dict(fields))
        return result

    def one(self, actual, tag, name="bank"):
        rows = self.rows(actual, tag, name)
        self.assertEqual(len(rows), 1, actual.stdout+actual.stderr)
        return rows[0]

    def empty(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        inventory = self.rows(actual, "objects", None)[-1]
        for key in ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes"):
            self.assertEqual(inventory[key], "0", (key, inventory))

    def failed(self, actual):
        self.assertEqual(actual.returncode, 1, actual.stdout+actual.stderr)
        self.assertTrue(actual.stderr)
        for marker in ("ownership imbalance", "AddressSanitizer", "LeakSanitizer", "runtime error:"):
            self.assertNotIn(marker, actual.stderr)

    def scores(self, actual, values):
        self.assertEqual([(int(row["total"]), int(row["ua"])) for row in self.rows(actual, "rs_score", None)], values)

    def events(self, actual, events):
        observed = []
        for line in actual.stdout.splitlines():
            command = line.split(" ", 1)[0]
            if command in (BEGIN, NEXT):
                fields = [word.split("=", 1) for word in line.split() if "=" in word]
                self.assertEqual(len(fields), len({key for key, _ in fields}), line)
                observed.append((command, dict(fields)))
        self.assertEqual(len(observed), len(events), actual.stdout+actual.stderr)
        batches = []
        for (command, row), truth in zip(observed, events):
            batch = truth["batch"]
            expected = dict(status=truth["status"], stop=truth["stop"], scope="resident_preserving_accumulation_stream",
                            checkpoint="resident_only", bound_authority="none", continued=int(command == NEXT),
                            attempted=int(truth["attempted"]), completed=int(truth["completed"]), cancelled=0,
                            stream_committed=int(truth["committed"]), before_stream_current=int(truth["before_current"]),
                            after_stream_current=int(truth["after_current"]), batch_delegated=int(batch is not None),
                            source_added=int(batch is not None and batch["sources_published"] > 0),
                            source_published=int(batch is not None and batch["published"]),
                            primary_changed=int(batch is not None and batch["initial_primary"] != batch["final_primary"]))
            self.assertEqual(command, truth["command"])
            for side in ("before", "after"):
                for key, value in truth[side].items():
                    expected[side+"_stream_"+key] = int(value)
            for key, value in expected.items():
                self.assertEqual(row[key], str(value), (key, row))
            self.assertEqual(int(row["work"]), int(row["control_work"])+int(row["batch_work_subset"]))
            self.assertLessEqual(int(row["work"]), int(row["max_work"]))
            if batch is None:
                self.assertEqual(row["batch_work_subset"], "0")
            else:
                batches.append(batch)
            for forbidden in ("total", "ua", "score", "lower_bound", "upper_bound", "winner", "optimal"):
                self.assertNotIn(forbidden, row)
        self.batches(actual, BATCH, batches)
        nested = self.rows(actual, BATCH)
        at = 0
        for (_, row), truth in zip(observed, events):
            if truth["batch"] is not None:
                self.assertEqual(row["batch_work_subset"], nested[at]["work"])
                self.assertLessEqual(int(nested[at]["max_work"]), int(row["max_work"]))
                at += 1

    def batches(self, actual, prefix, models):
        summaries = self.rows(actual, prefix)
        loci = self.rows(actual, prefix+"_locus")
        proposals = self.rows(actual, prefix+"_proposal")
        domains = self.rows(actual, prefix+"_domain")
        self.assertEqual(len(summaries), len(models), actual.stdout+actual.stderr)
        li = pi = di = 0
        for row, truth in zip(summaries, models):
            local_loci = loci[li:li+len(truth["loci"])]
            local_proposals = proposals[pi:pi+len(truth["proposals"])]
            local_domains = domains[di:di+len(truth["domains"])]
            li += len(local_loci)
            pi += len(local_proposals)
            di += len(local_domains)
            self.assertEqual((len(local_loci), len(local_proposals), len(local_domains)),
                             (len(truth["loci"]), len(truth["proposals"]), len(truth["domains"])))
            expected = dict(status="complete", stop=truth["stop"], completed=1, published=int(truth["published"]),
                            before_version=len(truth["before"]), after_version=len(truth["after"]),
                            before_donors=len(truth["before"])-1, after_donors=len(truth["after"])-1,
                            before_primary_derivations=truth["initial_primary"], after_primary_derivations=truth["final_primary"],
                            initial_rng_state=truth["seed"], attempted_rng_state=truth["attempted_rng_state"],
                            next_rng_state=truth["next_rng_state"], next_rng_available=1, rng_draws=truth["rng_draws"],
                            max_loci=truth["max_loci"], draws_per_locus=truth["draws"],
                            min_leaves=truth["band"][0], max_leaves=truth["band"][1],
                            loci_attempted=len(truth["loci"]), loci_completed=truth["loci_completed"],
                            draws_attempted=len(truth["proposals"]), proposals_completed=truth["proposals_completed"],
                            materialized=truth["materialized"], admissible=truth["admissible"], rejected=truth["rejected"],
                            duplicates=truth["duplicates"], sources_staged=truth["sources_staged"],
                            sources_published=truth["sources_published"], primary_changes=truth["primary_changes"],
                            no_preserving_proposals=truth["no_preserving_proposals"], trace_completed=1,
                            locus_rows=len(truth["loci"]), proposal_rows=len(truth["proposals"]),
                            preserving_rows=len(truth["domains"]))
            for key, value in expected.items():
                self.assertEqual(row[key], str(value), (key, row))
            for first, after in (("before_anchor", "after_anchor"), ("before_cursor_available", "after_cursor_available"),
                                 ("before_cursor_next_rng", "after_cursor_next_rng"), ("before_lineage_rounds", "after_lineage_rounds")):
                self.assertEqual(row[first], row[after], (first, row))
            for observed, wanted in zip(local_loci, truth["loci"]):
                for key, value in wanted.items():
                    self.assertEqual(observed[key], str(int(value)), (key, observed))
            for observed, wanted in zip(local_proposals, truth["proposals"]):
                for key, value in wanted.items():
                    if key != "tree":
                        self.assertEqual(observed[key], str(int(value)), (key, observed))
            for observed, wanted in zip(local_domains, truth["domains"]):
                for key, value in wanted.items():
                    self.assertEqual(observed[key], str(int(value)), (key, observed))
                self.assertEqual(int(observed["accepted_pairs"]), wanted["preserving0"]+wanted["preserving1"])
            self.assertEqual(int(row["work"]), int(row["accumulation_work_subset"])+int(row["collection_work"])+int(row["protection_work"]))
            self.assertEqual(int(row["accumulation_work_subset"]), sum(int(row[key]) for key in
                             ("control_work", "selection_work", "proposal_work", "inspection_work", "stage_work")))
            self.assertEqual(int(row["rng_draws"]), sum(int(x["rng_draws"]) for x in local_loci))
            for total, part in (("proposal_work", "generation_work"), ("inspection_work", "inspection_work"), ("stage_work", "stage_work")):
                self.assertEqual(int(row[total]), sum(int(x[part]) for x in local_proposals))
        self.assertEqual((li, pi, di), (len(loci), len(proposals), len(domains)))

    def optimizer(self, actual, data, contributors, name):
        old = literal.held()
        truth = old.search.run(old.Family(data, contributors), 10000, 64)
        row = self.one(actual, "rs_chart_optimize", name)
        value = truth["verification"]
        for key, wanted in dict(status="complete", outcome="complete", completed="1", optimal="1", verified="1",
                                total=str(value["total"]), ua=str(value["ua"]), upper_bound=str(value["total"]),
                                lower_bound=str(value["total"]), bank_donors=str(len(contributors)-1)).items():
            self.assertEqual(row[key], wanted, (key, row))
        return truth

    def point(self, path, data, truth):
        whole = literal.held().whole
        tree, masks = whole.wire.decode(path.read_bytes())
        self.assertEqual((tree, masks), (truth["tree"], data["masks"]))
        self.assertEqual(whole.score(tree, masks), truth["verification"])

    def test_chunk_control_restore_and_owned_reload(self):
        data, seed = literal.fixture(), REFERENCE["seed"]
        for mode, backend in (("strict", "chain"), ("partitioned", "cdra")):
            with self.subTest(mode=mode, backend=backend), tempfile.TemporaryDirectory(prefix="ogi-accumulation-stream-") as directory:
                root = Path(directory)
                path = input_file(root, data)
                ref = StreamReference(data, mode)
                events = [ref.begin(seed, 1, data["band"]), ref.next(1)]
                prefix_sources, prefix_rng = ref.sources, ref.value["rng"]
                events.append(ref.next(1))
                full_sources = ref.sources
                control = literal.model(data, seed, 2, 1, mode)
                self.assertEqual(full_sources, control["after"])
                partial, chunk, uninterrupted, resumed = (root/name for name in ("prefix.bank", "chunk.bank", "whole.bank", "resumed.bank"))
                chunk_point, control_point, resumed_point = (root/name for name in ("chunk-owned.pb", "control-owned.pb", "resumed-owned.pb"))
                program = begin_bank(path, data, mode)
                program += f'const seed={seed};const draws=0+1;const lo=3+3;const hi=lo+0;{BEGIN}(bank,seed+0,draws+0,lo+0,hi+0);'
                program += f'const step=0+1;{NEXT}(bank,step+0);rs_part_bank_checkpoint(bank,"{partial}");'
                program += next_stream(1)+f'rs_part_bank_checkpoint(bank,"{chunk}");rs_chart_optimize(chunk,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(chunk);rs_checkpoint(chunk,"{chunk_point}");rs_drop(chunk);'
                program += begin_bank(path, data, mode)+direct(seed, 2)
                program += f'rs_part_bank_checkpoint(bank,"{uninterrupted}");rs_chart_optimize(control,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(control);rs_checkpoint(control,"{control_point}");rs_drop(control);objects;'
                actual = invoke(program, ("--storage", backend))
                self.empty(actual)
                self.events(actual, events)
                self.batches(actual, DIRECT, [control])
                self.assertEqual(chunk.read_bytes(), uninterrupted.read_bytes())
                literal.held().verify_bank(partial.read_bytes(), data, prefix_sources, mode)
                literal.held().verify_bank(chunk.read_bytes(), data, full_sources, mode)
                chunk_truth = self.optimizer(actual, data, full_sources, "chunk")
                control_truth = self.optimizer(actual, data, control["after"], "control")
                self.point(chunk_point, data, chunk_truth)
                self.point(control_point, data, control_truth)
                values = [(x["verification"]["total"], x["verification"]["ua"]) for x in (chunk_truth, control_truth)]
                self.scores(actual, values)
                verified(actual)
                restored = StreamReference(data, mode, prefix_sources)
                restore_events = [restored.begin(prefix_rng, 1, data["band"]), restored.next(1)]
                self.assertEqual(restored.sources, full_sources)
                program = f'rs_part_bank_restore(bank,"{partial}");'+begin_stream(prefix_rng)+next_stream(1)
                program += f'rs_part_bank_checkpoint(bank,"{resumed}");rs_chart_optimize(resumed,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(resumed);rs_checkpoint(resumed,"{resumed_point}");rs_drop(resumed);objects;'
                continuation_actual = invoke(program, ("--storage", backend))
                self.empty(continuation_actual)
                self.events(continuation_actual, restore_events)
                self.assertEqual(resumed.read_bytes(), chunk.read_bytes())
                resume_truth = self.optimizer(continuation_actual, data, restored.sources, "resumed")
                self.point(resumed_point, data, resume_truth)
                self.scores(continuation_actual, [(resume_truth["verification"]["total"], resume_truth["verification"]["ua"])])
                verified(continuation_actual)
                program = "".join(load(p, name)+f'rs_score({name});rs_drop({name});' for p, name in
                                  ((chunk_point, "one"), (control_point, "two"), (resumed_point, "three")))+'objects;'
                fresh = invoke(program, ("--storage", backend))
                self.empty(fresh)
                self.scores(fresh, values+[values[0]])
                verified(fresh)

    def test_zero_empty_reset_and_PRIMARY_cursor(self):
        data = literal.fixture()
        ref = StreamReference(data)
        events = [ref.begin(10, 1, (6, 6)), ref.next(0), ref.begin(123, 1, (100, 100)), ref.next(3),
                  ref.begin(11, 4, (2, 6)), ref.next(2), ref.begin(0, 1, (6, 6)), ref.next(0)]
        with tempfile.TemporaryDirectory(prefix="ogi-stream-boundaries-") as directory:
            root = Path(directory)
            program = begin_bank(input_file(root, data), data)+'rs_part_bank_round(cursor,bank,77,1);rs_drop(cursor);'
            program += begin_stream(10)+next_stream(0)+begin_stream(123, 1, (100, 100))+next_stream(3)
            program += begin_stream(11, 4, (2, 6))+next_stream(2)+begin_stream(0)+next_stream(0)
            program += 'rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.events(actual, events)
            batches = self.rows(actual, BATCH)
            self.assertTrue(all(row["before_cursor_available"] == row["after_cursor_available"] == "1" for row in batches))
            self.assertEqual(batches[1]["stop"], "no_eligible")
            self.assertEqual((batches[2]["no_preserving_proposals"], batches[2]["materialized"], batches[2]["rng_draws"]), ("2", "0", "0"))
            verified(actual)

    def test_stale_guard_precedes_zero(self):
        data, seed = literal.fixture(), REFERENCE["seed"]
        ref = StreamReference(data)
        first = ref.begin(seed, 1, data["band"])
        external = literal.model(data, seed, 1, 1)
        ref.external(external)
        guarded = ref.next(0)
        self.assertEqual(guarded["stop"], "stale")
        with tempfile.TemporaryDirectory(prefix="ogi-stream-stale-") as directory:
            root = Path(directory)
            forbidden = root/"forbidden.bank"
            program = begin_bank(input_file(root, data), data)+begin_stream(seed)+direct(seed, 1)
            program += next_stream(0)+f'rs_part_bank_checkpoint(bank,"{forbidden}");'
            actual = invoke(program)
            self.failed(actual)
            self.events(actual, [first, guarded])
            self.batches(actual, DIRECT, [external])
            self.assertFalse(forbidden.exists())
            self.assertFalse(self.rows(actual, BATCH))
            verified(actual)

    def test_explicit_reset_after_growth_and_duplicate_readonly_current(self):
        data, seed = literal.fixture(), REFERENCE["seed"]
        ref = StreamReference(data)
        events = [ref.begin(seed, 1, data["band"])]
        external = literal.model(data, seed, 1, 1)
        ref.external(external)
        events.append(ref.begin(external["next_rng_state"], 1, data["band"]))
        events.append(ref.next(1))
        duplicate = literal.model(data, seed, 2, 1, contributors=ref.sources)
        self.assertEqual(duplicate["sources_published"], 0)
        ref.external(duplicate)
        events.extend((ref.next(0), ref.next(0)))
        with tempfile.TemporaryDirectory(prefix="ogi-stream-reset-current-") as directory:
            root = Path(directory)
            saved = root/"current.bank"
            program = begin_bank(input_file(root, data), data)+begin_stream(seed)+direct(seed, 1)
            program += begin_stream(external["next_rng_state"])+next_stream(1)+direct(seed, 2)
            program += 'rs_chart_bounds(readonly,bank,6,6);rs_drop(readonly);'+next_stream(0)+next_stream(0)
            program += f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.events(actual, events)
            self.batches(actual, DIRECT, [external, duplicate])
            literal.held().verify_bank(saved.read_bytes(), data, ref.sources, "partitioned")
            verified(actual)

    def test_default_and_PRIMARY_restores_are_unconfigured(self):
        data = literal.fixture()
        ref = StreamReference(data)
        events = [ref.begin(55, 1, data["band"]), ref.next(0)]
        with tempfile.TemporaryDirectory(prefix="ogi-stream-not-serialized-") as directory:
            root = Path(directory)
            family, primary = root/"family.bank", root/"PRIMARY.bank"
            program = begin_bank(input_file(root, data), data)+'rs_part_bank_round(cursor,bank,77,1);rs_drop(cursor);'
            program += begin_stream(55)+next_stream(0)
            program += f'rs_part_bank_checkpoint(bank,"{family}");rs_part_bank_checkpoint(bank,"{primary}",continuation);rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.events(actual, events)
            literal.held().verify_bank(family.read_bytes(), data, (data["tree"],), "partitioned")
            saved_primary = continuation.decode(primary.read_bytes())
            self.assertEqual(saved_primary["version"], 3)
            self.assertIsNotNone(saved_primary["cursor"])
            self.assertEqual(continuation.legacy_bytes(primary.read_bytes()), family.read_bytes())
            verified(actual)
            for label, path in (("default", family), ("PRIMARY", primary)):
                with self.subTest(format=label):
                    fresh = StreamReference(data)
                    forbidden = root/(label+"-forbidden.bank")
                    program = f'rs_part_bank_restore(bank,"{path}");'+next_stream(0)
                    program += f'rs_part_bank_checkpoint(bank,"{forbidden}");'
                    restored = invoke(program)
                    self.failed(restored)
                    self.events(restored, [fresh.next(0)])
                    self.assertFalse(self.rows(restored, BATCH))
                    self.assertFalse(forbidden.exists())
                    verified(restored)

    def test_malformed_checked_policy_and_actual_censor_prefixes(self):
        data = literal.fixture()
        with tempfile.TemporaryDirectory(prefix="ogi-stream-negative-") as directory:
            root = Path(directory)
            prefix = begin_bank(input_file(root, data), data)+begin_stream(19)
            cases = [("begin-short", BEGIN+'(bank,1,1,6);', ()),
                     ("begin-long", BEGIN+'(bank,1,1,6,6,6);', ()),
                     ("begin-expression", BEGIN+'(bank,1+,1,6,6);', ()),
                     ("begin-zero-draws", BEGIN+'(bank,1,0,6,6);', ()),
                     ("begin-large-draws", BEGIN+'(bank,1,65,6,6);', ()),
                     ("begin-zero-band", BEGIN+'(bank,1,1,0,6);', ()),
                     ("begin-inverted-band", BEGIN+'(bank,1,1,6,5);', ()),
                     ("next-short", NEXT+'(bank);', ()),
                     ("next-long", NEXT+'(bank,1,1);', ()),
                     ("next-expression", NEXT+'(bank,1+);', ()),
                     ("next-unknown", NEXT+'(absent,0);', ()),
                     ("next-work-cap", NEXT+'(bank,1);', ("--max-node-site-work", "1")),
                     ("next-output-cap", NEXT+'(bank,1);', ("--output-bytes", "1"))]
            for label, query, flags in cases:
                with self.subTest(case=label):
                    forbidden = root/(label+"-forbidden.bank")
                    actual = invoke(prefix+query+f'rs_part_bank_checkpoint(bank,"{forbidden}");', flags)
                    self.failed(actual)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob(forbidden.name+".tmp.*")), [])
                    tops = self.rows(actual, BEGIN)+self.rows(actual, NEXT)
                    for row in tops:
                        if row["completed"] == "0":
                            self.assertEqual(row["stream_committed"], "0")
                            for key in ("configured", "rng", "draws", "min_leaves", "max_leaves", "basis_version"):
                                self.assertEqual(row["before_stream_"+key], row["after_stream_"+key], (key, row))
                    CENSORS.append(dict(case=label, bank_begun=bool(self.rows(actual, "rs_part_bank_begin")),
                                        begin_reports=len(self.rows(actual, BEGIN)), next_reports=len(self.rows(actual, NEXT)),
                                        delegated_batch_reports=len(self.rows(actual, BATCH)),
                                        locus_rows=len(self.rows(actual, BATCH+"_locus")),
                                        proposal_rows=len(self.rows(actual, BATCH+"_proposal")),
                                        domain_rows=len(self.rows(actual, BATCH+"_domain"))))
                    verified(actual)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        REFERENCE = structural_reference()
        print(json.dumps({"case": "accumulation-stream-independent-reference", **REFERENCE}, sort_keys=True), flush=True)
        result = unittest.main(argv=[sys.argv[0]], exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == CLI_RETURNED == len(CLI_VERIFIED) == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps(dict(case="part-bank-accumulation-stream-cli", actual_cli_calls=CLI_CALLS,
                              actual_cli_returned=CLI_RETURNED, actual_cli_verified=len(CLI_VERIFIED),
                              expected_cli_calls=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              reference=REFERENCE, actual_censor_prefixes=CENSORS), sort_keys=True), flush=True)
    sys.exit(status)
