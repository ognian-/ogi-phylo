#!/usr/bin/env python3
"""Independent App347 process continuation and owned scientific witnesses.

Public command/wire declarations and closed tuple/state/wire oracles only.
An archive's checksum validates bytes, not a forged computation history.
"""
import argparse
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
import test_larch3_rs_spr_descent_cli as held
from test_larch3_rs_joint_profiles_cli import encoded, objective
from test_larch3_rs_spr_sweep_cli import neighborhood, clades, named
from test_larch3_rs_checkpoint_cli import wire_checkpoint

WORK = 1000000000
NONE = (1 << 64) - 1
ATTEMPTS = 0
SEARCH = ("work", "prepare_work", "seed_work", "search_work", "cuts", "moves",
          "cuts_completed", "moves_scored", "classes_completed", "target_class_cells",
          "reuse_work", "reuse_copy_bytes", "reuse_buffer_bytes", "frozen_cache_bytes",
          "frozen_cache_ready", "frozen_cache_hits", "frozen_outside_cache_bytes",
          "frozen_outside_cache_ready", "frozen_outside_reuse_cells", "selected_cut", "selected_target")


@lru_cache(maxsize=1)
def truth():
    reference, masks = held.data()
    answer = neighborhood(held.SOURCE, reference, masks)
    assert (answer["seed"], answer["score"], answer["cut"], answer["target"],
            answer["cuts"], answer["moves"]) == ((7, 1), (5, 1), 0, 2, 10, 68)
    return answer


def prefix(source):
    return f'load(raw,"{source}");rs_fold_input(carrier,raw);drop(raw);'


def fnv(body):
    value = 14695981039346656037
    for byte in body:
        value = ((value ^ byte) * 1099511628211) & NONE
    return value


def public_frame(path):
    data = path.read_bytes()
    assert 24 < len(data) <= 1 << 20
    assert data[:8] == b"L3SPRST\0" and data[-8:] == b"L3SPEND\0"
    assert struct.unpack_from("<Q", data, 8) == (1,)
    length, checksum = struct.unpack_from("<QQ", data, len(data) - 24)
    assert length == len(data) - 24 and fnv(data[:-24]) == checksum
    assert struct.unpack_from("<Q", data, 16) == (1,)
    limits = struct.unpack_from("<8Q", data, 24)
    assert struct.unpack_from("<Q", data, 88) == (2,)
    cursor = struct.unpack_from("<7Q", data, 96)
    assert struct.unpack_from("<QQ", data, 152) == (3, 60)
    counters = struct.unpack_from("<60Q", data, 168)
    flags = struct.unpack_from("<Q", data, 648)[0]
    assert flags & 7 == 7 and flags & ~31 == 0
    # Skip public count-shaped identity/tree sections, then sum encoded cache
    # WORDS times their public widths. This is only a decoded-copy lower bound.
    at = 656
    def take(count):
        nonlocal at
        assert 0 <= count <= length - at
        begin = at;at += count
        return begin
    def u64():
        return struct.unpack_from("<Q", data, take(8))[0]
    assert u64() == 4
    nodes, leaves, sites, classes = (u64() for _ in range(4))
    assert nodes <= length // 8 and leaves <= nodes and sites <= length // 8 and classes <= sites
    take(u64())
    for _ in range(leaves):
        take(u64())
    take(classes * (3 * 8 + leaves));take(sites * 8)
    assert u64() == 5 and u64() == nodes
    take(nodes * 6 * 8);take(u64() * 8);take(u64() * 8)
    decoded_payload_bytes = 0
    for tag in (6, 7):
        assert u64() == tag
        width, words = u64(), u64()
        assert width in (0, 2, 8) and (width or words == 0)
        take(width * words)
        decoded_payload_bytes += width * words
    assert at == length
    return dict(bytes=data, limits=limits, cursor=cursor, counters=counters,
                sha256=hashlib.sha256(data).hexdigest(), decoded_payload_bytes=decoded_payload_bytes)


