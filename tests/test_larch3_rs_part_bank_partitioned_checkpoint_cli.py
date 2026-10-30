#!/usr/bin/env python3
"""Saved partition-bank intent/order, fresh continuation and bounded rollback."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_v2_oracle as wire
import test_larch3_rs_part_bank_partitioned_cli as resident

literal, old, MODES = resident.literal, resident.old, resident.MODES
CLI_CALLS = 0
CALL_MATRIX = {
    "five_saved_prefix_continuations_direct_controls_and_owned_reloads": 35,
    "version_two_wire_rejections_and_valid_recovery": 34,
    "saved_and_current_resource_censors": 8,
    "exclusive_publication_foreign_paths": 3,
    "rejected_continuation_preserves_saved_input": 2,
}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())


class RsPartBankPartitionedCheckpointCli(unittest.TestCase):
    rows = staticmethod(resident.RsPartBankPartitionedCli.rows)
    row = resident.RsPartBankPartitionedCli.row
    inputs = staticmethod(resident.RsPartBankPartitionedCli.inputs)
    success = resident.RsPartBankPartitionedCli.success
    retired = resident.RsPartBankPartitionedCli.retired
    denied = resident.RsPartBankPartitionedCli.denied
    bank_fields = resident.RsPartBankPartitionedCli.bank_fields
    scientific = resident.RsPartBankPartitionedCli.scientific
    full_score = resident.RsPartBankPartitionedCli.full_score
    checkpoint_and_fresh = resident.RsPartBankPartitionedCli.checkpoint_and_fresh

    def invoke(self, source="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS,
                               "--max-node-site-work", str(old.WORK), "--tile-sites", "1", *flags],
                              input=source, text=True, capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps(dict(case="saved-partition-bank-cli", cli_invocations=CLI_CALLS,
                              expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX),
                         sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    @staticmethod
    def begin(paths):
        return old.load(paths[0], "carrier") + f"rs_part_bank_begin(bank,carrier,{old.ANCHOR},partitioned);rs_drop(carrier);"

    @staticmethod
    def adds(paths, order, target="bank"):
        return "".join(old.load(paths[index], "donor") +
                       f"rs_part_bank_add({target},donor);rs_drop(donor);" for index in order)

    def persist(self, row, domain, declared, version, donors, restored=False):
        self.bank_fields(row, domain, declared, version, donors)
        wanted = dict(status="ready" if restored else "complete", format="larch3_part_bank_v2",
                      scope="part_family_process_persistent", between_operations="1",
                      attempted="1", completed="1", published="1", cancelled="0",
                      query_current_bytes="0", reload_graph_current_bytes="0")
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertGreater(int(row["work"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        if not restored:
            self.assertEqual(tuple(row[key] for key in
                                   ("temporary_created", "temporary_cleaned",
                                    "writer_current_bytes", "reload_fold_current_bytes")), ("1", "1", "0", "0"))

    def scenario(self, root, domain, trees, saved_order, tail):
        paths = self.inputs(root, domain, trees)
        prefix_trees = (trees[0], *(trees[index] for index in saved_order))
        all_trees = (*prefix_trees, *(trees[index] for index in tail))
        prefix, final = literal.family(prefix_trees), literal.family(all_trees)
        prefix_sources, final_sources = wire.contributors(prefix_trees), wire.contributors(all_trees)
        saved, twin, again = (root / name for name in ("saved.bank", "same.bank", "restored-prefix.bank"))
        produced = self.invoke(self.begin(paths) + self.adds(paths, saved_order) +
                               f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_checkpoint(bank,"{twin}");'
                               "rs_part_bank_stats(bank);rs_part_bank_retire(bank);objects;")
        self.retired(produced)
        checkpoints = self.rows(produced, "rs_part_bank_checkpoint bank ")
        self.assertEqual(len(checkpoints), 2)
        for row in checkpoints:
            self.persist(row, domain, prefix, len(prefix_sources), len(prefix_sources) - 1)
        self.assertEqual(saved.read_bytes(), twin.read_bytes())
        wire.verify_saved(self, saved, domain, prefix_sources)
        original = saved.read_bytes()
        duplicate = saved_order[0] if saved_order else tail[0]
        resumed_paths = tuple(root / f"resumed-{index}.pb" for index in range(4))
        direct_paths = tuple(root / f"direct-{index}.pb" for index in range(4))

        script = f'rs_part_bank_restore(restored,"{saved}");rs_part_bank_stats(restored);objects;'
        script += f'rs_part_bank_checkpoint(restored,"{again}");'
        for index, command in enumerate(MODES):
            script += f"{command}(prefix{index},restored);rs_score(prefix{index});rs_drop(prefix{index});"
        script += self.adds(paths, tail, "restored") + self.adds(paths, (duplicate,), "restored")
        script += "rs_part_bank_stats(restored);"
        for index, command in enumerate(MODES):
            script += f"{command}(winner{index},restored);"
        resumed_bank = root / "resumed.bank"
        script += f'rs_part_bank_checkpoint(restored,"{resumed_bank}");rs_part_bank_retire(restored);objects;'
        for index, path in enumerate(resumed_paths):
            script += f'rs_score(winner{index});rs_checkpoint(winner{index},"{path}");rs_drop(winner{index});'
        resumed = self.invoke(script + "objects;")
        self.retired(resumed)
        self.persist(self.row(resumed, "rs_part_bank_restore restored "),
                     domain, prefix, len(prefix_sources), len(prefix_sources) - 1, True)
        self.assertEqual(saved.read_bytes(), original)
        self.assertEqual(again.read_bytes(), original)
        restored_stats = self.rows(resumed, "rs_part_bank_stats restored ")
        self.assertEqual(len(restored_stats), 2)
        self.bank_fields(restored_stats[0], domain, prefix, len(prefix_sources), len(prefix_sources) - 1)
        self.bank_fields(restored_stats[1], domain, final, len(final_sources), len(final_sources) - 1)
        adds = self.rows(resumed, "rs_part_bank_add restored ")
        self.assertEqual(len(adds), len(tail) + 1)
        self.assertEqual((adds[-1]["changed"], adds[-1]["bank_version"], adds[-1]["published"]),
                         ("0", str(len(final_sources)), "0"))
        for index, command in enumerate(MODES):
            _, value = self.scientific(self.row(resumed, command + f" prefix{index} "),
                                      command, domain, prefix, len(prefix_sources), len(prefix_sources) - 1)
            self.full_score(resumed, f"rs_score prefix{index} ", domain, value)
        wire.verify_saved(self, resumed_bank, domain, final_sources)

        direct_bank = root / "direct.bank"
        script = self.begin(paths) + self.adds(paths, (*saved_order, *tail, duplicate))
        script += "rs_part_bank_stats(bank);"
        for index, command in enumerate(MODES):
            script += f"{command}(winner{index},bank);"
        script += f'rs_part_bank_checkpoint(bank,"{direct_bank}");rs_part_bank_retire(bank);objects;'
        for index, path in enumerate(direct_paths):
            script += f'rs_score(winner{index});rs_checkpoint(winner{index},"{path}");rs_drop(winner{index});'
        direct = self.invoke(script + "objects;")
        self.retired(direct)
        self.assertEqual(resumed_bank.read_bytes(), direct_bank.read_bytes())
        for index, command in enumerate(MODES):
            r = self.row(resumed, command + f" winner{index} ")
            d = self.row(direct, command + f" winner{index} ")
            tree, value = self.scientific(r, command, domain, final, len(final_sources), len(final_sources) - 1)
            self.scientific(d, command, domain, final, len(final_sources), len(final_sources) - 1)
            self.full_score(resumed, f"rs_score winner{index} ", domain, value)
            self.full_score(direct, f"rs_score winner{index} ", domain, value)
            decision = ("total", "ua", "selected_partition", "selected_partition_derivation",
                        "selected_derivation", "left_choice", "right_choice", "candidates_scored",
                        "covered_derivations", "bounds", "pruned_prefixes", "incumbents_verified")
            self.assertEqual(tuple(r[key] for key in decision), tuple(d[key] for key in decision))
            self.assertEqual(resumed_paths[index].read_bytes(), direct_paths[index].read_bytes())
            self.checkpoint_and_fresh(resumed, resumed_paths[index], f"winner{index}", tree, domain, value)
        for actual in (resumed, direct):
            inventories = self.rows(actual, "objects ")
            self.assertEqual(tuple(inventories[-2][key] for key in ("graphs", "folds", "has_part_bank")),
                             ("0", "4", "0"))

    def test_saved_prefix_intent_order_all_modes_continuation_and_owned_outputs(self):
        ordinary = old.data()
        cases = ((ordinary, literal.four_sources(), (), (1, 2, 3)),
                 (ordinary, literal.four_sources(), (1,), (2, 3)),
                 (ordinary, literal.four_sources(), (1, 2, 3), ()),
                 (ordinary, literal.five_sources(), (2,), (1,)),
                 (literal.tie_data(), literal.five_sources(), (1,), (2,)))
        for domain, trees, saved_order, tail in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-bank-v2-sequence-") as temporary:
                self.scenario(Path(temporary), domain, trees, saved_order, tail)

    def saved_four(self, root):
        domain, trees = old.data(), literal.four_sources()
        paths = self.inputs(root, domain, trees)
        saved = root / "saved.bank"
        actual = self.invoke(self.begin(paths) + self.adds(paths, (1, 2, 3)) +
                             f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
        self.retired(actual)
        wire.verify_saved(self, saved, domain, trees)
        return saved, domain, trees, paths

    def test_version_two_structural_semantic_corruption_and_valid_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-v2-wire-") as temporary:
            root = Path(temporary); saved, domain, trees, _ = self.saved_four(root)
            original = saved.read_bytes(); decoded = wire.decode(original)
            bad, forbidden = root / "bad.bank", root / "suffix.bank"
            frame0, frame1 = decoded["frame_offsets"][:2]
            row1 = 168 + 48
            patches = ((8, 3), (16, 2), (24, 99), (32, 65), (40, 65), (48, 0), (56, 0), (64, 1),
                       (144, 0), (152, 0), (152, 66), (160, 3), (160, (1 << 64) - 1),
                       (168, 3), (168 + 24, 0), (row1 + 32, 0), (row1 + 40, 2),
                       (decoded["member_blocks"][0], 5), (decoded["name_lengths"][0], (1 << 64) - 1),
                       (frame0, 1), (frame1, 0), (frame0 + 8, 99),
                       (frame0 + 16, 2), (frame0 + 24, (1 << 64) - 1))
            variants = [original[:7], original[:144], original[:168], original[:-1], original + b"\0"]
            variants += [wire.word_at(original, offset, value) for offset, value in patches]
            payload = decoded["frames"][1][3]
            self.assertIn(b"synthetic-rs-stage1", payload)
            changed = payload.replace(b"synthetic-rs-stage1", b"synthetic-rs-stage2")
            start = decoded["payload_offsets"][1]
            variants.append(original[:start] + changed + original[start + len(payload):])
            for offset in (0, len(original) - 1):
                changed = bytearray(original); changed[offset] ^= 0x40; variants.append(bytes(changed))
            self.assertEqual(len(variants), 32)
            for contents in variants:
                bad.write_bytes(contents)
                actual = self.invoke(f'rs_part_bank_restore(restored,"{bad}");rs_part_bank_checkpoint(restored,"{forbidden}");')
                self.denied(actual, forbidden)
                self.assertEqual(self.rows(actual, "rs_part_bank_restore restored "), [])
                self.assertEqual(bad.read_bytes(), contents)
                self.assertEqual(saved.read_bytes(), original)
                self.assertEqual(list(root.glob("*.tmp.*")), [])
            valid = self.invoke(f'rs_part_bank_restore(restored,"{saved}");rs_part_bank_retire(restored);objects;')
            self.retired(valid)

    def test_saved_and_current_resource_censors_with_valid_recovery(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-v2-limits-") as temporary:
            root = Path(temporary); saved, domain, trees, _ = self.saved_four(root)
            original = saved.read_bytes()
            script = f'rs_part_bank_restore(restored,"{saved}");rs_part_bank_retire(restored);objects;'
            baseline = self.invoke(script); self.retired(baseline)
            work = int(self.row(baseline, "rs_part_bank_restore restored ")["work"])
            exact = self.invoke(script, ("--max-node-site-work", str(work))); self.retired(exact)
            self.assertEqual(int(self.row(exact, "rs_part_bank_restore restored ")["work"]), work)
            denied = self.invoke(script, ("--max-node-site-work", str(work - 1)))
            self.denied(denied)
            self.assertEqual(self.rows(denied, "rs_part_bank_restore restored "), [])
            for flags in (("--controller-bytes", "1"), ("--working-bytes", "1"), ("--score-bytes", "1")):
                failed = self.invoke(script, flags)
                self.denied(failed)
                self.assertEqual(self.rows(failed, "rs_part_bank_restore restored "), [])
            self.assertEqual(saved.read_bytes(), original)
            final = self.invoke(script); self.retired(final)
            self.persist(self.row(final, "rs_part_bank_restore restored "),
                         domain, literal.family(trees), 4, 3, True)

    def test_exclusive_publication_foreign_files_directories_and_symlinks(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-v2-publish-") as temporary:
            root = Path(temporary); domain, trees = old.data(), literal.four_sources()
            paths = self.inputs(root, domain, trees)
            foreign = root / "foreign"; foreign.write_bytes(b"caller-owned-original")
            directory = root / "directory"; directory.mkdir()
            link = root / "link"; link.symlink_to(foreign.name)
            for path in (foreign, directory, link):
                script = self.begin(paths) + self.adds(paths, (1,)) + f'rs_part_bank_checkpoint(bank,"{path}");'
                actual = self.invoke(script)
                self.denied(actual)
                self.assertEqual(self.rows(actual, "rs_part_bank_checkpoint bank "), [])
                self.assertEqual(foreign.read_bytes(), b"caller-owned-original")
                self.assertTrue(directory.is_dir())
                self.assertTrue(link.is_symlink())
                self.assertEqual(link.readlink(), Path(foreign.name))
                self.assertEqual(list(root.glob(path.name + ".tmp.*")), [])

    def test_rejected_continuation_preserves_input_and_prior_owned_witness(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-v2-reject-") as temporary:
            root = Path(temporary); saved, domain, trees, _ = self.saved_four(root)
            original = saved.read_bytes()
            changed = [list(row) for row in domain[1]]; changed[7][7] = 4
            bad = root / "incompatible.pb"
            bad.write_bytes(old.encoded(trees[1], domain[0], tuple(map(tuple, changed))))
            forbidden = root / "unpublished.bank"
            script = f'rs_part_bank_restore(restored,"{saved}");rs_part_bank_bnb_cached_early(winner,restored);'
            script += "rs_score(winner);rs_drop(winner);" + old.load(bad, "bad")
            actual = self.invoke(script + f'rs_part_bank_add(restored,bad);rs_part_bank_checkpoint(restored,"{forbidden}");')
            self.denied(actual, forbidden)
            self.assertEqual(self.rows(actual, "rs_part_bank_add restored "), [])
            self.scientific(self.row(actual, MODES[3] + " winner "), MODES[3],
                            domain, literal.family(trees), 4, 3)
            self.assertEqual(saved.read_bytes(), original)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
