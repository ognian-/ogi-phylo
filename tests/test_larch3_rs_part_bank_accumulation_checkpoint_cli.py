#!/usr/bin/env python3
"""Independent format4 framing and durable completed-boundary continuation.

ROOT executes this source only after source-first/review/install barriers. The
wire reader below is authored from the public little-endian format, not the
producer codec. Expected full wholes/RNG use unchanged independent oracles.
"""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_preserving_oracle as literal
import rs_part_bank_continuation_oracle as primary_wire
import test_larch3_rs_part_bank_accumulation_stream_cli as held_stream


BEGIN, NEXT, BATCH, DIRECT = held_stream.BEGIN, held_stream.NEXT, held_stream.BATCH, held_stream.DIRECT
StreamReference = held_stream.StreamReference
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64*MIB), "--aggregate-bytes", str(512*MIB),
          "--controller-bytes", str(32*MIB), "--score-bytes", str(16*MIB),
          "--output-bytes", str(16*MIB), "--merge-bytes", str(32*MIB),
          "--seed-bytes", str(16*MIB), "--working-bytes", str(16*MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
CALL_MATRIX = {"shared_first_admission_acquisition": 1,
               "strict_partitioned_mid4_fresh_continue_control_owned_reload": 6,
               "begin_seed0_MAX0_noeligible_preserving_empty": 1,
               "duplicate_current_and_declared_MAX_rng": 1,
               "legacy_family_PRIMARY_restore_unconfigured": 2,
               "unconfigured_and_stale_save_before_file_creation": 2,
               "no_overwrite": 1,
               "sixteen_finite_wire_corruptions": 16,
               "wrong_policy_role_and_extra_argument": 2,
               "work_output_actual_prefix_censors": 2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = CLI_RETURNED = 0
CLI_VERIFIED = set()
CENSORS = []
REFERENCE = None
SOURCE_POLICY = 2
FILE_FIELDS = ("accumulation_configured", "accumulation_current", "accumulation_next_rng_state",
               "accumulation_draws", "accumulation_min_leaves", "accumulation_max_leaves",
               "accumulation_basis_version", "accumulation_copy_bytes")


class WireError(ValueError):
    def __init__(self, kind, decoded=None):
        super().__init__(kind)
        self.kind, self.decoded = kind, decoded


def need(value, kind="malformed", decoded=None):
    if not value:
        raise WireError(kind, decoded)


def decode4(data):
    """All nine scheduling words, body/member rows, EVERY native PB and EOF.

    A complete valid typed prefix is retained on a later HOST reader error.
    That models declared metadata only; it never represents native install.
    No producer source/helpers, Euler/index, current native report or score is
    used to decide an expected stream, topology or observation value.
    """
    at, decoded = 0, None

    def raw(size):
        nonlocal at
        need(0 <= size <= len(data)-at, "truncated", decoded)
        value = data[at:at+size]
        at += size
        return value

    def word():
        return struct.unpack("<Q", raw(8))[0]

    need(raw(8) == b"L3PBANK\0", "header")
    header = tuple(word() for _ in range(17))
    need(header[0] == 4 and header[1] == 1, "header")
    need(header[2] == header[3]+1 and header[3] <= header[4] <= 64, "header")
    need(0 < header[5] <= 64 and 0 < header[6] <= 100000, "header")
    need(all(header[i] > 0 for i in (7, 8, 9, 10, 11, 12, 13, 14)), "header")
    need(word() == SOURCE_POLICY, "unsupported")  # discriminator BEFORE remaining8
    seed, draws, minimum, maximum, basis, available, primary_seed, rounds = (word() for _ in range(8))
    need(1 <= draws <= 64 and 0 < minimum <= maximum)
    need(basis == header[2] and available in (0, 1))
    need((available == 0 and primary_seed == rounds == 0) or (available == 1 and rounds > 0))
    decoded = dict(rng=seed, draws=draws, min_leaves=minimum, max_leaves=maximum,
                   basis_version=basis, configured=True)
    body_offset = at
    mode, count, total = word(), word(), word()
    need(mode in (0, 1) and 0 < count <= header[3]+1, "body", decoded)
    need(mode == 1 or count == 1, "body", decoded)
    need(0 < total <= header[6], "body", decoded)
    partitions_offset = at
    partitions, offset = [], 0
    for _ in range(count):
        row = tuple(word() for _ in range(6))
        need(row[0] > 0 and row[1] > 0 and 0 < row[2] <= header[5] and 0 < row[3] <= header[5], "body", decoded)
        need(row[4] == offset and row[5] == row[2]*row[3], "body", decoded)
        offset += row[5]
        partitions.append(row)
    need(offset == total and partitions[0][2:4] == header[13:15], "body", decoded)
    members_offset = at
    groups, group_offsets = [], []
    for _ in range(3):
        group_offsets.append(at)
        size = word()
        need(0 < size <= header[10], "members", decoded)
        names = tuple(raw(word()).decode("utf-8") for _ in range(size))
        need(all(names) and names == tuple(sorted(set(names))), "members", decoded)
        groups.append(names)
    need(not set(groups[1]) & set(groups[2]) and set(groups[1]) | set(groups[2]) == set(groups[0]), "members", decoded)
    need(partitions[0][:2] == (len(groups[1]), len(groups[2])), "members", decoded)
    frames = []
    for ordinal in range(header[3]+1):
        prefix_offset = at
        observed, normalization, policy, size = word(), word(), word(), word()
        need(observed == ordinal and normalization in (0, 1, 2) and policy == 1 and size > 0, "frame", decoded)
        payload_offset = at
        payload = raw(size)
        try:
            tree, masks = literal.held().whole.wire.decode(payload)
        except (AssertionError, ValueError, IndexError, KeyError, struct.error) as error:
            raise WireError("native", decoded) from error
        need(literal.leaves(tree) == frozenset(masks) and len(masks) == header[10], "observations", decoded)
        need(all(len(states) == header[11] for states in masks.values()), "observations", decoded)
        if frames:
            need(masks == frames[0]["masks"], "observations", decoded)
        frames.append(dict(ordinal=observed, normalization=normalization, policy=policy,
                           tree=tree, masks=masks, payload=payload, size=size,
                           prefix_offset=prefix_offset, payload_offset=payload_offset))
    need(raw(8) == b"L3PBEND\0" and at == len(data), "trailer", decoded)
    need(set(groups[0]) <= set(frames[0]["masks"]), "members", decoded)
    return dict(header=header, stream=decoded, primary=(primary_seed, rounds) if available else None,
                mode=mode, total=total, partitions=tuple(partitions), groups=tuple(groups), frames=tuple(frames),
                body_offset=body_offset, partitions_offset=partitions_offset, members_offset=members_offset,
                group_offsets=tuple(group_offsets))


def word_at(data, offset, value):
    modified = bytearray(data)
    struct.pack_into("<Q", modified, offset, value)
    return bytes(modified)


def family_bytes(data, wire):
    header = list(wire["header"])
    header[0] = 2 if wire["mode"] else 1
    start = wire["body_offset"] if wire["mode"] else wire["members_offset"]
    return b"L3PBANK\0"+struct.pack("<17Q", *header)+data[start:]


def PRIMARY_bytes(data, wire):
    need(wire["primary"] is not None, "PRIMARY required")
    header = list(wire["header"])
    header[0] = 3
    words = (1, *wire["primary"], wire["mode"], len(wire["partitions"]), wire["total"])
    return b"L3PBANK\0"+struct.pack("<17Q", *header)+struct.pack("<6Q", *words)+data[wire["partitions_offset"]:]


def verify_wire(data, fixture, sources, mode, state, primary=None):
    wire = decode4(data)
    assert wire["stream"] == state and wire["primary"] == primary
    assert wire["mode"] == int(mode == "partitioned")
    assert wire["header"][2:4] == (len(sources), len(sources)-1)
    assert tuple(frame["tree"] for frame in wire["frames"]) == tuple(sources)
    assert all(frame["masks"] == fixture["masks"] for frame in wire["frames"])
    assert tuple(frame["normalization"] for frame in wire["frames"]) == (1,)+(2,)*(len(sources)-1)
    # Independent predecessor validates PRIMARY family geometry, every full
    # native frame/reference/leaf state, class count and complete TOTAL/UA.
    literal.held().verify_bank(family_bytes(data, wire), fixture, sources, mode)
    if primary is not None:
        projected = PRIMARY_bytes(data, wire)
        assert primary_wire.decode(projected)["cursor"] == primary
        assert primary_wire.legacy_bytes(projected) == family_bytes(data, wire)
    return wire


def invoke(program, flags=()):
    global CLI_CALLS, CLI_RETURNED
    CLI_CALLS += 1
    print(f"bank_accumulation_checkpoint_cli_attempt={CLI_CALLS}", flush=True)
    actual = subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=program,
                            text=True, capture_output=True, timeout=90)
    actual.cli_attempt = CLI_CALLS
    CLI_RETURNED += 1
    print(f"bank_accumulation_checkpoint_cli_returned={actual.cli_attempt} exit={actual.returncode}", flush=True)
    return actual


def verified(actual):
    assert actual.cli_attempt not in CLI_VERIFIED
    CLI_VERIFIED.add(actual.cli_attempt)
    print(f"bank_accumulation_checkpoint_cli_verified={actual.cli_attempt}", flush=True)


def load(path, name):
    return held_stream.load(path, name)


def begin_bank(path, data, mode="partitioned"):
    return held_stream.begin_bank(path, data, mode)


def begin_stream(seed, draws=1, band=(6, 6)):
    return held_stream.begin_stream(seed, draws, band)


def next_stream(loci):
    return held_stream.next_stream(loci)


def direct(seed, loci, draws=1, band=(6, 6)):
    return held_stream.direct(seed, loci, draws, band)


def input_file(root, data):
    return held_stream.input_file(root, data)


def save4(path):
    return f'rs_part_bank_checkpoint(bank,"{path}",accumulation);'


def PRIMARY_cursor():
    # Held positive PRIMARY lineage, independent of the new durable stream.
    return 'rs_part_bank_round(cursor,bank,77,1);rs_drop(cursor);'


class AccumulationCheckpointCli(unittest.TestCase):
    # Only read-only independent assertions are reused. No old test method,
    # invoke/OPTIONS/REFERENCE/global counter or unittest.TestCase is inherited.
    rows = staticmethod(held_stream.AccumulationStreamCli.rows)
    one = held_stream.AccumulationStreamCli.one
    empty = held_stream.AccumulationStreamCli.empty
    failed = held_stream.AccumulationStreamCli.failed
    scores = held_stream.AccumulationStreamCli.scores
    events = held_stream.AccumulationStreamCli.events
    batches = held_stream.AccumulationStreamCli.batches
    optimizer = held_stream.AccumulationStreamCli.optimizer
    point = held_stream.AccumulationStreamCli.point

    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix="ogi-accumulation-wire4-shared-")
        cls.root = Path(cls.temporary.name)
        cls.data, cls.seed = literal.fixture(), REFERENCE["seed"]
        cls.reference = StreamReference(cls.data)
        cls.initial_event = cls.reference.begin(cls.seed, 1, (6, 6))
        cls.first_event = cls.reference.next(1)
        assert cls.first_event["batch"]["sources_staged"] == 1
        assert len(cls.reference.sources) == 2 and cls.reference.value["basis_version"] == 2
        cls.saved, cls.family, cls.PRIMARY = cls.root/"mid4.bank", cls.root/"family.bank", cls.root/"PRIMARY.bank"
        program = begin_bank(input_file(cls.root, cls.data), cls.data)+PRIMARY_cursor()
        program += begin_stream(cls.seed)+next_stream(1)+save4(cls.saved)
        program += f'rs_part_bank_checkpoint(bank,"{cls.family}");rs_part_bank_checkpoint(bank,"{cls.PRIMARY}",continuation);rs_part_bank_retire(bank);objects;'
        cls.acquisition = invoke(program, ("--storage", "cdra"))
        checker = cls("test_shared_acquisition_and_sixteen_corruptions")
        checker.empty(cls.acquisition)
        checker.events(cls.acquisition, [cls.initial_event, cls.first_event])
        cls.payload = cls.saved.read_bytes()
        cls.wire = verify_wire(cls.payload, cls.data, cls.reference.sources, "partitioned", cls.reference.value, (77, 1))
        assert len(checker.rows(cls.acquisition, "rs_part_bank_checkpoint")) == 3
        checker.file_fields(cls.acquisition, "rs_part_bank_checkpoint", cls.reference.value, False,
                            primary=True, rows=[checker.rows(cls.acquisition, "rs_part_bank_checkpoint")[0]])
        assert cls.family.read_bytes() == family_bytes(cls.payload, cls.wire)
        assert cls.PRIMARY.read_bytes() == PRIMARY_bytes(cls.payload, cls.wire)
        for row in checker.rows(cls.acquisition, "rs_part_bank_checkpoint")[1:]:
            assert not any(key.startswith("accumulation_") for key in row)
        verified(cls.acquisition)

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def file_fields(self, actual, prefix, state, restored, primary=False, rows=None):
        rows = self.rows(actual, prefix) if rows is None else rows
        self.assertEqual(len(rows), 1, actual.stdout+actual.stderr)
        row = rows[0]
        expected = dict(format="larch3_part_bank_v4", wire_version=4, attempted=1, completed=1, published=1,
                        accumulation_configured=1, accumulation_current=1,
                        accumulation_next_rng_state=state["rng"], accumulation_draws=state["draws"],
                        accumulation_min_leaves=state["min_leaves"], accumulation_max_leaves=state["max_leaves"],
                        accumulation_basis_version=state["basis_version"])
        if restored:
            expected.update(status="ready", accumulation_decoded=1, accumulation_restored=1,
                            continuation_restored=int(primary))
        else:
            expected.update(status="complete", accumulation_saved=1, continuation_saved=int(primary))
        for key, value in expected.items():
            self.assertEqual(row[key], str(value), (key, row))
        for key in FILE_FIELDS:
            self.assertIn(key, row)
        self.assertGreater(int(row["accumulation_copy_bytes"]), 0)  # no hardcoded sizeof/copy count
        self.assertGreater(int(row["wire_bytes"]), 0)
        self.assertLessEqual(int(row["work"]), int(row["max_work"]))
        self.assertEqual(row["query_current_bytes"], "0")

    def test_mid_save_first_admission_fresh_restore_and_owned_reload(self):
        data, seed = literal.fixture(), REFERENCE["seed"]
        for mode, backend in (("strict", "chain"), ("partitioned", "cdra")):
            with self.subTest(mode=mode, backend=backend), tempfile.TemporaryDirectory(prefix="ogi-wire4-continuation-") as directory:
                root = Path(directory)
                path = input_file(root, data)
                ref = StreamReference(data, mode)
                initialized, first = ref.begin(seed, 1, (6, 6)), ref.next(1)
                mid_sources, mid_state = ref.sources, dict(ref.value)
                self.assertEqual((first["batch"]["sources_staged"], mid_state["basis_version"]), (1, 2))
                second = ref.next(1)
                final_state, final_sources = dict(ref.value), ref.sources
                control = literal.model(data, seed, 2, 1, mode)
                self.assertEqual((final_sources, final_state["rng"]), (control["after"], control["next_rng_state"]))
                mid, resident, uninterrupted, resumed = (root/name for name in ("mid4.bank", "resident4.bank", "control4.bank", "resumed4.bank"))
                family, PRIMARY = root/"mid-family.bank", root/"mid-PRIMARY.bank"
                resident_point, control_point, restored_point = (root/name for name in ("resident-owned.pb", "control-owned.pb", "restored-owned.pb"))
                program = begin_bank(path, data, mode)+PRIMARY_cursor()+begin_stream(seed)+next_stream(1)
                program += f'const mid_path="{mid}";const mid_alias=mid_path;rs_part_bank_checkpoint(bank,mid_alias,accumulation);'
                program += f'rs_part_bank_checkpoint(bank,"{family}");rs_part_bank_checkpoint(bank,"{PRIMARY}",continuation);'
                program += next_stream(1)+save4(resident)+'rs_chart_optimize(resident,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(resident);rs_checkpoint(resident,"{resident_point}");rs_drop(resident);'
                program += begin_bank(path, data, mode)+PRIMARY_cursor()+direct(seed, 2)+begin_stream(final_state["rng"])
                program += save4(uninterrupted)+'rs_chart_optimize(control,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(control);rs_checkpoint(control,"{control_point}");rs_drop(control);objects;'
                actual = invoke(program, ("--storage", backend))
                self.empty(actual)
                control_ref = StreamReference(data, mode, control["after"])
                self.events(actual, [initialized, first, second, control_ref.begin(final_state["rng"], 1, (6, 6))])
                self.batches(actual, DIRECT, [control])
                wire_mid = verify_wire(mid.read_bytes(), data, mid_sources, mode, mid_state, (77, 1))
                self.assertEqual(family.read_bytes(), family_bytes(mid.read_bytes(), wire_mid))
                self.assertEqual(PRIMARY.read_bytes(), PRIMARY_bytes(mid.read_bytes(), wire_mid))
                self.assertEqual(resident.read_bytes(), uninterrupted.read_bytes())
                verify_wire(resident.read_bytes(), data, final_sources, mode, final_state, (77, 1))
                file_rows = self.rows(actual, "rs_part_bank_checkpoint")
                self.assertEqual(len(file_rows), 5)
                for row, state in ((file_rows[0], mid_state), (file_rows[3], final_state), (file_rows[4], final_state)):
                    self.file_fields(actual, "rs_part_bank_checkpoint", state, False, True, [row])
                for row in file_rows[1:3]:
                    self.assertFalse(any(key.startswith("accumulation_") for key in row))
                winner = self.optimizer(actual, data, final_sources, "resident")
                control_winner = self.optimizer(actual, data, control["after"], "control")
                self.point(resident_point, data, winner)
                self.point(control_point, data, control_winner)
                objective = winner["verification"]
                self.scores(actual, [(objective["total"], objective["ua"])]*2)
                verified(actual)
                # The producer process has exited. No source wrapper, bank,
                # workspace or in-memory stream is reused by this process.
                restored = StreamReference(data, mode, mid_sources)
                restored.value = dict(mid_state)
                continued = restored.next(1)
                program = f'rs_part_bank_restore(bank,"{mid}");'+next_stream(1)+save4(resumed)
                program += 'rs_chart_optimize(restored,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(restored);rs_checkpoint(restored,"{restored_point}");rs_drop(restored);objects;'
                fresh_bank = invoke(program, ("--storage", backend))
                self.empty(fresh_bank)
                self.file_fields(fresh_bank, "rs_part_bank_restore", mid_state, True, True)
                self.events(fresh_bank, [continued])
                self.file_fields(fresh_bank, "rs_part_bank_checkpoint", final_state, False, True)
                self.assertEqual(resumed.read_bytes(), resident.read_bytes())
                fresh_winner = self.optimizer(fresh_bank, data, restored.sources, "restored")
                self.point(restored_point, data, fresh_winner)
                self.scores(fresh_bank, [(objective["total"], objective["ua"])])
                verified(fresh_bank)
                program = "".join(load(p, name)+f'rs_score({name});rs_drop({name});' for p, name in
                                  ((resident_point, "one"), (control_point, "two"), (restored_point, "three")))+'objects;'
                fresh_points = invoke(program, ("--storage", backend))
                self.empty(fresh_points)
                self.scores(fresh_points, [(objective["total"], objective["ua"])]*3)
                verified(fresh_points)

    def test_begin_seed0_MAX0_noeligible_and_preserving_empty(self):
        data = literal.fixture()
        ref = StreamReference(data)
        initialized, zero = ref.begin(0, 1, (6, 6)), ref.next(0)
        initial_state = dict(ref.value)
        empty_begin, noeligible = ref.begin(0, 1, (100, 100)), ref.next(3)
        empty_state = dict(ref.value)
        protected_begin, protected_empty = ref.begin(11, 4, (2, 6)), ref.next(2)
        protected_state = dict(ref.value)
        with tempfile.TemporaryDirectory(prefix="ogi-wire4-empty-") as directory:
            root = Path(directory)
            paths = [root/name for name in ("begin4.bank", "MAX04.bank", "noeligible4.bank", "preserving-empty4.bank")]
            program = begin_bank(input_file(root, data), data)+begin_stream(0)+save4(paths[0])+next_stream(0)+save4(paths[1])
            program += begin_stream(0, 1, (100, 100))+next_stream(3)+save4(paths[2])
            program += begin_stream(11, 4, (2, 6))+next_stream(2)+save4(paths[3])+'rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.events(actual, [initialized, zero, empty_begin, noeligible, protected_begin, protected_empty])
            states = [initial_state, initial_state, empty_state, protected_state]
            rows = self.rows(actual, "rs_part_bank_checkpoint")
            self.assertEqual(len(rows), 4)
            for path, state, row in zip(paths, states, rows):
                verify_wire(path.read_bytes(), data, (data["tree"],), "partitioned", state)
                self.file_fields(actual, "rs_part_bank_checkpoint", state, False, False, [row])
            self.assertEqual(paths[0].read_bytes(), paths[1].read_bytes())
            verified(actual)

    def test_duplicate_current_and_declared_MAX_rng(self):
        maximum = word_at(self.payload, 152, literal.MASK64)
        maximum_path, duplicate_path, maximum_saved = self.root/"MAX-rng.bank", self.root/"duplicate4.bank", self.root/"MAX-rng-saved.bank"
        maximum_path.write_bytes(maximum)
        ref = StreamReference(self.data, contributors=self.reference.sources)
        ref.value = dict(self.reference.value)
        duplicate = literal.model(self.data, self.seed, 1, 1, contributors=ref.sources)
        self.assertEqual(duplicate["sources_published"], 0)
        ref.external(duplicate)
        first = ref.next(0)
        max_ref = StreamReference(self.data, contributors=self.reference.sources)
        max_ref.value = dict(self.reference.value, rng=literal.MASK64)
        second = max_ref.next(0)
        program = f'rs_part_bank_restore(bank,"{self.saved}");'+direct(self.seed, 1)+next_stream(0)+save4(duplicate_path)+'rs_part_bank_retire(bank);'
        program += f'rs_part_bank_restore(bank,"{maximum_path}");'+next_stream(0)+save4(maximum_saved)+'rs_part_bank_retire(bank);objects;'
        actual = invoke(program)
        self.empty(actual)
        self.events(actual, [first, second])
        self.batches(actual, DIRECT, [duplicate])
        restored_rows, saved_rows = self.rows(actual, "rs_part_bank_restore"), self.rows(actual, "rs_part_bank_checkpoint")
        self.assertEqual((len(restored_rows), len(saved_rows)), (2, 2))
        for row, state in zip(restored_rows, (self.reference.value, max_ref.value)):
            self.file_fields(actual, "rs_part_bank_restore", state, True, True, [row])
        for row, state in zip(saved_rows, (self.reference.value, max_ref.value)):
            self.file_fields(actual, "rs_part_bank_checkpoint", state, False, True, [row])
        self.assertEqual(duplicate_path.read_bytes(), self.payload)
        self.assertEqual(maximum_saved.read_bytes(), maximum)
        verify_wire(maximum, self.data, self.reference.sources, "partitioned", max_ref.value, (77, 1))
        verified(actual)

    def test_legacy_restores_omit_stream(self):
        for label, path in (("family2", self.family), ("PRIMARY3", self.PRIMARY)):
            with self.subTest(format=label):
                ref = StreamReference(self.data, contributors=self.reference.sources)
                forbidden = self.root/(label+"-forbidden.bank")
                actual = invoke(f'rs_part_bank_restore(bank,"{path}");'+next_stream(0)+save4(forbidden))
                self.failed(actual)
                self.events(actual, [ref.next(0)])
                for row in self.rows(actual, "rs_part_bank_restore"):
                    self.assertFalse(any(key.startswith("accumulation_") for key in row))
                self.assertFalse(forbidden.exists())
                verified(actual)

    def test_unconfigured_and_stale_save_preflight(self):
        for label, initialized in (("unconfigured", False), ("stale", True)):
            with self.subTest(case=label), tempfile.TemporaryDirectory(prefix="ogi-wire4-save-guard-") as directory:
                root = Path(directory)
                forbidden = root/"forbidden4.bank"
                program = begin_bank(input_file(root, self.data), self.data)
                if initialized:
                    program += begin_stream(self.seed)+direct(self.seed, 1)
                actual = invoke(program+save4(forbidden))
                self.failed(actual)
                self.assertFalse(forbidden.exists())
                self.assertEqual(list(root.glob("*.tmp.*")), [])
                self.assertFalse(self.rows(actual, "rs_part_bank_checkpoint"))
                verified(actual)

    def test_no_overwrite(self):
        before = self.saved.read_bytes()
        actual = invoke(f'rs_part_bank_restore(bank,"{self.saved}");'+save4(self.saved))
        self.failed(actual)
        self.assertEqual(self.saved.read_bytes(), before)
        self.assertEqual(list(self.root.glob(self.saved.name+".tmp.*")), [])
        self.file_fields(actual, "rs_part_bank_restore", self.reference.value, True, True)
        self.assertFalse(self.rows(actual, "rs_part_bank_checkpoint"))
        verified(actual)

    def test_shared_acquisition_and_sixteen_corruptions(self):
        bad_member = bytearray(self.payload)
        first_name = self.wire["group_offsets"][0]+16  # count, first-name length
        bad_member[first_name] ^= 0x40
        donor = self.wire["frames"][1]
        masks = dict(donor["masks"])
        leaf = sorted(masks)[0]
        masks[leaf] = ((2 if masks[leaf][0] != 2 else 1), *masks[leaf][1:])
        changed_pb = literal.held().whole.wire.encode(donor["tree"], masks)
        bad_masks = (self.payload[:donor["prefix_offset"]+24]+struct.pack("<Q", len(changed_pb))+changed_pb+
                     self.payload[donor["payload_offset"]+donor["size"]:])
        bad_end = self.payload[:-1]+bytes((self.payload[-1] ^ 0x40,))
        variants = [("policy", word_at(self.payload, 144, 3), False),
                    ("draws0", word_at(self.payload, 160, 0), False),
                    ("draws65", word_at(self.payload, 160, 65), False),
                    ("min0", word_at(self.payload, 168, 0), False),
                    ("inverted", word_at(self.payload, 168, 7), False),
                    ("basis", word_at(self.payload, 184, self.wire["header"][2]+1), False),
                    ("PRIMARYflag", word_at(self.payload, 192, 2), False),
                    ("PRIMARYabsent_nonzero", word_at(self.payload, 192, 0), False),
                    ("PRIMARYlineage0", word_at(self.payload, 208, 0), False),
                    ("prefix_short", self.payload[:215], False),
                    ("late_body_short", self.payload[:216], True),
                    ("members", bytes(bad_member), True),
                    ("full_donor_masks", bad_masks, True),
                    ("end_marker", bad_end, True),
                    ("trailing", self.payload+b"\0", True),
                    ("held3_mutated4", word_at(self.PRIMARY.read_bytes(), 8, 4), False)]
        self.assertEqual(len(variants), 16)
        for label, contents, typed_prefix in variants:
            with self.subTest(case=label):
                try:
                    decode4(contents)
                except WireError as error:
                    self.assertEqual(error.decoded is not None, typed_prefix, label)
                    if label in ("policy", "held3_mutated4"):
                        self.assertEqual(error.kind, "unsupported")
                else:
                    self.fail("independent wire reader accepted corruption "+label)
                bad, forbidden = self.root/(label+"-bad.bank"), self.root/(label+"-forbidden.bank")
                bad.write_bytes(contents)
                actual = invoke(f'rs_part_bank_restore(bank,"{bad}");'+save4(forbidden))
                self.failed(actual)
                self.assertFalse(self.rows(actual, "rs_part_bank_restore"))  # CLI success row requires install
                self.assertFalse(forbidden.exists())
                self.assertEqual(list(self.root.glob(forbidden.name+".tmp.*")), [])
                CENSORS.append(dict(case=label, independent_typed_prefix=typed_prefix,
                                    restore_success_rows=len(self.rows(actual, "rs_part_bank_restore")),
                                    checkpoint_rows=len(self.rows(actual, "rs_part_bank_checkpoint"))))
                verified(actual)

    def test_wrong_role_and_extra_argument_diagnostics(self):
        signature = 'expected rs_part_bank_checkpoint(BANK, "PATH", accumulation)'
        for label, command in (("wrong_role", 'rs_part_bank_checkpoint(bank,accumulation,"PATH");'),
                               ("extra", 'rs_part_bank_checkpoint(bank,"PATH",accumulation,1);')):
            with self.subTest(case=label):
                actual = invoke(command)
                self.failed(actual)
                self.assertIn('expected unsigned integer or parenthesized expression' if label == "wrong_role" else signature, actual.stderr)
                self.assertFalse(self.rows(actual, "rs_part_bank_checkpoint"))
                verified(actual)

    def test_actual_work_output_prefix_censors(self):
        # Bank wire-byte ceilings use the input cap; result-memory caps are separate.
        for label, flags in (("work", ("--max-node-site-work", "1")), ("output", ("--max-input-bytes", "1"))):
            with self.subTest(case=label):
                forbidden = self.root/(label+"-cap-forbidden.bank")
                actual = invoke(f'rs_part_bank_restore(bank,"{self.saved}");'+save4(forbidden), flags)
                self.failed(actual)
                self.assertFalse(forbidden.exists())
                self.assertEqual(list(self.root.glob(forbidden.name+".tmp.*")), [])
                CENSORS.append(dict(case=label+"_cap", restore_success_rows=len(self.rows(actual, "rs_part_bank_restore")),
                                    checkpoint_rows=len(self.rows(actual, "rs_part_bank_checkpoint"))))
                verified(actual)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        REFERENCE = held_stream.structural_reference()  # held independent ROOT-time math; no native call
        print(json.dumps({"case": "accumulation-checkpoint-independent-reference", **REFERENCE}, sort_keys=True), flush=True)
        result = unittest.main(argv=[sys.argv[0]], exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == CLI_RETURNED == len(CLI_VERIFIED) == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps(dict(case="part-bank-accumulation-checkpoint-cli", actual_cli_calls=CLI_CALLS,
                              actual_cli_returned=CLI_RETURNED, actual_cli_verified=len(CLI_VERIFIED),
                              expected_cli_calls=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
                              reference=REFERENCE, actual_censor_prefixes=CENSORS), sort_keys=True), flush=True)
    sys.exit(status)