class RsSprSessionPersistenceCli(unittest.TestCase):
    def invoke(self, program, flags=()):
        global ATTEMPTS
        ATTEMPTS += 1
        result = subprocess.run([str(OPTIONS.larch3), *LIMITS,
                                 "--max-node-site-work", str(WORK), "--tile-sites", "2", *flags],
                                input=program, text=True, capture_output=True, timeout=45)
        print(f"rs_spr_persistence_cli attempt={ATTEMPTS} exit={result.returncode}", flush=True)
        return result

    @staticmethod
    def rows(result, command):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in result.stdout.splitlines() if line.startswith(command + " ")]

    def row(self, result, command):
        values = self.rows(result, command)
        self.assertEqual(len(values), 1, result.stdout)
        return values[0]

    def retired(self, result):
        self.assertEqual((result.returncode, result.stderr), (0, ""), result.stdout)
        last = self.rows(result, "objects")[-1]
        self.assertEqual(tuple(last[key] for key in
                               ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    def persistence(self, row, restored, frame):
        wanted = dict(status="incomplete", phase="paused", scope="unfinished_fullpattern_spr",
                      trusted_saved_computation="1", persistence_completed="1",
                      archive_published="0" if restored else "1", restored=str(int(restored)),
                      integrity_checked=str(int(restored)), carrier_matched=str(int(restored)),
                      search_completed="0", neighborhood_complete="0", seed_verified="1",
                      seed_total="7", seed_ua="1", cancelled="0")
        self.assertEqual({key: row[key] for key in wanted}, wanted)
        self.assertEqual(int(row["bytes"]), len(frame["bytes"]))
        self.assertEqual(int(row["mapped_bytes"]), len(frame["bytes"]) if restored else 0)
        self.assertEqual(int(row["saved_query_limit_bytes"]), frame["limits"][0])
        self.assertEqual(int(row["search_max_work"]), frame["limits"][1])
        self.assertEqual(int(row["search_work"]), frame["counters"][41])
        self.assertEqual(tuple(int(row[key]) for key in ("advances", "next_source", "completed_batches")),
                         frame["cursor"][:3])
        self.assertEqual(int(row["work"]), sum(int(row[key]) for key in
                          ("identity_work", "structure_work", "cache_work", "io_work", "rebuild_work")))
        self.assertLessEqual(int(row["query_peak_bytes"]), int(row["saved_query_limit_bytes"]))
        if restored:
            self.assertGreaterEqual(int(row["copy_bytes"]), frame["decoded_payload_bytes"])
        self.assertTrue(all(key not in row for key in ("optimal", "converged", "verified", "total", "ua")))

    def scientific_checkpoint(self, result, path, expected_tree, expected_score):
        row = self.row(result, "rs_checkpoint")
        total, ua = expected_score
        self.assertEqual(tuple(row[key] for key in
                               ("completed", "verified", "published", "total", "ua", "verified_total", "verified_ua")),
                         ("1", "1", "1", str(total), str(ua), str(total), str(ua)))
        reference, masks = held.data()
        ref, identity, observations, actual_tree = wire_checkpoint(path)
        self.assertEqual((ref, identity), (reference.encode(), b"synthetic-rs-stage1"))
        self.assertEqual(observations, {named(chr(97 + leaf)): tuple(values) for leaf, values in enumerate(masks)})
        self.assertEqual(clades(actual_tree), clades(named(expected_tree)))
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(c) for c in part)
        self.assertEqual(objective(unname(actual_tree), reference, masks), expected_score)
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])

    def producer(self, source, archive, batch=1, flags=()):
        result = self.invoke(prefix(source) + f"rs_spr_begin(search,carrier,{batch});"
                             "rs_spr_advance(search,1);rs_spr_status(search);"
                             f'const target="{archive}";const alias=target;rs_spr_checkpoint(search,alias);'
                             "rs_spr_status(search);rs_drop(carrier);rs_spr_drop(search);objects;", flags)
        self.retired(result)
        frame = public_frame(archive)
        save = self.row(result, "rs_spr_checkpoint")
        self.persistence(save, False, frame)
        status = self.rows(result, "rs_spr_status")
        self.assertEqual(len(status), 2)
        self.assertEqual({key: status[0][key] for key in SEARCH}, {key: status[1][key] for key in SEARCH})
        self.assertEqual(int(status[0]["work"]), int(save["search_work"]))
        self.assertEqual(list(archive.parent.glob(archive.name + ".tmp.*")), [])
        return result, frame

    def continuation(self, source, archive, owned, chunk, flags=(), control=False, batch=1):
        first = f"rs_spr_begin(search,carrier,{batch});rs_spr_advance(search,1);" if control else f'rs_spr_restore(search,carrier,"{archive}");'
        suffix = (f"rs_spr_advance(search,{chunk});" * 12 if chunk != NONE else f"rs_spr_advance(search,{NONE});")
        return self.invoke(prefix(source) + first + "rs_spr_status(search);rs_drop(carrier);"
                           "rs_spr_advance(search,0);" + suffix +
                           "rs_spr_finish(winner,search);rs_spr_drop(search);rs_score(winner);"
                           f'rs_checkpoint(winner,"{owned}");rs_drop(winner);objects;', flags)

    def test_fresh_process_prefix_suffix_and_owned_witness(self):
        answer = truth()
        cases = (("chain", "1", 1, 1), ("cdra", "4", 1, 7),
                 ("chain", "4", 2, 2), ("cdra", "1", 2, NONE))
        with tempfile.TemporaryDirectory(prefix="ogi-spr-process-restore-") as temporary:
            root = Path(temporary);source = root / "source.pb"
            source.write_bytes(encoded(held.SOURCE, *held.data()))
            for serial, (storage, workers, batch, chunk) in enumerate(cases):
                with self.subTest(storage=storage, workers=workers, batch=batch, chunk=chunk):
                    archive, owned, control_owned = (root / f"{serial}.{suffix}" for suffix in ("state", "pb", "control.pb"))
                    flags = ("--storage", storage, "--workers", workers)
                    producer, frame = self.producer(source, archive, batch, flags)
                    if serial == 0:
                        self.assertGreater(frame["decoded_payload_bytes"], 0)
                    restore_path = archive
                    if serial == 1:
                        restore_path = root / "regular-symlink.state";restore_path.symlink_to(archive)
                    resumed = self.continuation(source, restore_path, owned, chunk, flags, batch=batch)
                    control = self.continuation(source, archive, control_owned, chunk, flags, True, batch)
                    self.retired(resumed);self.retired(control)
                    restored = self.row(resumed, "rs_spr_restore");self.persistence(restored, True, frame)
                    final, direct = self.row(resumed, "rs_spr_finish"), self.row(control, "rs_spr_finish")
                    self.assertEqual({key: final[key] for key in SEARCH}, {key: direct[key] for key in SEARCH})
                    self.assertEqual(tuple(final[key] for key in ("phase", "status", "stop", "completed", "verified", "published", "retained_total", "retained_ua", "selected_cut", "selected_target", "source_current")),
                                     ("finished", "complete", "none", "1", "1", "1", "5", "1", "0", "2", "0"))
                    self.scientific_checkpoint(resumed, owned, answer["tree"], answer["score"])
                    self.scientific_checkpoint(control, control_owned, answer["tree"], answer["score"])
                    self.assertEqual(archive.read_bytes(), frame["bytes"])
                    # A third fresh process loads only the owned result, after
                    # all original source/session handles have retired.
                    reloaded = self.invoke(prefix(owned) + "rs_score(carrier);rs_drop(carrier);objects;", flags)
                    self.retired(reloaded)
                    score = self.row(reloaded, "rs_score")
                    self.assertEqual((score["total"], score["ua"], score["classes"], score["sites"]), ("5", "1", "3", "4"))

    def test_malformed_foreign_caps_and_no_replace(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-archive-errors-") as temporary:
            root = Path(temporary);source, archive = root / "source.pb", root / "good.state"
            source.write_bytes(encoded(held.SOURCE, *held.data()))
            _, frame = self.producer(source, archive)
            payload = frame["bytes"]
            variants = (payload[:7], payload[:-1], payload + b"\0", payload[:24] + bytes((payload[24] ^ 1,)) + payload[25:])
            for serial, value in enumerate(variants):
                bad = root / f"bad-{serial}.state";bad.write_bytes(value)
                result = self.invoke(prefix(source) + f'rs_spr_restore(search,carrier,"{bad}");')
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(self.rows(result, "rs_spr_restore"), [])
                self.assertEqual(bad.read_bytes(), value)
                self.assertNotIn("ownership imbalance", result.stderr)
            changed = root / "different.pb"
            reference, masks = held.data();masks[0][0] = 15
            changed.write_bytes(encoded(held.SOURCE, reference, masks))
            cases = ((prefix(changed), ()), (prefix(source), ("--max-node-site-work", str(WORK - 1))),
                     (prefix(source), ("--tile-sites", "1")), (prefix(source), ("--score-bytes", str((8 << 20) + 1))))
            for beginning, flags in cases:
                result = self.invoke(beginning + f'rs_spr_restore(search,carrier,"{archive}");', flags)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(self.rows(result, "rs_spr_restore"), [])
                self.assertEqual(archive.read_bytes(), payload)
            for name in ("carrier", "raw"):
                beginning = prefix(source) if name == "carrier" else f'load(raw,"{source}");rs_fold_input(carrier,raw);'
                result = self.invoke(beginning + f'rs_spr_restore({name},carrier,"{archive}");')
                self.assertEqual(result.returncode, 1, result.stderr)
            result = self.invoke(prefix(source) + 'rs_spr_begin(search,carrier,1);rs_spr_advance(search,1);' +
                                 f'rs_spr_checkpoint(search,"{archive}");')
            self.assertEqual(result.returncode, 1, result.stderr)
            self.assertEqual(self.rows(result, "rs_spr_checkpoint"), [])
            self.assertEqual(archive.read_bytes(), payload)
            self.assertEqual(list(root.glob("good.state.tmp.*")), [])
            # Begin-only and fully scanned phases are not eligible archives.
            for advance in ("", f"rs_spr_advance(search,{NONE});"):
                absent = root / "ineligible.state"
                result = self.invoke(prefix(source) + "rs_spr_begin(search,carrier,1);" + advance +
                                     f'rs_spr_checkpoint(search,"{absent}");')
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertFalse(absent.exists())

    def test_restored_frozen_work_hard_stop_is_verified_seed(self):
        global ATTEMPTS
        with tempfile.TemporaryDirectory(prefix="ogi-spr-saved-cap-") as temporary:
            root = Path(temporary);source = root / "source.pb";source.write_bytes(encoded(held.SOURCE, *held.data()))
            archive, owned = root / "limited.state", root / "seed.pb"
            ATTEMPTS += 1
            produced = subprocess.run([str(OPTIONS.archive_producer), "--archive-producer", str(source), str(archive)],
                                      text=True, capture_output=True, timeout=45)
            print(f"rs_spr_persistence_archive_producer attempt={ATTEMPTS} exit={produced.returncode}", flush=True)
            self.assertEqual((produced.returncode, produced.stderr), (0, ""), produced.stdout)
            metadata = json.loads(produced.stdout)
            self.assertEqual(metadata["status"], "SAVED_GENUINE_PAUSED_LOW_CAP")
            cap = metadata["search_max_work"]
            self.assertEqual(cap, metadata["search_work"] + 1)
            self.assertLess(cap, WORK)
            self.assertEqual((metadata["seed_total"], metadata["seed_ua"]), (7, 1))
            frame = public_frame(archive)
            self.assertEqual(frame["limits"][1], cap)
            self.assertEqual(frame["limits"][0], metadata["saved_query_limit_bytes"])
            self.assertEqual((len(frame["bytes"]), frame["counters"][41]),
                             (metadata["bytes"], metadata["search_work"]))
            actual = self.continuation(source, archive, owned, NONE)
            self.retired(actual);restored = self.row(actual, "rs_spr_restore");self.persistence(restored, True, frame)
            final = self.row(actual, "rs_spr_finish")
            self.assertEqual(tuple(final[key] for key in ("status", "stop", "completed", "retained_is_seed", "retained_total", "retained_ua", "improved", "plateau")),
                             ("incomplete", "resource_limit", "0", "1", "7", "1", "0", "0"))
            self.assertLessEqual(int(final["work"]), cap)
            self.assertGreater(int(restored["work"]), 1)
            self.scientific_checkpoint(actual, owned, held.SOURCE, (7, 1))


if __name__ == "__main__":
    parser = argparse.ArgumentParser();parser.add_argument("--larch3", type=Path, required=True)
    parser.add_argument("--archive-producer", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
