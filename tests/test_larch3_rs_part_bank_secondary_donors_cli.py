#!/usr/bin/env python3
"""Explicit secondary-aware admission, complete retained domains and owned reloads."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest

import rs_part_bank_secondary_donors_oracle as model
import rs_part_bank_pair_select_oracle as selection
import test_larch3_rs_part_bank_pair_cached_cli as historical

literal, old = model.literal, model.old
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {
    "modes_storage_orders_three_reloads": 32,
    "singleton_A_B_strict_gain_three_reloads": 8,
    "first_TOTAL_UA_ties_three_reloads": 8,
    "checkpoint_restore_continuation_three_reloads": 10,
    "malformed_and_compatibility": 10,
    "saved_caps_current_work_and_recovery": 12,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


def add_pair(second=literal.ANCHOR_B, *, expression=False):
    size = "2+2" if expression and len(second) == 4 else str(len(second))
    name = old.named(sorted(second)[0]).decode()
    return f'rs_part_bank_add_pair(bank,donor,{size},"{name}");'


class SecondaryDonorsCli(unittest.TestCase):
    rows = staticmethod(historical.RsPartBankPairCachedCli.rows)
    row = historical.RsPartBankPairCachedCli.row
    success = historical.RsPartBankPairCachedCli.success
    retired = historical.RsPartBankPairCachedCli.retired
    inputs = staticmethod(historical.RsPartBankPairCachedCli.inputs)
    full_score = historical.RsPartBankPairCachedCli.full_score
    owned_fresh = historical.RsPartBankPairCachedCli.owned_fresh

    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, "--max-search-leaves", "10",
                               "--max-node-site-work", str(old.WORK), "--tile-sites", "4", *flags],
                              input=script, text=True, capture_output=True, timeout=45)

    def begin(self, path, mode):
        return old.load(path, "carrier") + f'rs_part_bank_begin(bank,carrier,{literal.SELECTOR_A}' + (
            ",partitioned" if mode == "partitioned" else "") + ');rs_drop(carrier);rs_part_bank_stats(bank);'

    def bank_fields(self, row, pool, mode, *, origin):
        declared = model.domain(pool, mode)
        self.assertEqual(origin["primary"], model.preparation_origin(pool, mode)["primary"])
        wanted = dict(topology_mode=mode, bank_version=str(len(pool)), donor_count=str(len(pool) - 1),
                      derivations=str(declared["a"]["derivations"]), partition_count=str(len(declared["a"]["rows"])),
                      sources_checked=str(origin["sources_checked"]), pinned_sources=str(model.primary_pins(pool, mode)))
        for p, part in enumerate(declared["a"]["rows"]):
            wanted.update({f"partition{p}_{key}": str(value) for key, value in part.items()})
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(row["controller_current_bytes"], row["owned_bytes"])
        return declared

    def update_fields(self, row, expected, mode, observations, *, origin):
        pool = expected["pool"]
        self.bank_fields(row, pool, mode, origin=origin)
        self.assertEqual(tuple(row[k] for k in ("completed", "changed", "published")),
                         ("1", str(int(expected["changed"])), str(int(expected["changed"]))))
        self.assertEqual(row["before_version"], str(len(expected["before"]["sources"])))
        self.assertEqual(row["query_current_bytes"], "0")
        self.assertGreater(int(row["work"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        if "secondary_cut" not in row:
            return
        wanted = dict(primary_before_derivations=str(expected["before"]["a"]["derivations"]),
                      primary_after_derivations=str(expected["staged"]["a"]["derivations"]))
        for label, declared in (("before", expected["before"]), ("after", expected["staged"])):
            family = declared["b"]
            first = family["rows"][0]
            wanted.update({f"secondary_{label}_{key}": str(value) for key, value in dict(
                derivations=family["derivations"], partition_count=len(family["rows"]),
                left_options=first["left_options"], right_options=first["right_options"],
                sources_checked=len(declared["sources"]) - 1,
                pinned_sources=model.primary_pins(declared["sources"], mode, literal.ANCHOR_B),
                seed_verified=1, prepared=1).items()})
            seed = literal.score(declared["sources"][0], *observations)
            wanted[f"secondary_{label}_seed_total"], wanted[f"secondary_{label}_seed_ua"] = map(str, seed)
            self.assertGreater(int(row[f"secondary_{label}_seed_work"]), 0)
            self.assertLessEqual(int(row[f"secondary_{label}_seed_work"]), int(row[f"secondary_{label}_work"]))
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertGreater(int(row["secondary_selector_work"]), 0)
        self.assertLessEqual(int(row["secondary_selector_work"]), int(row["work"]))

    def query_fields(self, actual, pool, observations, mode, second=literal.ANCHOR_B):
        declared = model.domain(pool, mode, second)
        cached = self.row(actual, "rs_part_bank_bnb_cached winner ")
        cached, expected = selection.cached_fields(self, cached, declared, observations, mode)
        prefix = "rs_part_bank_bnb uncached "
        proxy = SimpleNamespace(returncode=actual.returncode, stderr=actual.stderr,
            stdout="\n".join(line.replace(prefix, "rs_part_bank_bnb winner ", 1) if line.startswith(prefix) else line
                             for line in actual.stdout.splitlines()) + "\n")
        uncached, _ = historical.previous.RsPartBankPairBnbCli.scientific(self, proxy, declared, observations, mode)
        plain = self.row(actual, "rs_part_bank_joint off ")
        self.assertEqual(tuple(plain[k] for k in ("total", "ua", "selected_derivation", "candidates_scored")),
                         (str(expected["value"][0]), str(expected["value"][1]), str(expected["selected"]), str(declared["derivations"])))
        self.assertEqual(int(uncached["materialized_nodes"]) - int(cached["materialized_nodes"]),
                         0)
        self.assertEqual(int(cached["candidates_scored"]) + int(cached["conditioned_covered_derivations"]), declared["derivations"])
        self.assertEqual(cached["conditioned_b_search_identity_verifications"], str(declared["a"]["derivations"]))
        return declared, expected, cached

    def query_script(self, root, second=literal.ANCHOR_B):
        name = old.named(sorted(second)[0]).decode()
        selector = f'clade("{name}",{len(second)})'
        paths = {name: root / (name + ".pb") for name in ("off", "uncached", "winner")}
        script = f'rs_part_bank_joint(off,bank,{selector});rs_part_bank_bnb(uncached,bank,{selector});'
        script += f'rs_part_bank_bnb_cached(winner,bank,{selector});rs_part_bank_stats(bank);objects;rs_part_bank_retire(bank);objects;'
        for name, path in paths.items():
            script += f'rs_score({name});rs_checkpoint({name},"{path}");rs_drop({name});'
        return script + "objects;", paths

    def audit_outputs(self, actual, outputs, observations, expected):
        self.retired(actual)
        for name, path in outputs.items():
            self.full_score(actual, name, observations, expected["value"])
            self.owned_fresh(actual, path, name, observations, expected)
        self.assertEqual(outputs["off"].read_bytes(), outputs["uncached"].read_bytes())
        self.assertEqual(outputs["off"].read_bytes(), outputs["winner"].read_bytes())

    def scenario(self, root, trees, actions, observations, mode, storage, values):
        paths = self.inputs(root, observations, trees)
        script = self.begin(paths[0], mode)
        pool, stages = (trees[0],), []
        origin = model.preparation_origin(pool, mode)
        pools = [(pool, origin)]
        for action, index in actions:
            expected = model.stage(pool, trees[index], action, mode)
            script += old.load(paths[index], "donor") + (add_pair(expression=storage == "cdra") if action == "pair" else "rs_part_bank_add(bank,donor);")
            script += "rs_drop(donor);rs_part_bank_stats(bank);"
            pool = expected["pool"]; origin = model.preparation_origin(pool, mode, origin)
            stages.append((action, expected, origin)); pools.append((pool, origin))
        tail, outputs = self.query_script(root)
        actual = self.invoke(script + tail, ("--storage", storage)); self.retired(actual)
        stats = self.rows(actual, "rs_part_bank_stats bank ")
        self.assertEqual(len(stats), len(pools) + 1)
        for row, (state, held_origin) in zip(stats, (*pools, (pool, origin))):
            self.bank_fields(row, state, mode, origin=held_origin)
        cursors = dict(pair=0, legacy=0)
        for action, expected, held_origin in stages:
            rows = self.rows(actual, "rs_part_bank_add_pair bank " if action == "pair" else "rs_part_bank_add bank ")
            self.update_fields(rows[cursors[action]], expected, mode, observations, origin=held_origin); cursors[action] += 1
        declared, expected, row = self.query_fields(actual, pool, observations, mode)
        self.assertEqual(expected["values"], values)
        self.audit_outputs(actual, outputs, observations, expected)
        return declared, expected, row

    def test_modes_storage_orders_and_both_duplicate(self):
        for mode in ("strict", "partitioned"):
            factory = historical.right_display if mode == "strict" else lambda a=0, b=0, donor=False: literal.display(a, b, donor=donor, partitioned=True)
            trees = factory(), factory(0, 1, donor=True), factory(1, 0, donor=True), factory(0, 0, donor=True)
            for storage in ("chain", "cdra"):
                for order in ((("pair", 1), ("legacy", 2)), (("legacy", 2), ("pair", 1))):
                    with tempfile.TemporaryDirectory(prefix="ogi-secondary-pool-") as temporary:
                        declared, expected, _ = self.scenario(Path(temporary), trees,
                            (("legacy", 1), *order, ("pair", 1), ("pair", 3)), literal.observations(), mode, storage,
                            ((18, 2), (18, 2), (18, 2), (15, 2)))
                        self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"], expected["selected"]), (2, 2, 3))

    def test_singleton_A_nontrivial_B_strict_gain(self):
        for mode, storage in (("strict", "chain"), ("partitioned", "cdra")):
            factory = historical.right_display if mode == "strict" else lambda a=0, b=0, donor=False: literal.display(a, b, donor=donor, partitioned=True)
            trees = factory(1, 0), factory(1, 1, donor=True)
            with tempfile.TemporaryDirectory(prefix="ogi-secondary-singleton-") as temporary:
                declared, expected, row = self.scenario(Path(temporary), trees, (("pair", 1),),
                    literal.observations(), mode, storage, ((18, 2), (15, 2)))
                self.assertEqual((declared["a"]["derivations"], declared["b"]["derivations"], expected["selected"]), (1, 2, 1))
                self.assertEqual(tuple(row[k] for k in ("working_peak_bytes", "conditioned_a_materializations", "conditioned_working_restorations")), ("0",) * 3)
                self.assertEqual((row["conditioned_b_incumbents_verified"], row["materialized_nodes"], row["materialized_clade_members"]), ("1", "38", "96"))

    def test_first_TOTAL_tie_keeps_original_UA(self):
        for mode in ("strict", "partitioned"):
            trees = historical.right_display(), historical.right_display(0, 1, donor=True), historical.right_display(1, 0, donor=True)
            with tempfile.TemporaryDirectory(prefix="ogi-secondary-tie-") as temporary:
                _, expected, _ = self.scenario(Path(temporary), trees, (("pair", 1), ("legacy", 2)), literal.observations(True),
                    mode, "chain", ((2, 1), (2, 1), (2, 0), (2, 0)))
                self.assertEqual((expected["selected"], expected["value"]), (0, (2, 1)))

    def test_checkpoint_primary_pin_subset_and_fresh_continuation(self):
        for mode in ("strict", "partitioned"):
            with tempfile.TemporaryDirectory(prefix="ogi-secondary-restore-") as temporary:
                root = Path(temporary); observations = literal.observations()
                trees = historical.right_display(), historical.right_display(0, 1, donor=True), historical.right_display(1, 0, donor=True)
                paths = self.inputs(root, observations, trees); saved, again = root / "bank.saved", root / "bank.again"
                script = self.begin(paths[0], mode) + old.load(paths[1], "donor") + add_pair() + f'rs_drop(donor);rs_part_bank_stats(bank);rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;'
                made = self.invoke(script); self.retired(made)
                initial_origin = model.preparation_origin(trees[:1], mode)
                live_origin = model.preparation_origin(trees[:2], mode, initial_origin)
                self.bank_fields(self.rows(made, "rs_part_bank_stats bank ")[-1], trees[:2], mode, origin=live_origin)
                model.verify_bank(self, saved, trees[:2], observations, mode)
                second = frozenset("efg") if mode == "partitioned" else literal.ANCHOR_B
                tail, outputs = self.query_script(root, second)
                script = f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_stats(bank);rs_part_bank_checkpoint(bank,"{again}");'
                script += old.load(paths[2], "donor") + 'rs_part_bank_add(bank,donor);rs_drop(donor);' + tail
                actual = self.invoke(script); self.retired(actual)
                self.assertEqual(saved.read_bytes(), again.read_bytes())
                restored_origin = model.preparation_origin(trees[:2], mode)
                continued_origin = model.preparation_origin(trees, mode, restored_origin)
                self.bank_fields(self.rows(actual, "rs_part_bank_stats bank ")[0], trees[:2], mode, origin=restored_origin)
                self.bank_fields(self.rows(actual, "rs_part_bank_stats bank ")[-1], trees, mode, origin=continued_origin)
                _, expected, _ = self.query_fields(actual, trees, observations, mode, second)
                self.assertEqual(expected["values"], ((18, 2), (18, 2), (18, 2), (15, 2)))
                self.audit_outputs(actual, outputs, observations, expected)

    def denied(self, actual, forbidden, label=None):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertTrue(actual.stderr)
        for word in ("ownership imbalance", "AddressSanitizer", "runtime error:"):
            self.assertNotIn(word, actual.stderr)
        self.assertFalse(forbidden.exists()); self.assertEqual(list(forbidden.parent.glob(forbidden.name + ".tmp.*")), [])
        if label is not None:
            restore = bool(self.rows(actual, "rs_part_bank_restore bank "))
            adds = len(self.rows(actual, "rs_part_bank_add_pair bank "))
            CENSOR_STAGES.append(dict(case=label, restore_completed=restore, add_pair_completed=bool(adds),
                stage="query_after_successful_add" if adds else "add_pair_after_restore" if restore else "before_restore_completed",
                owned_result_published=False))

    def test_malformed_and_compatibility(self):
        with tempfile.TemporaryDirectory(prefix="ogi-secondary-reject-") as temporary:
            root = Path(temporary); observations = literal.observations()
            trees = literal.display(), literal.display(0, 1, donor=True), literal.display(0, 1, donor=True, partitioned=True)
            paths = self.inputs(root, observations, trees); altered = root / "bad.pb"
            changed = list(observations[1]); changed[9] = (8, *changed[9][1:]); altered.write_bytes(old.encoded(trees[1], observations[0], tuple(changed)))
            commands = ('rs_part_bank_add_pair(bank,donor,4)', 'rs_part_bank_add_pair(bank,donor,4,"e",4)',
                f'rs_part_bank_add_pair(bank,donor,{literal.SELECTOR_B})', 'rs_part_bank_add_pair(bank,donor,4,e)',
                add_pair().replace(',4,', ',0,'), add_pair(literal.ANCHOR_A),
                add_pair().replace(',4,', ',10,'), add_pair().replace(old.named("e").decode(), "absent-full-name"), add_pair(), add_pair())
            for i, command in enumerate(commands):
                donor = altered if i == 8 else paths[2] if i == 9 else paths[1]
                forbidden = root / f"forbidden-{i}.bank"
                script = self.begin(paths[0], "strict") + old.load(donor, "donor") + command.rstrip(';') + f';rs_part_bank_checkpoint(bank,"{forbidden}");'
                self.denied(self.invoke(script), forbidden)

    def test_saved_caps_current_work_and_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ogi-secondary-limits-") as temporary:
            root = Path(temporary); observations = literal.observations()
            trees = historical.right_display(), historical.right_display(0, 1, donor=True), historical.right_display(1, 0, donor=True)
            paths = self.inputs(root, observations, trees); saved, result = root / "bank.saved", root / "owned.pb"
            made = self.invoke(self.begin(paths[0], "strict") + old.load(paths[1], "donor") + add_pair() + f'rs_drop(donor);rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
            self.retired(made); original = saved.read_bytes()
            script = f'rs_part_bank_restore(bank,"{saved}");' + old.load(paths[2], "donor") + add_pair() + 'rs_drop(donor);'
            actual = self.invoke(script + f'rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});rs_part_bank_retire(bank);rs_score(winner);rs_checkpoint(winner,"{result}");rs_drop(winner);objects;')
            self.retired(actual); declared = model.domain(trees, "strict")
            staged = model.stage(trees[:2], trees[2], "pair", "strict")
            restored_origin = model.preparation_origin(trees[:2], "strict")
            appended_origin = model.preparation_origin(staged["pool"], "strict", restored_origin)
            self.update_fields(self.row(actual, "rs_part_bank_add_pair bank "),
                               staged, "strict", observations, origin=appended_origin)
            row, expected = selection.cached_fields(self, self.row(actual, "rs_part_bank_bnb_cached winner "), declared, observations, "strict")
            self.owned_fresh(actual, result, "winner", observations, expected)
            work = max(int(self.row(actual, prefix)["work"]) for prefix in ("rs_part_bank_restore bank ", "rs_part_bank_add_pair bank ", "rs_part_bank_bnb_cached winner "))
            for word, cap, label in ((4, 1, "resident_source_cap1"), (6, 3, "combined_product_cap3"), (5, 1, "secondary_options_cap1")):
                data = bytearray(original); struct.pack_into("<Q", data, 8 + 8 * word, cap)
                limited = root / (label + ".bank"); limited.write_bytes(data); forbidden = root / (label + ".forbidden")
                attempt = f'rs_part_bank_restore(bank,"{limited}");' + old.load(paths[2], "donor") + add_pair() + f'rs_part_bank_checkpoint(bank,"{forbidden}");'
                self.denied(self.invoke(attempt), forbidden, label); self.assertEqual(limited.read_bytes(), data)
            for flags, label in ((("--max-node-site-work", str(work - 1)), "current_work_one_less"),
                                 (("--controller-bytes", "1"), "controller1"), (("--score-bytes", "1"), "score1"),
                                 (("--aggregate-bytes", "1"), "aggregate1")):
                forbidden = root / (label + ".forbidden")
                self.denied(self.invoke(script + f'rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});rs_checkpoint(winner,"{forbidden}");', flags), forbidden, label)
            recovered = self.invoke(script + f'rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});rs_part_bank_retire(bank);rs_drop(winner);objects;', ("--max-node-site-work", str(work)))
            self.retired(recovered); selection.cached_fields(self, self.row(recovered, "rs_part_bank_bnb_cached winner "), declared, observations, "strict")
            data = bytearray(original); struct.pack_into("<Q", data, 8 + 8 * 6, 4); exact = root / "product4.bank"; exact.write_bytes(data)
            good = self.invoke(script.replace(str(saved), str(exact)) + f'rs_part_bank_bnb_cached(winner,bank,{literal.SELECTOR_B});rs_part_bank_retire(bank);rs_drop(winner);objects;')
            self.retired(good); selection.cached_fields(self, self.row(good, "rs_part_bank_bnb_cached winner "), declared, observations, "strict")
            self.assertEqual(saved.read_bytes(), original); self.assertEqual(list(root.glob("*.tmp.*")), [])


def main():
    global OPTIONS
    parser = argparse.ArgumentParser(); parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file():
        parser.error("--larch3 must identify an existing executable")
    try:
        result = unittest.main(argv=[sys.argv[0], *arguments], exit=False).result
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")
        return 0 if result.wasSuccessful() else 1
    finally:
        print(json.dumps(dict(case="part-bank-secondary-donors-cli", cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX, observed_censor_stages=CENSOR_STAGES), sort_keys=True), flush=True)


if __name__ == "__main__":
    sys.exit(main())
