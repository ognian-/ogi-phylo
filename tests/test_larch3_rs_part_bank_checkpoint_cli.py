#!/usr/bin/env python3
"""Process-persistent bank family, checked independently of native RS rows."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import test_larch3_rs_part_bank_cli as bank
from test_larch3_rs_checkpoint_cli import wire_checkpoint

CLI_CALLS = 0
# Four complete cross-process scientific sequences (4 each), framing controls
# (1 producer + 21 rejections + 1 valid restore), runtime controls (7), and
# authored submission recognition (4 accepted + 16 rejected).
EXPECTED_CLI_CALLS = 66


def wire_bank(path):
    """Independent fixed-little-endian framing and complete metadata decoder."""
    data = path.read_bytes()
    at = 0

    def raw(size):
        nonlocal at
        if size > len(data) - at:
            raise ValueError("truncated bank fixture")
        result = data[at:at + size]
        at += size
        return result

    def word():
        return struct.unpack("<Q", raw(8))[0]

    if raw(8) != b"L3PBANK\0":
        raise ValueError("bad bank header")
    header = tuple(word() for _ in range(17))
    groups, offsets = [], []
    for _ in range(3):
        offsets.append(at)
        count = word()
        names = []
        for _ in range(count):
            names.append(raw(word()))
        groups.append(tuple(names))
    frames, frame_offsets = [], []
    for _ in range(header[3] + 1):
        frame_offsets.append(at)
        ordinal, normalization, policy, size = (word() for _ in range(4))
        frames.append((ordinal, normalization, policy, raw(size)))
    if raw(8) != b"L3PBEND\0" or at != len(data):
        raise ValueError("bad bank trailer")
    return header, tuple(groups), tuple(frames), tuple(offsets), tuple(frame_offsets)


def patch_word(data, offset, value):
    result = bytearray(data)
    struct.pack_into("<Q", result, offset, value)
    return bytes(result)


class RsPartBankCheckpointCli(unittest.TestCase):
    # Reuse only the historical assertion/helper methods, not its test cases.
    rows = staticmethod(bank.RsPartBankCli.rows)
    inputs = staticmethod(bank.RsPartBankCli.inputs)
    row = bank.RsPartBankCli.row
    successful = bank.RsPartBankCli.successful
    retired = bank.RsPartBankCli.retired
    bank_fields = bank.RsPartBankCli.bank_fields
    scientific = bank.RsPartBankCli.scientific
    checkpoint = bank.RsPartBankCli.checkpoint

    def invoke(self, source="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *bank.LIMITS,
                               "--max-node-site-work", str(bank.WORK), "--tile-sites", "1", *flags],
                              input=source, text=True, capture_output=True, timeout=45)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "part-bank-checkpoint-cli", "cli_invocations": CLI_CALLS,
                          "expected_cli_invocations": EXPECTED_CLI_CALLS}, sort_keys=True))
        if CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")

    def begin(self, paths):
        return bank.load(paths[0], "carrier") + f'rs_part_bank_begin(bank,carrier,{bank.anchor()});rs_drop(carrier);'

    def adds(self, paths, order):
        return "".join(bank.load(paths[i], "donor") + 'rs_part_bank_add(bank,donor);rs_drop(donor);' for i in order)

    @staticmethod
    def domain_order(order):
        left, right = [0], [0]
        for i in order:
            a, b = bank.PAIRS[i]
            if a not in left:
                left.append(a)
            if b not in right:
                right.append(b)
        return tuple(left), tuple(right)

    def persist_fields(self, row, *, restored, version, donors):
        expected = dict(status="ready" if restored else "complete", scope="part_family_process_persistent",
                        format="larch3_part_bank_v1", between_operations="1", attempted="1",
                        completed="1", published="1", bank_version=str(version), donor_count=str(donors))
        self.assertEqual({key: row[key] for key in expected}, expected)
        self.assertGreater(int(row["wire_bytes"]), 0)
        self.assertGreater(int(row["work"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertEqual(row["query_current_bytes"], "0")
        self.assertEqual(row["reload_graph_current_bytes"], "0")
        if not restored:
            self.assertEqual((row["temporary_created"], row["temporary_cleaned"], row["writer_current_bytes"], row["reload_fold_current_bytes"]),
                             ("1", "1", "0", "0"))

    def verify_bank_file(self, root, saved, domain, order):
        header, groups, frames, _, _ = wire_bank(saved)
        left, right = self.domain_order(order)
        values, _, classes, _ = bank.oracle(domain, left, right)
        self.assertEqual(header[:4], (1, 1, len(order) + 1, len(order)))
        self.assertEqual(header[10:], (9, len(domain[0]), len(classes), len(left), len(right), *values[0]))
        self.assertEqual(groups, tuple(tuple(bank.name(chr(97 + i)).encode() for i in group)
                                       for group in (range(7), range(4), range(4, 7))))
        self.assertEqual(tuple(frame[:3] for frame in frames), tuple((i, 1, 1) for i in range(len(order) + 1)))
        for frame, source in zip(frames, (0, *order)):
            payload = root / "independent-payload.pb"
            payload.write_bytes(frame[3])
            reference, identity, observations, topology = wire_checkpoint(payload)
            self.assertEqual((reference, identity), (domain[0].encode(), bank.IDENTITY))
            self.assertEqual(observations, {bank.name(chr(97 + leaf)).encode(): masks for leaf, masks in enumerate(domain[1])})
            self.assertEqual(topology, bank.named(bank.display(*bank.PAIRS[source], donor=source != 0)))
            payload.unlink()
        self.assertEqual(list(root.glob("*.tmp.*")), [])

    def query_script(self, target, paths):
        return "".join(f'{mode}(winner,{target});rs_score(winner);rs_checkpoint(winner,"{path}");rs_drop(winner);'
                       for mode, path in zip(bank.MODES, paths))

    def scenario(self, root, domain, order, flags):
        paths = self.inputs(root, domain)
        saved = root / "family.bank"
        path_constants = f'const saved_file="{saved}";const saved_alias=saved_file;'
        produced = self.invoke(path_constants + self.begin(paths) + self.adds(paths, order[:2]) +
                               'rs_part_bank_checkpoint(bank,saved_alias);rs_part_bank_stats(bank);rs_part_bank_retire(bank);objects;', flags)
        self.retired(produced)
        self.persist_fields(self.row(produced, "rs_part_bank_checkpoint bank "), restored=False, version=3, donors=2)
        self.assertEqual(int(self.row(produced, "rs_part_bank_checkpoint bank ")["wire_bytes"]), saved.stat().st_size)
        self.verify_bank_file(root, saved, domain, order[:2])

        resumed_paths = tuple(root / f"resumed-{i}.pb" for i in range(4))
        prefix = path_constants + 'rs_part_bank_restore(restored,saved_alias);rs_part_bank_stats(restored);objects;'
        prefix += "".join(f'{mode}(winner,restored);rs_drop(winner);' for mode in bank.MODES)
        prefix += self.adds(paths, order[2:]).replace("(bank,donor)", "(restored,donor)")
        prefix += self.adds(paths, order[:1]).replace("(bank,donor)", "(restored,donor)")
        resumed = self.invoke(prefix + 'rs_part_bank_stats(restored);' + self.query_script("restored", resumed_paths) +
                              'rs_part_bank_retire(restored);objects;', flags)
        self.retired(resumed)
        self.persist_fields(self.row(resumed, "rs_part_bank_restore restored "), restored=True, version=3, donors=2)
        old_left, old_right = self.domain_order(order[:2])
        for mode in bank.MODES:
            self.scientific(self.rows(resumed, mode + " winner ")[0], mode, domain, 3, old_left, old_right)
        self.assertEqual([(r["graphs"], r["folds"], r["has_part_bank"]) for r in self.rows(resumed, "objects ")],
                         [("0", "0", "1"), ("0", "0", "0")])
        added = self.rows(resumed, "rs_part_bank_add restored ")
        self.assertEqual([(r["before_version"], r["bank_version"], r["changed"], r["published"]) for r in added],
                         [("3", "4", "1", "1"), ("4", "5", "1", "1"), ("5", "5", "0", "0")])
        direct_paths = tuple(root / f"direct-{i}.pb" for i in range(4))
        direct = self.invoke(self.begin(paths) + self.adds(paths, order) + self.query_script("bank", direct_paths) +
                             'rs_part_bank_retire(bank);objects;', flags)
        self.retired(direct)
        left, right = self.domain_order(order)
        answers = []
        for mode, resumed_path, direct_path in zip(bank.MODES, resumed_paths, direct_paths):
            r = self.rows(resumed, mode + " winner ")[-1]
            expected, tree = self.scientific(r, mode, domain, 5, left, right)
            self.scientific(self.row(direct, mode + " winner "), mode, domain, 5, left, right)
            self.assertEqual(resumed_path.read_bytes(), direct_path.read_bytes())
            for path in (resumed_path, direct_path):
                reference, identity, observations, topology = wire_checkpoint(path)
                self.assertEqual((reference, identity), (domain[0].encode(), bank.IDENTITY))
                self.assertEqual(observations, {bank.name(chr(97 + leaf)).encode(): masks for leaf, masks in enumerate(domain[1])})
                self.assertEqual(topology, bank.named(tree))
            comparable = ("total", "ua", "selected_derivation", "left_choice", "right_choice", "candidates_scored",
                          "covered_derivations", "bounds", "pruned_prefixes", "incumbents_verified", "optimization_work")
            direct_row = self.row(direct, mode + " winner ")
            self.assertEqual(tuple(r[k] for k in comparable), tuple(direct_row[k] for k in comparable))
            answers.append(expected)
        # A fourth genuinely fresh process owns only a fixed emitted result,
        # after both family producers and every original source have retired.
        fresh = self.invoke(bank.load(resumed_paths[-1], "fixed") + 'rs_score(fixed);rs_drop(fixed);objects;', flags)
        self.retired(fresh)
        row = self.row(fresh, "rs_score fixed ")
        self.assertEqual((int(row["total"]), int(row["ua"])), answers[-1])

    def test_cross_process_continue_exact_order_all_modes_observations_total_ties(self):
        ordinary = bank.data()
        values, selected, classes, _ = bank.oracle(ordinary)
        self.assertEqual((len(values), selected, len(classes)), (15, 8, 27))
        self.assertEqual(values, tuple((n, 2) for n in (70, 69, 62, 70, 69, 62, 66, 65, 58, 66, 65, 58, 66, 65, 58)))
        tied = "A", tuple((m,) for m in (1, 1, 2, 2, 1, 1, 2, 2, 15))
        tied_values, tied_selected, _, _ = bank.oracle(tied)
        self.assertEqual((tied_selected, tied_values[0]), (0, (3, 1)))
        self.assertTrue(any(total == 3 and ua == 0 for total, ua in tied_values[1:]))
        tail = "ACG", ((2, 15, 15),) * 9
        _, _, _, prediction = bank.oracle(tail, early=True)
        self.assertEqual((prediction["bound_early_cuts"], prediction["bound_skipped_classes"]), (5, 10))
        cases = ((ordinary, (1, 2, 3, 4), ("--storage", "chain", "--workers", "1")),
                 (ordinary, (4, 3, 2, 1), ("--storage", "cdra", "--workers", "4")),
                 (tied, (1, 2, 3, 4), ()), (tail, (1, 2, 3, 4), ()))
        for domain, order, flags in cases:
            with tempfile.TemporaryDirectory(prefix="ogi-bank-process-") as temporary:
                self.scenario(Path(temporary), domain, order, flags)

    def denied(self, actual, committed, prefix, forbidden):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertEqual(self.rows(actual, prefix), [])
        self.assertFalse(forbidden.exists())

    def test_wire_rejections_stop_suffix_and_leave_input_and_outputs_owned(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-wire-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, bank.data())
            saved, bad, forbidden = root / "saved.bank", root / "bad.bank", root / "suffix.bank"
            produced = self.invoke(self.begin(paths) + self.adds(paths, (1, 2)) +
                                   f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
            self.retired(produced)
            original = saved.read_bytes()
            _, _, _, groups, frames = wire_bank(saved)
            variants = [original[:7], original[:144], original[:-1], original + b"\0"]
            variants += [patch_word(original, at, value) for at, value in
                         ((8, 2), (16, 2), (24, 2), (32, 65), (40, 65), (48, 65), (56, 100001),
                          (groups[0], 6), (groups[1] + 8, (1 << 64) - 1),
                          (frames[0], 1), (frames[1], 0), (frames[0] + 8, 3), (frames[0] + 16, 2),
                          (frames[0] + 24, (1 << 64) - 1))]
            for at in (0, groups[0] + 16, len(original) - 1):
                modified = bytearray(original)
                modified[at] ^= 0x40
                variants.append(bytes(modified))
            self.assertEqual(len(variants), 21)
            for contents in variants:
                bad.write_bytes(contents)
                actual = self.invoke(f'rs_part_bank_restore(restored,"{bad}");rs_part_bank_checkpoint(restored,"{forbidden}");')
                self.denied(actual, 0, "rs_part_bank_restore ", forbidden)
                self.assertEqual(bad.read_bytes(), contents)
                self.assertEqual(saved.read_bytes(), original)
                self.assertEqual(list(root.glob("*.tmp.*")), [])
            valid = self.invoke(f'rs_part_bank_restore(restored,"{saved}");rs_part_bank_retire(restored);objects;')
            self.retired(valid)

    def test_namespace_exclusive_output_and_restore_resource_censors(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-runtime-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, bank.data())
            saved, forbidden = root / "saved.bank", root / "suffix.bank"
            produced = self.invoke(self.begin(paths) + self.adds(paths, (1, 2)) +
                                   f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_retire(bank);objects;')
            self.retired(produced)
            original = saved.read_bytes()
            setup = self.begin(paths)
            collision = self.invoke(setup + f'rs_part_bank_checkpoint(bank,"{saved}");rs_part_bank_checkpoint(bank,"{forbidden}");')
            self.denied(collision, setup.count(";"), "rs_part_bank_checkpoint ", forbidden)
            self.assertEqual(saved.read_bytes(), original)
            occupied = bank.load(paths[0], "occupied")
            rejected = self.invoke(occupied + f'rs_part_bank_restore(occupied,"{saved}");rs_part_bank_checkpoint(occupied,"{forbidden}");')
            self.denied(rejected, occupied.count(";"), "rs_part_bank_restore ", forbidden)
            existing = self.invoke(setup + f'rs_part_bank_restore(second,"{saved}");rs_part_bank_checkpoint(second,"{forbidden}");')
            self.denied(existing, setup.count(";"), "rs_part_bank_restore ", forbidden)
            for flags in (("--controller-bytes", "64"), ("--working-bytes", "64"), ("--score-bytes", "64")):
                actual = self.invoke(f'rs_part_bank_restore(restored,"{saved}");rs_part_bank_checkpoint(restored,"{forbidden}");', flags)
                self.denied(actual, 0, "rs_part_bank_restore ", forbidden)
                self.assertEqual(saved.read_bytes(), original)
                self.assertEqual(list(root.glob("*.tmp.*")), [])

    def test_two_authored_forms_submission_atomicity_without_quota_growth(self):
        with tempfile.TemporaryDirectory(prefix="ogi-bank-syntax-") as temporary:
            script = Path(temporary) / "commands.l3"
            valid = ('rs_part_bank_checkpoint(bank,"/tmp/example.bank");',
                     'rs_part_bank_restore(bank,"/tmp/example.bank");',
                     'const file="/tmp/a";const alias=file;rs_part_bank_checkpoint(bank,alias);rs_part_bank_restore(restored,alias);',
                     'rs_part_bank_checkpoint(b,"a");rs_part_bank_restore(c,"a");rs_part_bank_stats(c);')
            for source in valid:
                script.write_text(source, encoding="ascii")
                actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
            invalid = []
            for command in ("rs_part_bank_checkpoint", "rs_part_bank_restore"):
                invalid += [f'{command}();', f'{command}(b);', f'{command}(b,"a",c);',
                            f'{command}("b","a");', f'{command}(b,a);', f'{command}(b,7);',
                            f'{command}(b,"a") objects;', f'{command}(b,,"a");']
            self.assertEqual(len(invalid), 16)
            for source in invalid:
                script.write_text("help;" + source, encoding="ascii")
                actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                self.assertIn("committed_commands=0;", actual.stderr)
                self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
