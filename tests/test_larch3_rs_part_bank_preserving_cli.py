#!/usr/bin/env python3
"""Preserving pair law, complete empty outcomes, atomic bank and owned output.

Only ROOT executes this source. Expected pairs/counts/raw ordinals come from
ordinary whole-tree transforms in the independent literal HOST oracle.
"""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_preserving_oracle as literal


MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64*MIB), "--aggregate-bytes", str(512*MIB),
          "--controller-bytes", str(32*MIB), "--score-bytes", str(16*MIB),
          "--output-bytes", str(16*MIB), "--merge-bytes", str(32*MIB),
          "--seed-bytes", str(16*MIB), "--working-bytes", str(16*MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
TAG = "rs_part_bank_accumulate_preserving"
CALL_MATRIX = {"persistence_continuation_fresh_reload_two_backends": 6,
               "strict_fallback_and_partitioned_policy": 1,
               "held_unrestricted_strict_failure_control": 1,
               "nested_preserving_vs_unrestricted": 1,
               "zero_noeligible_and_complete_preserving_empty": 1,
               "grammar_and_early_censors": 10}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = CLI_RETURNED = 0
CLI_VERIFIED = set()
CENSORS = []
ORACLE_REPORT = None


def invoke(program, flags=()):
    global CLI_CALLS, CLI_RETURNED
    CLI_CALLS += 1
    print(f"bank_preserving_cli_attempt={CLI_CALLS}", flush=True)
    actual = subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=program,
                            text=True, capture_output=True, timeout=90)
    actual.cli_attempt = CLI_CALLS
    CLI_RETURNED += 1
    print(f"bank_preserving_cli_returned={actual.cli_attempt} exit={actual.returncode}", flush=True)
    return actual


def verified(actual):
    assert actual.cli_attempt not in CLI_VERIFIED
    CLI_VERIFIED.add(actual.cli_attempt)
    print(f"bank_preserving_cli_verified={actual.cli_attempt}", flush=True)


