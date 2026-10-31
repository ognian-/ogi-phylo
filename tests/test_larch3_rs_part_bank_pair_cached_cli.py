#!/usr/bin/env python3
import rs_part_bank_pair_cached_early_oracle as early
"""Sequential conditioned RIGHT caches over independent full-tree domains."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest

import rs_part_bank_pair_bnb_oracle as oracle
import test_larch3_rs_part_bank_pair_bnb_cli as previous
import rs_part_bank_pair_select_oracle as selection

literal, old = oracle.literal, oracle.literal.old
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {
    "right_options_modes_storage_orders_and_three_owned_reloads": 32,
    "first_total_ties_three_owned_reloads": 8,
    "identity_and_retained_only_three_owned_reloads": 12,
    "asymmetric_multirow_constant_and_full_pattern_reloads": 8,
    "malformed_and_early_arities": 6,
    "saved_product_work_byte_censors_and_recovery": 12,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


def right_display(a=0, b=0, *, donor=False):
    first, second = literal.anchor("abcd", a, True), literal.anchor("efgh", b, True)
    return ((first, "i"), (second, "j")) if donor else ((first, second), ("i", "j"))


def multirow_sources():
    a = ((("a", "b"), "c"), ("a", ("b", "c")), (("a", "c"), "b"), ("b", ("a", "c")))
    b = (("h", (("e", "f"), "g")), ("h", ("e", ("f", "g"))),
         ("e", (("f", "g"), "h")), ("e", ("f", ("g", "h"))))
    return tuple(((("d", x), y), ("i", "j")) if i == 0 else ((("d", x), "i"), (y, "j"))
                 for i, (x, y) in enumerate(zip(a, b)))


def cache_prediction(declared, observations, expected, width=4):
    """Count complete local extractions; space is a sequential MAX, traffic SUM."""
    classes = len(set(zip(observations[0], *observations[1])))
    searched = [row for p, row in enumerate(declared["b"]["rows"])
                if p or row["left_options"] != 1 or row["right_options"] != 1]
    da = declared["a"]["derivations"]
    options = sum(row["right_options"] for row in searched)
    nodes = sum((2 * row["right_leaves"] - 1) * row["right_options"] for row in searched)
    return dict(right_cache_rows=classes if searched else 0,
                right_cache_payload_bytes=32 * classes if searched else 0,
                right_cache_tiles=da * options * ((classes + width - 1) // width),
                right_cache_node_class_cells=da * nodes * classes,
                right_topologies_prepared=da * options, right_cache_options_completed=da * options,
                right_cache_response_updates=da * options * classes * 4,
                right_cache_lookups=expected["counts"]["bounds"] * classes * 4,
                right_cache_partitions_prepared=da * len(searched),
                right_cache_solvers_prepared=da if searched else 0)


class RsPartBankPairCachedCli(unittest.TestCase):
    rows = staticmethod(previous.RsPartBankPairBnbCli.rows)
    row = previous.RsPartBankPairBnbCli.row
    success = previous.RsPartBankPairBnbCli.success
    retired = previous.RsPartBankPairBnbCli.retired
    inputs = staticmethod(previous.RsPartBankPairBnbCli.inputs)
    begin = staticmethod(previous.RsPartBankPairBnbCli.begin)
    bank_fields = previous.RsPartBankPairBnbCli.bank_fields
    full_score = previous.RsPartBankPairBnbCli.full_score
    owned_fresh = previous.RsPartBankPairBnbCli.owned_fresh

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS,
                               "--max-search-leaves", "10", "--max-node-site-work", str(old.WORK),
                               "--tile-sites", "4", *flags], input=script, text=True,
                              capture_output=True, timeout=45)

    def denied(self, actual, forbidden, label=None, restored=False):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertTrue(actual.stderr)
        for word in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
            self.assertNotIn(word, actual.stderr)
        self.assertFalse(forbidden.exists())
        self.assertEqual(list(forbidden.parent.glob(forbidden.name + ".tmp.*")), [])
        self.assertEqual(self.rows(actual, "rs_part_bank_bnb_cached winner "), [])
        if label is not None:
            rows = self.rows(actual, "rs_part_bank_restore bank ")
            self.assertIn(len(rows), (0, 1))
            if restored:
                self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
            CENSOR_STAGES.append(dict(case=label, restore_completed=bool(rows),
                                      stage="pair_operation_after_restore" if rows else "before_restore_completed",
                                      pair_result_published=False))

    def bounded_fields(self, actual, declared, observations, mode, *, cached, name="winner", charge_probe=None):
        command = "rs_part_bank_bnb_cached" if cached else "rs_part_bank_bnb"
        prefix = command + " " + name + " "
        real = self.row(actual, prefix)
        self.assertEqual(real["search"], "conditioned_bnb_cached" if cached else "conditioned_bnb")
        # Reuse only the held common oracle method. Check the actual mode above,
        # then adapt its presentation label; all native numeric fields stay real.
        lines = [line.replace(prefix, "rs_part_bank_bnb winner ", 1).replace(
                    "search=conditioned_bnb_cached", "search=conditioned_bnb", 1)
                 if line.startswith(prefix) else line for line in actual.stdout.splitlines()]
        proxy = SimpleNamespace(returncode=actual.returncode, stderr=actual.stderr, stdout="\n".join(lines) + "\n")
        if cached:
            _, expected = selection.scientific(self, real, declared, observations, mode)
        else:
            _, expected = previous.RsPartBankPairBnbCli.scientific(self, proxy, declared, observations, mode)
        cache_keys = ("right_cache_rows", "right_cache_payload_bytes", "right_cache_charge_bytes", "right_cache_work",
                      "right_cache_tiles", "right_cache_node_class_cells", "right_topologies_prepared",
                      "right_cache_options_completed", "right_cache_response_updates", "right_cache_lookups",
                      "right_cache_partitions_prepared", "right_cache_solvers_prepared")
        if not cached:
            self.assertTrue(all("conditioned_" + key not in real for key in cache_keys))
            return real, expected
        prediction = cache_prediction(declared, observations, expected)
        self.assertEqual({"conditioned_" + key: real["conditioned_" + key] for key in prediction},
                         {"conditioned_" + key: str(value) for key, value in prediction.items()})
        payload = prediction["right_cache_payload_bytes"]
        if payload:
            self.assertGreater(int(real["conditioned_right_cache_charge_bytes"]), payload)
            self.assertGreater(int(real["conditioned_right_cache_work"]), 0)
            self.assertLessEqual(int(real["conditioned_right_cache_work"]), int(real["conditioned_b_search_work"]))
            if charge_probe is not None:
                self.assertEqual(real["conditioned_right_cache_charge_bytes"], charge_probe["right_cache_charge_bytes"])
        else:
            self.assertEqual((real["conditioned_right_cache_charge_bytes"], real["conditioned_right_cache_work"]), ("0", "0"))
        return real, expected

    def scenario(self, root, trees, observations, mode="partitioned", storage="chain", order=None, values=None):
        paths = self.inputs(root, observations, trees)
        ordered = (trees[0], *(trees[i] for i in (range(1, len(trees)) if order is None else order)))
        declared = literal.domain(ordered, literal.ANCHOR_A, literal.ANCHOR_B, mode)
        expected = oracle.prediction(declared, observations)
        if values is not None:
            self.assertEqual(expected["values"], values)
        selector = literal.SELECTOR_B.replace(",4)", ",2+2)") if storage == "cdra" else literal.SELECTOR_B
        outputs = {name: root / (name + ".pb") for name in ("off", "uncached", "winner")}
        script = self.begin(paths, mode, order)
        script += "rs_part_bank_bnb_cached(probe,bank);rs_score(probe);rs_drop(probe);"
        script += f"rs_part_bank_joint(off,bank,{selector});rs_part_bank_bnb(uncached,bank,{selector});"
        script += f"rs_part_bank_bnb_cached(winner,bank,{selector});rs_part_bank_stats(bank);objects;rs_part_bank_retire(bank);objects;"
        for name, path in outputs.items():
            script += f'rs_score({name});rs_checkpoint({name},"{path}");rs_drop({name});'
        actual = self.invoke(script + "objects;", ("--storage", storage)); self.retired(actual)
        states = self.rows(actual, "rs_part_bank_stats bank "); self.assertEqual(len(states), 2)
        for state in states:
            self.bank_fields(state, declared, mode)
        stable = ("bank_generation", "bank_version", "donor_count", "anchor_cut", "partition_count", "derivations",
                  "sources_checked", "pinned_sources", "seed_total", "seed_ua", "owned_bytes", "controller_current_bytes")
        self.assertEqual(tuple(states[0][k] for k in stable), tuple(states[1][k] for k in stable))
        probe = self.row(actual, "rs_part_bank_bnb_cached probe ")
        a_only = expected["values"][::declared["b"]["derivations"]]
        self.full_score(actual, "probe", observations, min(a_only, key=lambda value: value[0]))
        uncached, _ = self.bounded_fields(actual, declared, observations, mode, cached=False, name="uncached")
        cached, expected = self.bounded_fields(actual, declared, observations, mode, cached=True, charge_probe=probe)
        self.assertEqual((cached["bank_generation"], cached["bank_version"]),
                         (states[0]["bank_generation"], states[0]["bank_version"]))
        common = ("total", "ua", "selected_derivation", "a_selected_derivation", "b_selected_derivation",
                  "candidates_scored", "conditioned_covered_derivations", "conditioned_bounds", "conditioned_pruned_prefixes",
                  "conditioned_b_search_identity_verifications")
        self.assertEqual(tuple(cached[k] for k in common), tuple(uncached[k] for k in common))
        self.assertEqual(int(cached["conditioned_b_preparation_seed_verifications"]),
                         int(uncached["conditioned_b_preparation_seed_verifications"]))
        plain = self.row(actual, "rs_part_bank_joint off ")
        self.assertEqual((plain["search"], plain["total"], plain["ua"], plain["selected_derivation"], plain["candidates_scored"]),
                         ("exhaustive", str(expected["value"][0]), str(expected["value"][1]), str(expected["selected"]), str(declared["derivations"])))
        self.assertFalse(any(k.startswith("conditioned_right_") for k in plain))
        inventories = self.rows(actual, "objects ")
        self.assertEqual(tuple(inventories[0][k] for k in ("graphs", "folds", "has_part_bank")), ("0", "0", "1"))
        self.assertEqual(tuple(inventories[-2][k] for k in ("graphs", "folds", "has_part_bank")), ("0", "3", "0"))
        for name, path in outputs.items():
            self.full_score(actual, name, observations, expected["value"])
            self.owned_fresh(actual, path, name, observations, expected)
        self.assertEqual(outputs["off"].read_bytes(), outputs["uncached"].read_bytes())
        self.assertEqual(outputs["off"].read_bytes(), outputs["winner"].read_bytes())
        return declared, expected, cached

    def test_right_options_modes_storage_and_donor_order(self):
        for mode in ("strict", "partitioned"):
            for storage in ("chain", "cdra"):
                reverse = storage == "cdra"; first = int(reverse); second = 1 - first
                trees = right_display(first, first), right_display(second, first, donor=True), right_display(second, second, donor=True)
                for order in ((1, 2), (2, 1)):
                    values = (((15, 2), (18, 2)) if reverse else ((18, 2),) * 2) if order == (1, 2) else (
                        ((15, 2),) + ((18, 2),) * 3 if reverse else ((18, 2),) * 3 + ((15, 2),))
                    with tempfile.TemporaryDirectory(prefix="ogi-pair-cache-right-") as temporary:
                        declared, _, row = self.scenario(Path(temporary), trees, literal.observations(), mode, storage, order, values)
                        if order == (2, 1):
                            self.assertEqual(declared["b"]["rows"][0]["right_options"], 2)
                            self.assertEqual(row["conditioned_right_cache_options_completed"], "4")

    def test_first_total_tie_keeps_original_ua(self):
        for mode in ("strict", "partitioned"):
            with tempfile.TemporaryDirectory(prefix="ogi-pair-cache-tie-") as temporary:
                _, expected, _ = self.scenario(Path(temporary), (right_display(), right_display(1, 1, donor=True)),
                                               literal.observations(True), mode,
                                               values=((2, 1), (2, 1), (2, 0), (2, 0)))
                self.assertEqual((expected["selected"], expected["value"]), (0, (2, 1)))

    def test_identity_and_retained_only_have_no_cache(self):
        cases = ((right_display(),), (right_display(), right_display(1, 0, donor=True)),
                 (right_display(), right_display(0, 1, donor=True)))
        for trees in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-cache-identity-") as temporary:
                _, expected, row = self.scenario(Path(temporary), trees, literal.observations(), "strict")
                self.assertEqual(expected["value"], (18, 2))
                self.assertEqual(row["conditioned_right_cache_solvers_prepared"], "0")

    def test_asymmetric_multirow_cache_refills(self):
        constant = "A", ((2,),) * 10
        cases = ((constant, (1, 2, 3), ((1, 1),) * 16),
                 (literal.observations(), (3, 2, 1), ((18, 2),) * 12 + ((18, 2), (15, 2), (15, 2), (15, 2))))
        for observations, order, values in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-pair-cache-multirow-") as temporary:
                declared, _, row = self.scenario(Path(temporary), multirow_sources(), observations,
                                                 "partitioned", "cdra", order, values)
                self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"]), (4, 4))
                self.assertEqual((row["conditioned_right_cache_solvers_prepared"],
                                  row["conditioned_right_cache_partitions_prepared"], row["conditioned_right_cache_options_completed"]),
                                 ("4", "8", "16"))

    def test_malformed_and_early_pair_arities(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-cache-syntax-") as temporary:
            root = Path(temporary); forbidden = root / "forbidden.pb"
            paths = self.inputs(root, literal.observations(), (right_display(),))
            commands = (f"rs_part_bank_bnb_cached_early(winner,bank,{literal.SELECTOR_B})",
                        "rs_part_bank_bnb_cached(winner,bank,4)",
                        f"rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B},4)",
                        'rs_part_bank_bnb_cached(winner,bank,clade(e,4))',
                        'rs_part_bank_bnb_cached(winner,bank,clade("absent-original-name",4))',
                        f"rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_A})")
            for command in commands:
                actual = self.invoke(self.begin(paths) + command + f';rs_checkpoint(winner,"{forbidden}");')
                if command == f"rs_part_bank_bnb_cached_early(winner,bank,{literal.SELECTOR_B})":
                    early.admitted(self, actual, forbidden, (right_display(),), literal.observations())
                else:
                    self.denied(actual, forbidden)

    def test_saved_product_work_byte_censors_and_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ogi-pair-cache-limits-") as temporary:
            root = Path(temporary); observations = literal.observations()
            trees = right_display(), right_display(1, 1, donor=True)
            paths = self.inputs(root, observations, trees); saved, output = root / "original.bank", root / "owned.pb"
            made = self.invoke(self.begin(paths) + f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
            self.retired(made); original = saved.read_bytes(); declared = literal.domain(trees, literal.ANCHOR_A, literal.ANCHOR_B)
            script = f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});'
            actual = self.invoke(script + f'rs_part_bank_retire(bank);rs_score(winner);rs_checkpoint(winner,"{output}");rs_drop(winner);objects;')
            self.retired(actual); _, expected = self.bounded_fields(actual, declared, observations, "partitioned", cached=True)
            self.owned_fresh(actual, output, "winner", observations, expected)
            work = max(int(self.row(actual, "rs_part_bank_restore bank ")["work"]),
                       int(self.row(actual, "rs_part_bank_bnb_cached winner ")["work"]))
            for cap in (4, 3):
                changed = bytearray(original); struct.pack_into("<Q", changed, 8 + 6 * 8, cap)
                limited = root / f"product-{cap}.bank"; limited.write_bytes(changed); forbidden = root / f"product-{cap}.pb"
                attempt = self.invoke(f'rs_part_bank_restore(bank,"{limited}");rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});' +
                                      ("rs_part_bank_retire(bank);rs_drop(winner);objects;" if cap == 4 else f'rs_checkpoint(winner,"{forbidden}");'))
                if cap == 4:
                    self.retired(attempt); self.bounded_fields(attempt, declared, observations, "partitioned", cached=True)
                else:
                    self.denied(attempt, forbidden, "combined_product3", restored=True)
                self.assertEqual(limited.read_bytes(), changed)
            forbidden = root / "work.pb"
            self.denied(self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");',
                                    ("--max-node-site-work", str(work - 1))), forbidden, "current_work_one_below_max_observed_operation")
            for flag in ("--working-bytes", "--score-bytes", "--output-bytes", "--controller-bytes", "--aggregate-bytes"):
                forbidden = root / (flag[2:] + ".pb")
                self.denied(self.invoke(script + f'rs_checkpoint(winner,"{forbidden}");', (flag, "1")), forbidden, flag)
            recovered = self.invoke(script + "rs_part_bank_retire(bank);rs_drop(winner);objects;", ("--max-node-site-work", str(work)))
            self.retired(recovered); self.bounded_fields(recovered, declared, observations, "partitioned", cached=True)
            self.assertEqual(saved.read_bytes(), original)
            self.assertEqual(list(root.glob("*.tmp.*")), [])


def main():
    global OPTIONS
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file():
        parser.error("--larch3 must identify an existing executable")
    try:
        result = unittest.main(argv=[sys.argv[0], *arguments], exit=False).result
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")
        return 0 if result.wasSuccessful() else 1
    finally:
        print(json.dumps(dict(case="conditioned-bank-pair-cached-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
