#!/usr/bin/env python3
"""Authored explicit-anchor round command against an independent named-tree model."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_round_oracle as oracle

MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64 * MIB), "--aggregate-bytes", str(512 * MIB),
          "--controller-bytes", str(64 * MIB), "--score-bytes", str(8 * MIB),
          "--output-bytes", str(32 * MIB), "--merge-bytes", str(32 * MIB),
          "--seed-bytes", str(8 * MIB), "--working-bytes", str(8 * MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "2")
CLI_CALLS, EXPECTED_CLI_CALLS = 0, 31


def load(path, target="carrier"):
    return f'load(raw,"{path}");rs_fold_input({target},raw);drop(raw);'


def setup(path, count=6):
    return (load(path) + f'rs_part_bank_begin(bank,carrier,clade("{oracle.name("a")}",{count}));'
            + 'rs_drop(carrier);')


class RsPartBankRoundCli(unittest.TestCase):
    def invoke(self, source="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "part-bank-round-cli", "cli_invocations": CLI_CALLS,
                          "expected_cli_invocations": EXPECTED_CLI_CALLS}, sort_keys=True))

    def rows(self, result, prefix, unique=False):
        rows = []
        for line in result.stdout.splitlines():
            if not line.startswith(prefix):
                continue
            entries = [word.split("=", 1) for word in line.split() if "=" in word]
            if unique:
                self.assertEqual(len(entries), len({key for key, _ in entries}), line)
            rows.append(dict(entries))
        return rows

    def one(self, result, prefix, unique=False):
        rows = self.rows(result, prefix, unique)
        self.assertEqual(len(rows), 1, result.stdout + result.stderr)
        return rows[0]

    def successful(self, result):
        self.assertEqual((result.returncode, result.stderr), (0, ""), result.stdout)

    def empty(self, result):
        row = self.rows(result, "objects ")[-1]
        self.assertEqual(tuple(row[key] for key in ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")),
                         ("0",) * 4)

    def round_fields(self, result, prefix, predicted, domain, before_version=1):
        row = self.one(result, prefix, unique=True)
        _, patterns, _ = oracle.columns(domain)
        expected = dict(status="complete", scope="explicit_anchor_bounded_round",
                        domain="retained_contributor_cartesian_product", locus="bank_anchor",
                        proposal_policy="alternating_child_spr", order="carrier_identity_first",
                        before_version=str(before_version), bank_version=str(predicted["version"]),
                        donor_count=str(len(predicted["donors"])),
                        left_options=str(len(predicted["options"][0])), right_options=str(len(predicted["options"][1])),
                        derivations=str(len(predicted["displays"])), classes=str(len(patterns)),
                        sites=str(len(domain[0])), logical_leaves=str(len(domain[2])),
                        seed_total=str(predicted["total"]), seed_ua=str(predicted["ua"]),
                        round_seed_total=str(predicted["seed_total"]), round_seed_ua=str(predicted["seed_ua"]),
                        round_seed_verified="1", initial_rng_state=str(predicted["initial_rng_state"]),
                        final_rng_state=str(predicted["final_rng_state"]), rng_draws=str(predicted["rng_draws"]),
                        proposals_completed=str(len(predicted["trace"])),
                        proposals_retained=str(predicted["retained"]), duplicates=str(predicted["duplicates"]),
                        eligible_left_moves=str(predicted["eligible"][0]), eligible_right_moves=str(predicted["eligible"][1]),
                        total=str(predicted["total"]), ua=str(predicted["ua"]),
                        verified_total=str(predicted["total"]), verified_ua=str(predicted["ua"]),
                        selected_derivation=str(predicted["selected"]), scoped_optimal="1", bnb="1",
                        enriched=str(int(bool(predicted["retained"]))), adopted=str(predicted["adopted"]),
                        context_rebuilt=str(predicted["adopted"]), completed="1", published="1", query_current_bytes="0")
        self.assertEqual({key: row[key] for key in expected}, expected, result.stdout)
        self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(predicted["displays"]))
        self.assertEqual(int(row["work"]), sum(int(row[name]) for name in
                         ("seed_work", "proposal_work", "enrichment_work", "probe_work", "rebase_work", "final_work", "control_work")))
        self.assertEqual(int(row["proposal_better"]), sum(p["total"] < predicted["seed_total"] for p in predicted["trace"]))
        self.assertEqual(int(row["proposal_ties"]), sum(p["total"] == predicted["seed_total"] for p in predicted["trace"]))
        self.assertEqual(int(row["proposal_worse"]), sum(p["total"] > predicted["seed_total"] for p in predicted["trace"]))
        self.assertGreater(int(row["output_current_bytes"]), 0)
        for i, proposal in enumerate(predicted["trace"]):
            for key in ("slot", "ordinal", "cut", "target", "initial_rng_state", "final_rng_state", "rng_draws", "total", "ua", "retained"):
                self.assertEqual(int(row[f"proposal{i}_{key}"]), proposal[key], (key, result.stdout))
            self.assertGreater(int(row[f"proposal{i}_work"]), 0)
        return row

    def test_actual_seeded_recombination_rebase_and_fresh_owned_reload(self):
        source, domain = oracle.tree(), oracle.data()
        seed = oracle.strict_seed(source)
        predicted = oracle.round_model(source, (), seed, 2, domain)
        self.assertEqual(tuple(oracle.score(oracle.tree(a, b), domain)[0] for a in range(2) for b in range(2)), (4, 3, 3, 2))
        for a in range(2):
            for b in range(2):
                self.assertEqual(oracle.score_fitch(oracle.tree(a, b), domain), oracle.score(oracle.tree(a, b), domain))
        self.assertEqual(tuple(p["total"] for p in predicted["trace"]), (3, 3))
        self.assertEqual((predicted["total"], predicted["ua"], predicted["adopted"], predicted["version"]), (2, 0, 1, 4))
        for backend in ("chain", "cdra"):
            replay = []
            for repeat in range(2):
                with tempfile.TemporaryDirectory(prefix="ogi-round-cli-") as temporary:
                    root = Path(temporary)
                    original, bank, owned = root / "source.pb", root / "bank.l3pb", root / "owned.pb"
                    original.write_bytes(oracle.encode(source, domain))
                    result = self.invoke(setup(original) + f'rs_part_bank_round(winner,bank,{seed},2);'
                                         + f'rs_part_bank_checkpoint(bank,"{bank}");rs_part_bank_retire(bank);'
                                         + f'rs_score(winner);rs_checkpoint(winner,"{owned}");rs_drop(winner);objects;',
                                         ("--storage", backend))
                    self.successful(result)
                    row = self.round_fields(result, "rs_part_bank_round winner ", predicted, domain)
                    self.empty(result)
                    decoded, observations = oracle.checkpoint(owned)
                    self.assertEqual((decoded, observations), (predicted["carrier"], domain))
                    self.assertEqual(oracle.score(decoded, observations)[:2], (2, 0))
                    replay.append(tuple(row[key] for key in sorted(row) if key.startswith("proposal")
                                        and not key.endswith(("_work", "_bytes", "_sum", "_allocations"))))
                    fresh = self.invoke(f'rs_part_bank_restore(restored,"{bank}");rs_part_bank_joint(resumed,restored);'
                                        + 'rs_part_bank_retire(restored);rs_score(resumed);rs_drop(resumed);'
                                        + load(owned, "owned") + 'rs_score(owned);rs_drop(owned);objects;',
                                        ("--storage", backend))
                    self.successful(fresh)
                    restored = self.one(fresh, "rs_part_bank_joint resumed ")
                    self.assertEqual(tuple(restored[key] for key in ("bank_version", "donor_count", "derivations", "seed_total", "total", "ua", "selected_derivation")),
                                     ("4", "3", "4", "2", "2", "0", "0"))
                    self.empty(fresh)
            self.assertEqual(replay[0], replay[1])

    def test_zero_and_full_unsigned_seed_use_exact_raw_state(self):
        source, domain = oracle.tree(), oracle.data()
        for backend in ("chain", "cdra"):
            for seed in (0, (1 << 64) - 1):
                with tempfile.TemporaryDirectory(prefix="ogi-round-seed-") as temporary:
                    original = Path(temporary) / "source.pb"
                    original.write_bytes(oracle.encode(source, domain))
                    predicted = oracle.round_model(source, (), seed, 2, domain)
                    result = self.invoke(setup(original) + f'rs_part_bank_round(out,bank,{seed},2);'
                                         + 'rs_part_bank_retire(bank);rs_score(out);rs_drop(out);objects;',
                                         ("--storage", backend))
                    self.successful(result)
                    self.round_fields(result, "rs_part_bank_round out ", predicted, domain)
                    self.empty(result)

    def test_worse_and_neutral_retention_then_exact_duplicates(self):
        for backend in ("chain", "cdra"):
            for neutral in (False, True):
                source = oracle.tree() if neutral else oracle.tree(1, 1)
                domain = oracle.data(neutral)
                seed = 0 if neutral else oracle.worse_seed()
                first = oracle.round_model(source, (), seed, 2, domain)
                second = oracle.round_model(first["carrier"], first["donors"], seed, 2, domain)
                self.assertEqual((first["adopted"], first["retained"], first["version"]), (0, 2, 3))
                self.assertEqual((second["adopted"], second["retained"], second["duplicates"], second["version"]), (0, 0, 2, 3))
                with tempfile.TemporaryDirectory(prefix="ogi-round-donors-") as temporary:
                    original = Path(temporary) / "source.pb"
                    original.write_bytes(oracle.encode(source, domain))
                    result = self.invoke(setup(original) + f'rs_part_bank_round(first,bank,{seed},2);rs_drop(first);'
                                         + f'rs_part_bank_round(second,bank,{seed},2);'
                                         + 'rs_part_bank_retire(bank);rs_score(second);rs_drop(second);objects;',
                                         ("--storage", backend))
                    self.successful(result)
                    self.round_fields(result, "rs_part_bank_round first ", first, domain)
                    self.round_fields(result, "rs_part_bank_round second ", second, domain, before_version=3)
                    self.empty(result)

    def test_no_eligible_moves_is_generation_scope_only(self):
        source, domain = oracle.empty_tree(), oracle.data()
        anchor = frozenset(map(oracle.name, "abcd"))
        predicted = oracle.round_model(source, (), 0, 2, domain, anchor)
        self.assertEqual((predicted["eligible"], predicted["trace"], predicted["adopted"]), ((0, 0), (), 0))
        with tempfile.TemporaryDirectory(prefix="ogi-round-empty-") as temporary:
            original = Path(temporary) / "source.pb"
            original.write_bytes(oracle.encode(source, domain))
            result = self.invoke(setup(original, 4) + 'rs_part_bank_round(out,bank,0,2);'
                                 + 'rs_part_bank_retire(bank);rs_score(out);rs_drop(out);objects;')
            self.successful(result)
            row = self.round_fields(result, "rs_part_bank_round out ", predicted, domain)
            self.assertEqual(row["no_eligible_proposals"], "1")
            self.assertEqual(row["draws_requested"], "2")
            self.assertEqual(row["rng_draws"], "0")
            self.empty(result)

    def test_invalid_new_syntax_rejects_before_submission_effects(self):
        invalid = ('rs_part_bank_round();', 'rs_part_bank_round(out);', 'rs_part_bank_round(out,b);',
                   'rs_part_bank_round(out,b,18446744073709551616);', 'rs_part_bank_round(out,b,1,2,3);',
                   'rs_part_bank_round("out",b,1,2);', 'rs_part_bank_round(out,"b",1,2);',
                   'rs_part_bank_round(out,b,18446744073709551616,2);',
                   'rs_part_bank_round(out,b,0,18446744073709551616);',
                   'rs_part_bank_round(out,b,1+,2);')
        with tempfile.TemporaryDirectory(prefix="ogi-round-syntax-") as temporary:
            script = Path(temporary) / "invalid.l3"
            for source in invalid:
                script.write_text("help;" + source, encoding="ascii")
                result = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((result.returncode, result.stdout), (1, ""), result.stderr)
                self.assertIn("committed_commands=0;", result.stderr)
                self.assertNotIn("ownership imbalance", result.stderr)

    def test_runtime_draw_and_destination_failures_clean_up(self):
        with tempfile.TemporaryDirectory(prefix="ogi-round-reject-") as temporary:
            original = Path(temporary) / "source.pb"
            original.write_bytes(oracle.encode(oracle.tree(), oracle.data()))
            for destination, draws in (("out", 0), ("out", 65), ("out", 64), ("bank", 2)):
                result = self.invoke(setup(original) + f'rs_part_bank_round({destination},bank,0,{draws});')
                self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
                self.assertFalse(self.rows(result, "rs_part_bank_round "))
                self.assertNotIn("ownership imbalance", result.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