def load(path, name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def input_file(root, data):
    # Input and every owned output use distinct exclusive-publication paths.
    path = root/(data["kind"]+"-input.pb")
    path.write_bytes(literal.held().whole.wire.encode(data["tree"], data["masks"]))
    return path


def begin(path, data, mode="partitioned"):
    policy = ",partitioned" if mode == "partitioned" else ""
    return load(path, "carrier") + f'rs_part_bank_begin(bank,carrier,clade("{data["anchor"]}",{data["primary_size"]}){policy});rs_drop(carrier);'


def accumulate(seed, loci, draws, band, preserving=True):
    command = TAG if preserving else "rs_part_bank_accumulate"
    return f'{command}(bank,{seed},{loci},{draws},{band[0]},{band[1]});'


class PreservingCli(unittest.TestCase):
    @staticmethod
    def rows(actual, tag, name="bank"):
        prefix = tag+" "+(name+" " if name is not None else "")
        rows = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                fields = [word.split("=", 1) for word in line.split() if "=" in word]
                if len(fields) != len({key for key, _ in fields}):
                    raise AssertionError("duplicate protocol key: "+line)
                rows.append(dict(fields))
        return rows

    def one(self, actual, tag, name="bank"):
        rows = self.rows(actual, tag, name)
        self.assertEqual(len(rows), 1, actual.stdout+actual.stderr)
        return rows[0]

    def empty(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        inventory = self.rows(actual, "objects", None)[-1]
        for key in ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes"):
            self.assertEqual(inventory[key], "0", (key, inventory))

    def failure(self, actual):
        self.assertEqual(actual.returncode, 1, actual.stdout+actual.stderr)
        self.assertTrue(actual.stderr)
        for forbidden in ("ownership imbalance", "AddressSanitizer", "LeakSanitizer", "runtime error:"):
            self.assertNotIn(forbidden, actual.stderr)

    def scores(self, actual, values):
        self.assertEqual([(int(row["total"]), int(row["ua"]))
                          for row in self.rows(actual, "rs_score", None)], values)

    def batches(self, actual, models):
        summaries = self.rows(actual, TAG)
        loci = self.rows(actual, TAG+"_locus")
        proposals = self.rows(actual, TAG+"_proposal")
        domains = self.rows(actual, TAG+"_domain")
        self.assertEqual(len(summaries), len(models), actual.stdout+actual.stderr)
        locus_at = proposal_at = domain_at = 0
        for row, truth in zip(summaries, models):
            local_loci = loci[locus_at:locus_at+len(truth["loci"])]
            local_proposals = proposals[proposal_at:proposal_at+len(truth["proposals"])]
            local_domains = domains[domain_at:domain_at+len(truth["domains"])]
            locus_at += len(truth["loci"])
            proposal_at += len(truth["proposals"])
            domain_at += len(truth["domains"])
            product = truth["max_loci"]*truth["draws"]
            expected = dict(scope="fixed_carrier_same_band_sampled_accumulation", bound_authority="none",
                            proposal_law="uniform_preferred_child_preserving_pairs",
                            protected_primary_policy="anchor_and_children" if truth["mode"] == "strict" else "anchor",
                            status="complete", stop=truth["stop"],
                            min_leaves=truth["band"][0], max_leaves=truth["band"][1],
                            max_loci=truth["max_loci"], draws_per_locus=truth["draws"],
                            requested_proposals_available=int(product <= literal.MASK64),
                            before_version=len(truth["before"]), after_version=len(truth["after"]),
                            before_donors=len(truth["before"])-1, after_donors=len(truth["after"])-1,
                            before_primary_derivations=truth["initial_primary"], after_primary_derivations=truth["final_primary"],
                            loci_attempted=len(truth["loci"]), loci_completed=truth["loci_completed"],
                            draws_attempted=len(truth["proposals"]), proposals_completed=truth["proposals_completed"],
                            materialized=truth["materialized"], admissible=truth["admissible"], rejected=truth["rejected"],
                            duplicates=truth["duplicates"], sources_staged=truth["sources_staged"],
                            sources_published=truth["sources_published"], primary_changes=truth["primary_changes"],
                            source_added=int(truth["sources_published"] > 0),
                            primary_changed=int(truth["initial_primary"] != truth["final_primary"]),
                            initial_rng_state=truth["seed"], attempted_rng_state=truth["attempted_rng_state"],
                            next_rng_state=truth["next_rng_state"], next_rng_available=int(truth["completed"]),
                            rng_draws=truth["rng_draws"], attempted=1, completed=1, published=int(truth["published"]),
                            no_eligible_loci=int(truth["stop"] == "no_eligible"), cancelled=0,
                            no_preserving_proposals=truth["no_preserving_proposals"],
                            locus_rows=len(truth["loci"]), proposal_rows=len(truth["proposals"]),
                            preserving_rows=len(truth["domains"]), trace_completed=1)
            if product <= literal.MASK64:
                expected["requested_proposals"] = product
            for key, value in expected.items():
                self.assertEqual(row[key], str(value), (key, row))
            for first, last in (("before_anchor", "after_anchor"), ("before_cursor_available", "after_cursor_available"),
                                ("before_cursor_next_rng", "after_cursor_next_rng"), ("before_lineage_rounds", "after_lineage_rounds")):
                self.assertEqual(row[first], row[last], (first, row))
            self.assertEqual(len(local_loci), len(truth["loci"]))
            for observed, wanted in zip(local_loci, truth["loci"]):
                for key, value in wanted.items():
                    self.assertEqual(observed[key], str(int(value)), (key, observed))
                self.assertGreater(int(observed["selection_work"]), 0)
            self.assertEqual(len(local_proposals), len(truth["proposals"]))
            for observed, wanted in zip(local_proposals, truth["proposals"]):
                for key, value in wanted.items():
                    if key != "tree":
                        self.assertEqual(observed[key], str(int(value)), (key, observed))
                self.assertGreater(int(observed["generation_work"]), 0)
                if wanted["materialized"]:
                    self.assertGreater(int(observed["inspection_work"]), 0)
                for forbidden in ("total", "ua", "score", "verified", "upper_bound", "winner"):
                    self.assertNotIn(forbidden, observed)
            self.assertEqual(len(local_domains), len(truth["domains"]))
            for observed, wanted, proposal in zip(local_domains, truth["domains"], local_proposals):
                for key, value in wanted.items():
                    self.assertEqual(observed[key], str(int(value)), (key, observed))
                self.assertEqual(int(observed["accepted_pairs"]), wanted["preserving0"]+wanted["preserving1"])
                self.assertGreaterEqual(int(observed["tested_pairs"]), wanted["raw0"]+wanted["raw1"])
                self.assertLessEqual(int(observed["count_work_subset"]), int(proposal["generation_work"]))
                self.assertLessEqual(int(observed["select_work_subset"]), int(proposal["generation_work"]))
                self.assertLessEqual(int(observed["filter_work_subset"]), int(proposal["generation_work"]))
            self.assertEqual(int(row["rng_draws"]), sum(int(x["rng_draws"]) for x in local_loci))
            self.assertEqual(int(row["selection_work"]), sum(int(x["selection_work"]) for x in local_loci))
            for total, part in (("proposal_work", "generation_work"), ("inspection_work", "inspection_work"), ("stage_work", "stage_work")):
                self.assertEqual(int(row[total]), sum(int(x[part]) for x in local_proposals))
            base_work = sum(int(row[key]) for key in
                            ("control_work", "selection_work", "proposal_work", "inspection_work", "stage_work"))
            self.assertEqual(int(row["accumulation_work_subset"]), base_work)
            self.assertEqual(int(row["work"]), base_work+int(row["collection_work"])+int(row["protection_work"]))
            self.assertEqual(int(row["trace_copy_bytes"]), int(row["accumulation_trace_copy_bytes_subset"])+
                             int(row["preserving_trace_copy_bytes_subset"]))
            if truth["prepared"]:
                self.assertEqual((row["collection_completed"], row["protection_completed"], row["protection_pinned"]), ("1", "1", "1"))
                self.assertEqual(int(row["common_ports"]), len(truth["common"]))
                self.assertEqual(int(row["protected_unique"]), len(set(truth["protected"])))
                self.assertGreaterEqual(int(row["protected_requested"]), len(set(truth["protected"])))
                # External donor roster is distinct from native backing maps and primary pins.
                self.assertEqual(int(row["collection_external_sources"]), len(truth["before"])-1)
                self.assertEqual(int(row["collection_compatibility_checks"]), len(truth["before"])-1)
            else:
                for key in ("collection_work", "protection_work", "collection_completed", "protection_completed", "protection_pinned"):
                    self.assertEqual(row[key], "0", (key, row))
            for forbidden in ("total", "ua", "score", "upper_bound", "lower_bound", "winner", "optimal"):
                self.assertNotIn(forbidden, row)
        self.assertEqual((locus_at, proposal_at, domain_at), (len(loci), len(proposals), len(domains)))

    def optimizer(self, actual, data, contributors):
        old = literal.held()
        truth = old.search.run(old.Family(data, contributors), 10000, 64)
        row = self.one(actual, "rs_chart_optimize", "owned")
        value = truth["verification"]
        expected = dict(status="complete", outcome="complete", completed="1", optimal="1", verified="1",
                        witness_verified="1", stop=truth["stop"], total=str(value["total"]), ua=str(value["ua"]),
                        lower_bound=str(value["total"]), upper_bound=str(value["total"]), bank_donors=str(len(contributors)-1))
        for key, wanted in expected.items():
            self.assertEqual(row[key], wanted, (key, row))
        return truth

    def point(self, path, data, truth):
        whole = literal.held().whole
        tree, masks = whole.wire.decode(path.read_bytes())
        self.assertEqual((tree, masks), (truth["tree"], data["masks"]))
        self.assertEqual(whole.score(tree, masks), truth["verification"])

    def test_persistence_continuation_and_owned_reload(self):
        data, seed = literal.fixture(), ORACLE_REPORT["structural_seeds"]["single"]
        for mode, backend in (("strict", "chain"), ("partitioned", "cdra")):
            with self.subTest(mode=mode, backend=backend), tempfile.TemporaryDirectory(prefix="ogi-preserving-stream-") as directory:
                root = Path(directory)
                path = input_file(root, data)
                joint = literal.model(data, seed, 2, 1, mode)
                duplicate = literal.model(data, seed, 2, 1, mode, contributors=joint["after"])
                prefix = literal.model(data, seed, 1, 1, mode)
                tail = literal.model(data, prefix["next_rng_state"], 1, 1, mode, contributors=prefix["after"])
                saved, partial, again = root/"joint.bank", root/"prefix.bank", root/"continued.bank"
                first, second = root/"joint-owned.pb", root/"continued-owned.pb"
                program = begin(path, data, mode)
                program += f'const seed={seed};const loci=1+1;const draws=0+1;const lo=3+3;const hi=lo+0;'
                program += TAG+'(bank,seed+0,loci+0,draws+0,lo+0,hi+0);'
                program += accumulate(seed, 2, 1, data["band"])
                program += f'rs_part_bank_checkpoint(bank,"{saved}");rs_chart_optimize(owned,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(owned);rs_checkpoint(owned,"{first}");rs_drop(owned);'
                program += begin(path, data, mode)+accumulate(seed, 1, 1, data["band"])
                program += f'rs_part_bank_checkpoint(bank,"{partial}");rs_part_bank_retire(bank);objects;'
                produced = invoke(program, ("--storage", backend))
                self.empty(produced)
                self.batches(produced, (joint, duplicate, prefix))
                truth = self.optimizer(produced, data, joint["after"])
                objective = truth["verification"]
                self.scores(produced, [(objective["total"], objective["ua"])])
                self.point(first, data, truth)
                literal.held().verify_bank(saved.read_bytes(), data, joint["after"], mode)
                literal.held().verify_bank(partial.read_bytes(), data, prefix["after"], mode)
                verified(produced)
                program = f'rs_part_bank_restore(bank,"{partial}");'+accumulate(prefix["next_rng_state"], 1, 1, data["band"])
                program += f'rs_part_bank_checkpoint(bank,"{again}");rs_chart_optimize(owned,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(owned);rs_checkpoint(owned,"{second}");rs_drop(owned);objects;'
                continued = invoke(program, ("--storage", backend))
                self.empty(continued)
                self.batches(continued, (tail,))
                tail_truth = self.optimizer(continued, data, tail["after"])
                self.point(second, data, tail_truth)
                self.scores(continued, [(tail_truth["verification"]["total"], tail_truth["verification"]["ua"])])
                self.assertEqual(again.read_bytes(), saved.read_bytes())
                literal.held().verify_bank(again.read_bytes(), data, tail["after"], mode)
                verified(continued)
                fresh = invoke(load(first, "one")+'rs_score(one);rs_drop(one);'+
                               load(second, "two")+'rs_score(two);rs_drop(two);objects;', ("--storage", backend))
                self.empty(fresh)
                self.scores(fresh, [(objective["total"], objective["ua"])]*2)
                verified(fresh)

    def test_strict_fallback_and_partitioned_primary_policy(self):
        data = literal.fixture("tiny")
        with tempfile.TemporaryDirectory(prefix="ogi-preserving-policies-") as directory:
            root = Path(directory)
            path = input_file(root, data)
            models = [literal.model(data, 0, 1, 1, mode) for mode in ("strict", "partitioned")]
            self.assertEqual(models[0]["domains"][0]["preserving0"], 0)
            self.assertEqual(models[0]["proposals"][0]["slot"], 1)
            self.assertFalse(models[0]["primary_changes"])
            self.assertGreater(models[1]["primary_changes"], 0)
            program = ""
            paths = []
            for mode in ("strict", "partitioned"):
                saved = root/(mode+".bank")
                paths.append(saved)
                program += begin(path, data, mode)+accumulate(0, 1, 1, data["band"])
                program += f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);'
            actual = invoke(program+'objects;')
            self.empty(actual)
            self.batches(actual, models)
            for mode, model, path in zip(("strict", "partitioned"), models, paths):
                literal.held().verify_bank(path.read_bytes(), data, model["after"], mode)
            verified(actual)

    def test_held_unrestricted_strict_control(self):
        data = literal.fixture("tiny")
        truth = literal.held().model(data, 0, 1, 1, "strict")
        self.assertFalse(truth["completed"])
        with tempfile.TemporaryDirectory(prefix="ogi-preserving-old-control-") as directory:
            root = Path(directory)
            before, forbidden = root/"before.bank", root/"forbidden.bank"
            program = begin(input_file(root, data), data, "strict")+f'rs_part_bank_checkpoint(bank,"{before}");'
            program += accumulate(0, 1, 1, data["band"], preserving=False)+f'rs_part_bank_checkpoint(bank,"{forbidden}");'
            actual = invoke(program)
            self.failure(actual)
            row = self.one(actual, "rs_part_bank_accumulate")
            self.assertEqual((row["completed"], row["published"], row["next_rng_available"]), ("0", "0", "0"))
            self.assertEqual(row["after_version"], row["before_version"])
            self.assertFalse(forbidden.exists())
            self.assertFalse(self.rows(actual, TAG))
            literal.held().verify_bank(before.read_bytes(), data, (data["tree"],), "strict")
            verified(actual)

    def test_nested_preserving_and_held_rejection(self):
        data, seed = literal.fixture("reject"), ORACLE_REPORT["structural_seeds"]["nested"]
        truth = literal.model(data, seed, 1, 2)
        old_truth = literal.held().model(data, seed, 1, 2)
        self.assertEqual((truth["rejected"], old_truth["rejected"]), (0, 1))
        with tempfile.TemporaryDirectory(prefix="ogi-preserving-nested-") as directory:
            root = Path(directory)
            path = input_file(root, data)
            saved, point = root/"preserving.bank", root/"nested-owned.pb"
            program = begin(path, data)+accumulate(seed, 1, 2, data["band"])
            program += f'rs_part_bank_checkpoint(bank,"{saved}");rs_chart_optimize(owned,bank,6,14,10000,64);rs_part_bank_retire(bank);'
            program += f'rs_score(owned);rs_checkpoint(owned,"{point}");rs_drop(owned);'
            program += begin(path, data)+accumulate(seed, 1, 2, data["band"], preserving=False)+'rs_part_bank_retire(bank);objects;'
            actual = invoke(program, ("--storage", "cdra"))
            self.empty(actual)
            self.batches(actual, (truth,))
            self.assertEqual(self.one(actual, "rs_part_bank_accumulate")["rejected"], "1")
            literal.held().verify_bank(saved.read_bytes(), data, truth["after"], "partitioned")
            optimum = self.optimizer(actual, data, truth["after"])
            self.point(point, data, optimum)
            self.scores(actual, [(optimum["verification"]["total"], optimum["verification"]["ua"])])
            verified(actual)

    def test_zero_noeligible_and_complete_preserving_empty(self):
        data = literal.fixture("tiny")
        models = [literal.model(data, 123, 0, 1), literal.model(data, 123, 3, 1, band=(100, 100)),
                  literal.model(data, 11, 2, 4, band=(2, 6))]
        with tempfile.TemporaryDirectory(prefix="ogi-preserving-empty-") as directory:
            root = Path(directory)
            program = begin(input_file(root, data), data)
            program += accumulate(123, 0, 1, (6, 6))+accumulate(123, 3, 1, (100, 100))
            program += accumulate(11, 2, 4, (2, 6))+'rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.batches(actual, models)
            last = self.rows(actual, TAG)[-1]
            self.assertEqual((last["stop"], last["completed"], last["no_eligible_loci"]), ("locus_limit", "1", "0"))
            self.assertEqual((last["materialized"], last["no_preserving_proposals"], last["rng_draws"]), ("0", "2", "0"))
            verified(actual)

    def test_grammar_and_actual_reached_censor_prefix(self):
        data = literal.fixture()
        with tempfile.TemporaryDirectory(prefix="ogi-preserving-censors-") as directory:
            root = Path(directory)
            prefix = begin(input_file(root, data), data)
            cases = [("short", TAG+'(bank,1,2,1,6);', ()),
                     ("long", TAG+'(bank,1,2,1,6,6,6);', ()),
                     ("expression", TAG+'(bank,1+,2,1,6,6);', ()),
                     ("zero-draws", TAG+'(bank,1,2,0,6,6);', ()),
                     ("large-draws", TAG+'(bank,1,2,65,6,6);', ()),
                     ("zero-band", TAG+'(bank,1,2,1,0,6);', ()),
                     ("inverted-band", TAG+'(bank,1,2,1,6,5);', ()),
                     ("unknown", TAG+'(absent,1,2,1,6,6);', ()),
                     ("work-cap", TAG+'(bank,1,2,1,6,6);', ("--max-node-site-work", "1")),
                     ("output-cap", TAG+'(bank,1,2,1,6,6);', ("--output-bytes", "1"))]
            for label, query, flags in cases:
                with self.subTest(case=label):
                    forbidden = root/(label+"-forbidden.bank")
                    actual = invoke(prefix+query+f'rs_part_bank_checkpoint(bank,"{forbidden}");', flags)
                    self.failure(actual)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob(forbidden.name+".tmp.*")), [])
                    reports = self.rows(actual, TAG)
                    for row in reports:
                        self.assertEqual((row["completed"], row["published"], row["next_rng_available"]), ("0", "0", "0"))
                    CENSORS.append({"case": label, "bank_begun": bool(self.rows(actual, "rs_part_bank_begin")),
                                    "batch_reports": len(reports), "locus_rows": len(self.rows(actual, TAG+"_locus")),
                                    "proposal_rows": len(self.rows(actual, TAG+"_proposal")),
                                    "preserving_rows": len(self.rows(actual, TAG+"_domain"))})
                    verified(actual)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        ORACLE_REPORT = literal.verify_full()
        print(json.dumps({"case": "preserving-independent-structural-choices", **ORACLE_REPORT}, sort_keys=True), flush=True)
        result = unittest.main(argv=[sys.argv[0]], exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == CLI_RETURNED == len(CLI_VERIFIED) == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps({"case": "part-bank-preserving-cli", "actual_cli_calls": CLI_CALLS,
                          "actual_cli_returned": CLI_RETURNED, "actual_cli_verified": len(CLI_VERIFIED),
                          "expected_cli_calls": EXPECTED_CLI_CALLS, "call_matrix": CALL_MATRIX,
                          "structural_oracle": ORACLE_REPORT, "censor_prefixes": CENSORS}, sort_keys=True), flush=True)
    sys.exit(status)
