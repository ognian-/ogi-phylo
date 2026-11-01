#!/usr/bin/env python3
"""Authored sampled-locus command checked against independent complete trees."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_sampled_round_oracle as oracle

fixed = oracle.fixed
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(64 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(32 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "2")
CALL_MATRIX = {"strict_sampled_rejection_fresh_reload_explicit_control": 6,
               "unequal_loci_are_unweighted": 2,
               "singleton_zero_selection_draws_and_neutral_retention": 2,
               "no_eligible_preserves_namespace_and_observations": 2,
               "submission_syntax_rejects_before_effects": 8,
               "runtime_band_draw_name_and_existing_bank_rejections": 8,
               "one_cumulative_sampled_work_cap": 3}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0


def load(path, target="carrier"):
    return f'load(raw,"{path}");rs_fold_input({target},raw);drop(raw);'


def command(seed, minimum=6, maximum=6, destination="out", bank="bank", draws=2):
    return f'rs_sampled_round({destination},{bank},carrier,{seed},{draws},{minimum},{maximum});'


class RsSampledRoundCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="sampled-round-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS,
                              call_matrix=CALL_MATRIX), sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def rows(self, actual, prefix, unique=False):
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                entries = [word.split("=", 1) for word in line.split() if "=" in word]
                if unique:
                    self.assertEqual(len(entries), len({key for key, _ in entries}), line)
                result.append(dict(entries))
        return result

    def one(self, actual, prefix, unique=False):
        rows = self.rows(actual, prefix, unique)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def success(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)

    def empty(self, actual):
        row = self.rows(actual, "objects ")[-1]
        fields = ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes")
        self.assertEqual(tuple(row[key] for key in fields), ("0",) * len(fields), actual.stdout)

    def score(self, actual, name, value):
        row = self.one(actual, f"rs_score {name} ")
        self.assertEqual((int(row["total"]), int(row["ua"])), value[:2], actual.stdout)

    def inner_fields(self, row, predicted, domain):
        _, patterns, _ = fixed.columns(domain)
        expected = dict(topology_mode="partitioned", before_version="1",
                        bank_version=str(predicted["version"]), donor_count=str(len(predicted["donors"])),
                        partition_count="1", left_options=str(len(predicted["options"][0])),
                        right_options=str(len(predicted["options"][1])),
                        derivations=str(len(predicted["displays"])), classes=str(len(patterns)),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                        seed=str(predicted["initial_rng_state"]),
                        initial_rng_state=str(predicted["initial_rng_state"]),
                        final_rng_state=str(predicted["final_rng_state"]), rng_draws=str(predicted["rng_draws"]),
                        round_seed_total=str(predicted["seed_total"]), round_seed_ua=str(predicted["seed_ua"]),
                        round_seed_verified="1", total=str(predicted["total"]), ua=str(predicted["ua"]),
                        verified_total=str(predicted["total"]), verified_ua=str(predicted["ua"]),
                        seed_total=str(fixed.score(predicted["carrier"], domain)[0]),
                        seed_ua=str(fixed.score(predicted["carrier"], domain)[1]),
                        draws_requested="2", draws_attempted=str(len(predicted["trace"])),
                        proposals_completed=str(len(predicted["trace"])),
                        proposals_retained=str(predicted["retained"]), duplicates=str(predicted["duplicates"]),
                        eligible_left_moves=str(predicted["eligible"][0]),
                        eligible_right_moves=str(predicted["eligible"][1]),
                        selected_derivation=str(predicted["selected"]), scoped_optimal="1", bnb="1",
                        enriched=str(int(bool(predicted["retained"]))), adopted=str(predicted["adopted"]),
                        context_rebuilt=str(predicted["adopted"]), completed="1", published="1",
                        query_current_bytes="0")
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(predicted["displays"]))
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                         ("seed_work", "proposal_work", "enrichment_work", "probe_work", "rebase_work", "final_work", "control_work")))
        for field, compare in (("proposal_better", lambda value: value < predicted["seed_total"]),
                               ("proposal_ties", lambda value: value == predicted["seed_total"]),
                               ("proposal_worse", lambda value: value > predicted["seed_total"])):
            self.assertEqual(int(row[field]), sum(compare(item["total"]) for item in predicted["trace"]))
        for index, proposal in enumerate(predicted["trace"]):
            for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state",
                        "rng_draws", "total", "ua", "retained"):
                self.assertEqual(int(row[f"proposal{index}_{key}"]), proposal[key], key)
            self.assertGreater(int(row[f"proposal{index}_work"]), 0)
        self.assertGreater(int(row["output_current_bytes"]), 0)

    def sampled_fields(self, row, predicted, domain, seed, minimum, maximum):
        selection, result = predicted["selection"], predicted["round"]
        selected = selection["selected"]
        _, patterns, _ = fixed.columns(domain)
        expected = dict(status="complete" if result is not None else "no_eligible",
                        scope="uniform_eligible_locus_round",
                        locus_domain="proper_in_band_both_children_at_least3",
                        sampled_seed=str(seed), sampled_initial_rng_state=str(seed),
                        sampled_final_rng_state=str(predicted["final_rng_state"]),
                        sampled_rng_draws=str(predicted["rng_draws"]),
                        locus_min_leaves=str(minimum), locus_max_leaves=str(maximum),
                        eligible_loci=str(len(selection["eligible"])),
                        selected_locus_ordinal=str(selection["ordinal"]),
                        selected_locus_form=str(selected["cut"] if selected else oracle.MASK64),
                        selected_locus_leaves=str(selected["part_leaves"] if selected else 0),
                        selected_left_leaves=str(selected["child_leaves"][0] if selected else 0),
                        selected_right_leaves=str(selected["child_leaves"][1] if selected else 0),
                        locus_initial_rng_state=str(seed), locus_final_rng_state=str(selection["final_rng_state"]),
                        locus_rng_draws=str(selection["rng_draws"]), locus_classes=str(len(patterns)),
                        locus_sites=str(len(domain[0])), locus_logical_leaves=str(len(domain[2])),
                        locus_prepared="1", locus_completed="1", locus_selected=str(int(selected is not None)),
                        no_eligible_loci=str(int(selected is None)), sampled_completed="1",
                        sampled_published=str(int(selected is not None)))
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertEqual(int(row["sampled_work"]), sum(int(row[key]) for key in
                         ("locus_work", "member_binding_work", "private_preparation_work", "sampled_round_work", "sampled_control_work")))
        # Selection also charges fixed validation/control work outside these
        # three measured regions.  RNG counts describe raw values, not all
        # work charged in the draw region.
        self.assertGreaterEqual(int(row["locus_work"]), sum(int(row[key]) for key in
                                ("locus_scan_work", "locus_draw_work", "locus_select_work")))
        self.assertGreaterEqual(int(row["locus_draw_work"]), selection["rng_draws"])
        self.assertGreater(int(row["locus_scan_work"]), 0)
        self.assertLessEqual(int(row["sampled_work"]), int(row["sampled_max_work"]))
        if result is None:
            for key in ("total", "ua", "verified_total", "round_seed_total", "bank_version", "handle"):
                self.assertNotIn(key, row)
            self.assertEqual(tuple(row[key] for key in
                                   ("member_binding_work", "private_preparation_work", "sampled_round_work")), ("0",) * 3)
        else:
            self.assertEqual(int(row["sampled_round_work"]), int(row["work"]))
            self.inner_fields(row, result, domain)

    def saved_fields(self, path, predicted, domain):
        selection, result = predicted["selection"], predicted["round"]
        saved = oracle.saved_bank(path)
        sources = (result["carrier"], *result["donors"])
        self.assertEqual(saved["header"][:4], (2, 1, result["version"], len(result["donors"])))
        self.assertEqual(saved["header"][4:7], (64, 64, 100000))
        _, patterns, _ = fixed.columns(domain)
        carrier_score = fixed.score(result["carrier"], domain)
        self.assertEqual(saved["header"][10:], (len(domain[2]), len(domain[0]), len(patterns),
                         len(result["options"][0]), len(result["options"][1]), *carrier_score[:2]))
        self.assertEqual(saved["frames"], tuple((source, domain) for source in sources))
        expected_normalizations = ((2 if result["adopted"] else 1,)
                                   + (2,) * result["retained"]
                                   + ((1,) if result["adopted"] else ()))
        self.assertEqual(saved["normalizations"], expected_normalizations)
        anchor = selection["selected"]["members"]
        selected = fixed.find(result["carrier"], anchor)
        self.assertEqual(saved["members"], tuple(tuple(sorted(group)) for group in
                         (anchor, *(fixed.members(child) for child in selected))))
        self.assertEqual(saved["rows"], ((len(fixed.members(selected[0])), len(fixed.members(selected[1])),
                         len(result["options"][0]), len(result["options"][1]), 0, len(result["displays"])),))
        self.assertEqual(saved["total"], len(result["displays"]))
        actual_sources = tuple(frame[0] for frame in saved["frames"])
        self.assertEqual(oracle.canonical_display_set(actual_sources[0], actual_sources[1:], anchor),
                         frozenset(result["displays"]))
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])

    def test_strict_sampled_rejection_fresh_reload_explicit_control(self):
        source, domain, seed = oracle.three_loci(), oracle.data(18, 6), oracle.REJECTION_SEED
        predicted = oracle.model(source, domain, seed, 2, 6, 6)
        selection, result = predicted["selection"], predicted["round"]
        self.assertEqual(tuple(item["cut"] for item in selection["eligible"]), (22, 27, 33))
        self.assertEqual((selection["ordinal"], selection["rng_draws"], selection["final_rng_state"]),
                         (1, 2, oracle.INCREMENT))
        self.assertEqual(selection["selected"]["members"], frozenset(map(oracle.name, range(6, 12))))
        self.assertEqual(result["eligible"], (6, 6))
        self.assertEqual(tuple(item["ordinal"] for item in result["trace"]), (0, 1))
        self.assertEqual(tuple((item["cut"], item["target"]) for item in result["trace"]), ((6, 8), (9, 26)))
        self.assertEqual(tuple(item["total"] for item in result["trace"]), (3, 3))
        self.assertEqual(tuple(value[:2] for value in result["values"]), ((4, 0), (3, 0), (3, 0), (2, 0)))
        self.assertEqual((result["total"], result["ua"], result["selected"], result["adopted"], result["version"]), (2, 0, 3, 1, 4))
        for display, value in zip(result["displays"], result["values"]):
            self.assertEqual(fixed.score_fitch(display, domain), value)
        wrong_reset = fixed.proposal_plan(source, selection["selected"]["members"], seed, 2)[1]
        self.assertNotEqual(tuple((item["cut"], item["target"]) for item in wrong_reset),
                            tuple((item["cut"], item["target"]) for item in result["trace"]))
        for backend in ("chain", "cdra"):
            with tempfile.TemporaryDirectory(prefix="ogi-sampled-strict-") as temporary:
                root = Path(temporary)
                original, bank, owned, fresh_owned = (root / name for name in ("source.pb", "saved.bank", "owned.pb", "fresh.pb"))
                original.write_bytes(fixed.encode(source, domain))
                sampled = (f'rs_sampled_round(out,bank,carrier,{seed}+0,1+1,2*3,3+3);'
                           if backend == "chain" else command(seed))
                actual = self.invoke(load(original) + sampled + 'rs_drop(carrier);'
                                     + f'rs_part_bank_checkpoint(bank,"{bank}");rs_part_bank_retire(bank);'
                                     + f'rs_score(out);rs_checkpoint(out,"{owned}");rs_drop(out);objects;', ("--storage", backend))
                self.success(actual)
                row = self.one(actual, "rs_sampled_round out ", unique=True)
                self.sampled_fields(row, predicted, domain, seed, 6, 6)
                self.score(actual, "out", (2, 0))
                self.empty(actual)
                self.saved_fields(bank, predicted, domain)
                self.assertEqual(fixed.checkpoint(owned), (result["carrier"], domain))
                reloaded = self.invoke(f'rs_part_bank_restore(restored,"{bank}");rs_part_bank_joint(resumed,restored);'
                                       + 'rs_part_bank_retire(restored);rs_score(resumed);'
                                       + f'rs_checkpoint(resumed,"{fresh_owned}");rs_drop(resumed);'
                                       + load(owned, "owned") + 'rs_score(owned);rs_drop(owned);objects;', ("--storage", backend))
                self.success(reloaded)
                joint = self.one(reloaded, "rs_part_bank_joint resumed ")
                self.assertEqual(tuple(joint[key] for key in ("topology_mode", "bank_version", "donor_count", "derivations", "total", "ua", "selected_derivation")),
                                 ("partitioned", "4", "3", "4", "2", "0", "0"))
                self.score(reloaded, "resumed", (2, 0))
                self.score(reloaded, "owned", (2, 0))
                self.empty(reloaded)
                decoded, observations = fixed.checkpoint(fresh_owned)
                self.assertEqual((decoded, observations), (result["carrier"], domain))
                self.assertEqual(fixed.score(decoded, observations)[:2], (2, 0))
                explicit = self.invoke(load(original)
                                       + f'rs_part_bank_begin(bank,carrier,clade("{oracle.name(6)}",6),partitioned);'
                                       + f'rs_part_bank_round(control,bank,{selection["final_rng_state"]},2);'
                                       + 'rs_drop(carrier);rs_part_bank_retire(bank);rs_score(control);rs_drop(control);objects;', ("--storage", backend))
                self.success(explicit)
                explicit_row = self.one(explicit, "rs_part_bank_round control ", unique=True)
                self.inner_fields(explicit_row, result, domain)
                self.score(explicit, "control", (2, 0))
                self.empty(explicit)

    def test_unequal_loci_are_unweighted(self):
        source, domain = oracle.unequal_loci(), oracle.data(14)
        eligible = oracle.eligible_loci(source, 6, 8)
        self.assertEqual(tuple(item["part_leaves"] for item in eligible), (6, 8))
        self.assertNotEqual(eligible[0]["pair_counts"], eligible[1]["pair_counts"])
        self.assertEqual((oracle.select(source, 0, 6, 8)["ordinal"], oracle.select(source, 2, 6, 8)["ordinal"]), (1, 0))
        for seed in (0, 2):
            predicted = oracle.model(source, domain, seed, 2, 6, 8)
            with tempfile.TemporaryDirectory(prefix="ogi-sampled-unequal-") as temporary:
                original = Path(temporary) / "source.pb"
                original.write_bytes(fixed.encode(source, domain))
                actual = self.invoke(load(original) + command(seed, 6, 8)
                                     + 'rs_drop(carrier);rs_part_bank_retire(bank);rs_score(out);rs_drop(out);objects;')
                self.success(actual)
                self.sampled_fields(self.one(actual, "rs_sampled_round out ", unique=True), predicted, domain, seed, 6, 8)
                self.score(actual, "out", (predicted["round"]["total"], predicted["round"]["ua"]))
                self.empty(actual)

    def test_singleton_zero_selection_draws_and_neutral_retention(self):
        source = oracle.singleton_locus()
        for backend, seed, neutral in (("chain", 0, False), ("cdra", oracle.MASK64, True)):
            domain = oracle.data(8, neutral=neutral)
            predicted = oracle.model(source, domain, seed, 2, 6, 6)
            self.assertEqual((len(predicted["selection"]["eligible"]), predicted["selection"]["rng_draws"],
                              predicted["selection"]["final_rng_state"]), (1, 0, seed))
            if neutral:
                self.assertEqual((predicted["round"]["adopted"], predicted["round"]["retained"],
                                  predicted["round"]["selected"], predicted["round"]["total"]), (0, 2, 0, 0))
            with tempfile.TemporaryDirectory(prefix="ogi-sampled-single-") as temporary:
                original = Path(temporary) / "source.pb"
                original.write_bytes(fixed.encode(source, domain))
                actual = self.invoke(load(original) + command(seed)
                                     + 'rs_drop(carrier);rs_part_bank_retire(bank);rs_score(out);rs_drop(out);objects;', ("--storage", backend))
                self.success(actual)
                self.sampled_fields(self.one(actual, "rs_sampled_round out ", unique=True), predicted, domain, seed, 6, 6)
                self.empty(actual)

    def test_no_eligible_preserves_namespace_and_observations(self):
        source, domain, seed = oracle.three_loci(), oracle.data(18, 6), oracle.REJECTION_SEED
        for minimum, maximum in ((5, 5), (18, 18)):
            predicted = oracle.model(source, domain, seed, 2, minimum, maximum)
            self.assertIsNone(predicted["round"])
            with tempfile.TemporaryDirectory(prefix="ogi-sampled-empty-") as temporary:
                root = Path(temporary)
                original, unchanged = root / "source.pb", root / "unchanged.pb"
                original.write_bytes(fixed.encode(source, domain))
                actual = self.invoke(load(original) + command(seed, minimum, maximum)
                                     + f'rs_checkpoint(carrier,"{unchanged}");rs_score(carrier);objects;'
                                     + command(seed) + 'rs_drop(carrier);rs_part_bank_retire(bank);rs_drop(out);objects;')
                self.success(actual)
                rows = self.rows(actual, "rs_sampled_round out ", unique=True)
                self.assertEqual(len(rows), 2)
                self.sampled_fields(rows[0], predicted, domain, seed, minimum, maximum)
                self.sampled_fields(rows[1], oracle.model(source, domain, seed, 2, 6, 6), domain, seed, 6, 6)
                self.assertEqual(fixed.checkpoint(unchanged), (source, domain))
                self.score(actual, "carrier", (4, 0))
                inventory = self.rows(actual, "objects ")[0]
                self.assertEqual(tuple(inventory[key] for key in ("graphs", "folds", "has_part_bank")), ("0", "1", "0"))
                self.empty(actual)

    def test_submission_syntax_rejects_before_effects(self):
        invalid = ('rs_sampled_round(out,b,source,0,2,6);',
                   'rs_sampled_round(out,b,source,0,2,6,6,6);',
                   'rs_sampled_round("out",b,source,0,2,6,6);',
                   'rs_sampled_round(out,"b",source,0,2,6,6);',
                   'rs_sampled_round(out,b,"source",0,2,6,6);',
                   'rs_sampled_round(out,b,source,18446744073709551616,2,6,6);',
                   'rs_sampled_round(out,b,source,0,2,6,18446744073709551616);',
                   'rs_sampled_round(out,b,source,0,2,6,1+);')
        with tempfile.TemporaryDirectory(prefix="ogi-sampled-syntax-") as temporary:
            script = Path(temporary) / "invalid.l3"
            for source in invalid:
                script.write_text("help;" + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertNotIn("ownership imbalance", actual.stderr)

    def test_runtime_band_draw_name_and_existing_bank_rejections(self):
        with tempfile.TemporaryDirectory(prefix="ogi-sampled-reject-") as temporary:
            original = Path(temporary) / "source.pb"
            original.write_bytes(fixed.encode(oracle.three_loci(), oracle.data(18, 6)))
            cases = ((command(0, draws=0), "draws must be1..64"),
                     (command(0, draws=65), "draws must be1..64"),
                     (command(0, draws=64), "source limit"),
                     (command(0, 0, 6), ""), (command(0, 6, 0), ""),
                     (command(0, 8, 6), ""),
                     (command(0, destination="bank"), "distinct valid"),
                     (f'rs_part_bank_begin(held,carrier,clade("{oracle.name(0)}",6),partitioned);'
                      + command(0), "empty bank namespace"))
            for tail, reason in cases:
                actual = self.invoke(load(original) + tail)
                self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                self.assertFalse(self.rows(actual, "rs_sampled_round "))
                if reason:
                    self.assertIn(reason, actual.stderr)
                self.assertNotIn("ownership imbalance", actual.stderr)

    def test_one_cumulative_sampled_work_cap(self):
        source, domain, seed = oracle.three_loci(), oracle.data(18, 6), oracle.REJECTION_SEED
        predicted = oracle.model(source, domain, seed, 2, 6, 6)
        with tempfile.TemporaryDirectory(prefix="ogi-sampled-work-") as temporary:
            root = Path(temporary)
            original, forbidden = root / "source.pb", root / "forbidden.pb"
            original.write_bytes(fixed.encode(source, domain))
            prefix = load(original) + command(seed)
            finish = 'rs_drop(carrier);rs_part_bank_retire(bank);rs_drop(out);objects;'
            baseline = self.invoke(prefix + finish)
            self.success(baseline)
            row = self.one(baseline, "rs_sampled_round out ", unique=True)
            self.sampled_fields(row, predicted, domain, seed, 6, 6)
            work = int(row["sampled_work"])
            self.assertGreater(work, 1)
            denied = self.invoke(prefix + f'rs_checkpoint(out,"{forbidden}");', ("--max-node-site-work", str(work - 1)))
            self.assertEqual(denied.returncode, 1, denied.stdout + denied.stderr)
            self.assertFalse(self.rows(denied, "rs_sampled_round "))
            self.assertFalse(forbidden.exists())
            self.assertIn("work", denied.stderr)
            self.assertNotIn("ownership imbalance", denied.stderr)
            exact = self.invoke(prefix + finish, ("--max-node-site-work", str(work)))
            self.success(exact)
            self.sampled_fields(self.one(exact, "rs_sampled_round out ", unique=True), predicted, domain, seed, 6, 6)
            self.empty(baseline)
            self.empty(exact)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
