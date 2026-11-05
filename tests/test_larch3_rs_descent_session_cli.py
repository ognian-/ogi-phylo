#!/usr/bin/env python3
"""Independent public descent-session processes and owned scientific outputs.

Uses closed tuple/state/PB oracles; no selected producer bodies were read.
All child scripts, argv, raw streams, archives and PBs remain in ARTIFACTS.
"""
import argparse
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
from test_larch3_rs_spr_sweep_cli import clades, named
from test_larch3_rs_checkpoint_cli import wire_checkpoint

WORK = 1000000000
NONE = (1 << 64) - 1
PURE = ("phase", "stop", "status", "outcome", "active_sweep", "advances", "completed_batches",
        "retained", "retained_is_seed", "retained_total", "retained_ua", "seed_verified",
        "seed_total", "seed_ua", "total", "ua", "completed", "plateau", "no_eligible",
        "cancelled", "stop_error", "stop_offset", "work", "prepare_work", "seed_work",
        "controller_work", "sweep_work", "sweeps_attempted", "sweeps_completed", "improvements",
        "cuts_completed", "moves_scored", "target_class_cells", "retained_budget",
        "active_next_source", "active_work", "active_cuts_completed", "active_moves_scored")


def prefix(path):
    return f'load(raw,"{path}");rs_fold_input(carrier,raw);drop(raw);'


def advances(count):
    return 'rs_descent_advance(search,1);' * count


def fnv(body):
    value = 14695981039346656037
    for byte in body:
        value = ((value ^ byte) * 1099511628211) & NONE
    return value


def frame(path):
    """Only the frozen fixed header/progress and trailer, not a second codec."""
    raw = path.read_bytes()
    assert 416 <= len(raw) <= 1 << 20
    assert raw[:8] == b'L3DESCT\0' and raw[-8:] == b'L3DESEN\0'
    assert struct.unpack_from('<QQ', raw, 8) == (1, 1)
    config = struct.unpack_from('<16Q', raw, 24)
    assert struct.unpack_from('<Q', raw, 152) == (2,)
    progress = struct.unpack_from('<4Q', raw, 160)
    assert progress[3] == 25
    counters = struct.unpack_from('<25Q', raw, 192)
    length, checksum = struct.unpack_from('<QQ', raw, len(raw) - 24)
    assert length == len(raw) - 24 and checksum == fnv(raw[:-24])
    return dict(raw=raw, config=config, progress=progress[:3], counters=counters)


class DescentSessionCli(unittest.TestCase):
    children = 0

    def invoke(self, label, program, flags=(), submission=False):
        type(self).children += 1
        record = self.root / f'{type(self).children:02d}-{label}'
        record.mkdir()
        script = record / 'submission.larch'
        script.write_text(program, encoding='ascii')
        command = [str(OPTIONS.larch3), *LIMITS, '--max-node-site-work', str(WORK),
                   '--workers', '1', '--tile-sites', '2', *flags]
        if submission:
            command += ['--stay', '--script-mode', 'submission', '--script', str(script)]
        (record / 'argv.json').write_text(json.dumps(command, indent=2) + '\n')
        try:
            raw = subprocess.run(command, input=b'' if submission else program.encode('ascii'),
                                 capture_output=True, timeout=60)
        except subprocess.TimeoutExpired as failure:
            (record / 'stdout.bin').write_bytes(failure.stdout or b'')
            (record / 'stderr.bin').write_bytes(failure.stderr or b'')
            (record / 'timeout.txt').write_text('subprocess.run killed and reaped timed-out child\n')
            raise
        (record / 'stdout.bin').write_bytes(raw.stdout)
        (record / 'stderr.bin').write_bytes(raw.stderr)
        (record / 'returncode.txt').write_text(str(raw.returncode) + '\n')
        print(f'descent_session_cli child={type(self).children} label={label} exit={raw.returncode} artifacts={record}', flush=True)
        return subprocess.CompletedProcess(raw.args, raw.returncode,
                                           raw.stdout.decode('utf-8', 'replace'),
                                           raw.stderr.decode('utf-8', 'replace'))

    @staticmethod
    def rows(actual, command):
        return [dict(word.split('=', 1) for word in line.split() if '=' in word)
                for line in actual.stdout.splitlines() if line.startswith(command + ' ')]

    def row(self, actual, command):
        rows = self.rows(actual, command)
        self.assertEqual(len(rows), 1, actual.stdout)
        return rows[0]

    def okay(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ''), actual.stdout)
        objects = self.rows(actual, 'objects')[-1]
        self.assertEqual(tuple(objects[k] for k in
                               ('graphs', 'folds', 'private_owned_bytes', 'private_reserved_bytes')), ('0',) * 4)
        finished = self.rows(actual, 'rs_descent_finish')
        dropped = self.rows(actual, 'rs_descent_drop')
        self.assertEqual(len(dropped), len(finished))
        for row in finished:
            self.assertLessEqual(int(row['query_current_bytes']), 8 << 20)
        for row in dropped:
            self.values(row, query_current_bytes=0)

    def values(self, row, **expected):
        self.assertEqual({k: row[k] for k in expected}, {k: str(v) for k, v in expected.items()})

    def current(self, row, total, improvements, role, phase='paused', complete=False, stop='none'):
        self.values(row, phase=phase, stop=stop, scope='fullpattern_spr_descent',
                    status='complete' if complete else 'incomplete',
                    outcome='plateau' if complete else 'retained_incomplete',
                    retained=1, retained_is_seed=int(improvements == 0), seed_verified=1,
                    seed_total=7, seed_ua=1, total=total, ua=1,
                    retained_total=total, retained_ua=1, improvements=improvements,
                    retained_budget=role, completed=int(complete), plateau=int(complete), no_eligible=0)
        # These two partition total WORK; prepare/seed are inner subsets.
        self.assertEqual(int(row['work']), int(row['controller_work']) + int(row['sweep_work']))
        self.assertLessEqual(int(row['work']), WORK)
        self.assertGreater(int(row['session']), 0)

    def persistence(self, row, saved, restored):
        self.values(row, status='incomplete', phase='paused',
                    scope='unfinished_fullpattern_spr_descent', trusted_saved_computation=1,
                    persistence_completed=1, archive_published=int(not restored), restored=int(restored),
                    integrity_checked=int(restored), carrier_matched=int(restored), cancelled=0)
        self.assertTrue(all(k not in row for k in ('published', 'result_slot', 'result_generation',
                                                 'stop', 'outcome', 'retained_budget')))
        config, progress, counters = saved['config'], saved['progress'], saved['counters']
        self.values(row, bytes=len(saved['raw']), mapped_bytes=len(saved['raw']) if restored else 0,
                    advances=progress[0], completed_batches=progress[1], active_sweep=progress[2],
                    search_work=counters[4], search_max_work=WORK, max_sweeps=3,
                    sweeps_attempted=counters[9], sweeps_completed=counters[10], improvements=counters[11],
                    cuts_completed=counters[12], moves_scored=counters[13], target_class_cells=counters[14],
                    retained=1, retained_is_seed=int(counters[11] == 0), retained_total=counters[22], retained_ua=1,
                    saved_query_limit_bytes=8 << 20, primary_limit_bytes=32 << 20, alternate_limit_bytes=32 << 20)
        self.assertEqual(config[0:4], (8 << 20, 32 << 20, 32 << 20, WORK))
        self.assertEqual((config[8], config[9]), (1, 3))
        # Outer persistence does not promise a disjoint five-bucket partition.
        self.assertGreater(int(row['work']), 0)
        self.assertLessEqual(int(row['work']), WORK)
        self.assertLessEqual(int(row['retained_verification_work']), int(row['work']))
        if restored:
            self.assertGreater(int(row['retained_verification_work']), 0)
        self.assertLessEqual(int(row['query_peak_bytes']), config[0])

    def scientific(self, actual, path, expected_tree, total):
        row = self.row(actual, 'rs_checkpoint')
        self.values(row, status='complete', completed=1, verified=1, published=1,
                    total=total, ua=1, verified_total=total, verified_ua=1,
                    observations_compatible=1, compatibility_completed=1,
                    source_score_completed=1, reload_score_completed=1)
        ref, identity, observations, tree = wire_checkpoint(path)
        reference, masks = held.data()
        self.assertEqual((ref, identity), (reference.encode(), b'synthetic-rs-stage1'))
        self.assertEqual(observations, {named(chr(97 + i)): tuple(mask) for i, mask in enumerate(masks)})
        self.assertEqual(clades(tree), clades(named(expected_tree)))
        def unname(part):
            return part[:1].decode() if isinstance(part, bytes) else tuple(unname(c) for c in part)
        self.assertEqual(objective(unname(tree), reference, masks), (total, 1))
        self.assertEqual(int(row['encoded_bytes']), path.stat().st_size)
        self.assertEqual(row['encoded_bytes'], row['bytes_written'])
        self.assertEqual(list(path.parent.glob(path.name + '.tmp.*')), [])

    @staticmethod
    def finish(path):
        return ('rs_descent_finish(search,winner);rs_descent_drop(search);rs_score(winner);'
                f'rs_checkpoint(winner,"{path}");rs_drop(winner);objects;')

    def rejected(self, actual, command, committed):
        self.assertEqual(actual.returncode, 1, actual.stdout)
        self.assertEqual(self.rows(actual, command), [])
        self.assertIn(f'committed_commands={committed};', actual.stderr)
        self.assertNotIn('loaded forbidden ', actual.stdout)
        self.assertNotIn('ownership imbalance', actual.stderr)

    def test_actual_process_continuations_and_immutable_archives(self):
        self.root = ARTIFACTS
        reference, masks = held.data()
        truth = held.independent_trajectory()
        self.assertEqual([(x['seed'], x['score'], x['cut'], x['target'], x['cuts'], x['moves']) for x in truth],
                         [((7, 1), (5, 1), 0, 2, 10, 68), ((5, 1), (4, 1), 3, 5, 10, 68),
                          ((4, 1), (4, 1), NONE, NONE, 10, 68)])
        self.assertEqual([x['tree'] for x in truth], [held.FIRST, held.FINAL, held.FINAL])
        source, basis = self.root / 'source.pb', self.root / 'different-topology-basis.pb'
        source.write_bytes(encoded(held.SOURCE, reference, masks))
        basis.write_bytes(encoded(held.FINAL, reference, masks))
        input_bytes = {p: p.read_bytes() for p in (source, basis)}
        seed, between, mid = (self.root / (name + '.state') for name in ('seed', 'between', 'mid'))
        output = self.root / 'uninterrupted.pb'
        program = (prefix(source) + 'rs_descent_begin(search,carrier,1,3);rs_drop(carrier);' + advances(1) +
                   'rs_descent_status(search);rs_descent_advance(search,0);' +
                   f'const target="{seed}";const alias=target;rs_descent_checkpoint(search,alias);'
                   'rs_descent_status(search);' + advances(9) +
                   f'rs_descent_checkpoint(search,"{between}");' + advances(1) +
                   f'rs_descent_checkpoint(search,"{mid}");' + advances(19) + self.finish(output))
        direct = self.invoke('uninterrupted', program, submission=True)
        self.okay(direct)
        progress = self.rows(direct, 'rs_descent_advance')
        self.assertEqual(len(progress), 31)
        self.current(progress[0], 7, 0, 0)
        self.values(progress[0], active_sweep=1, source_current=0, completed_batches=1, published=0)
        self.assertEqual({k: progress[0][k] for k in PURE}, {k: progress[1][k] for k in PURE})
        statuses = self.rows(direct, 'rs_descent_status')
        self.assertEqual(len(statuses), 2)
        self.assertEqual({k: statuses[0][k] for k in PURE}, {k: statuses[1][k] for k in PURE})
        self.current(progress[10], 5, 1, 1);self.values(progress[10], active_sweep=0, completed_batches=10)
        self.current(progress[11], 5, 1, 1);self.values(progress[11], active_sweep=1, completed_batches=11)
        self.current(progress[20], 4, 2, 2);self.values(progress[20], active_sweep=0, completed_batches=20)
        self.current(progress[-1], 4, 2, 2, 'complete', True)
        self.values(progress[-1], cuts_completed=30, moves_scored=204, target_class_cells=612,
                    sweeps_attempted=3, sweeps_completed=3, controller_work=4, source_current=0)
        finish = self.row(direct, 'rs_descent_finish')
        self.current(finish, 4, 2, 2, 'finished', True)
        self.values(finish, published=1, source_current=0)
        self.scientific(direct, output, held.FINAL, 4)
        frames = {p: frame(p) for p in (seed, between, mid)}
        self.assertEqual([frames[p]['counters'][24] for p in (seed, between, mid)], [0, 1, 1])
        self.assertEqual([frames[p]['progress'] for p in (seed, between, mid)], [(1, 1, 1), (10, 10, 0), (11, 11, 1)])
        for row, saved in zip(self.rows(direct, 'rs_descent_checkpoint'), frames.values()):
            self.persistence(row, saved, False)
        # Each child starts from disk and a different valid BASIS topology.
        # No uninterrupted allocation/copy equality is required after restore.
        for archive, role, total, improvements in ((seed, 2, 7, 0), (between, 1, 5, 1), (mid, 1, 5, 1)):
            owned = self.root / (archive.stem + '-continued.pb')
            actual = self.invoke('restore-' + archive.stem, prefix(basis) +
                f'rs_descent_restore(search,carrier,"{archive}");rs_descent_status(search);'
                'rs_drop(carrier);rs_descent_advance(search,0);' +
                f'rs_descent_advance(search,{NONE});' + self.finish(owned), submission=True)
            self.okay(actual);self.persistence(self.row(actual, 'rs_descent_restore'), frames[archive], True)
            status = self.row(actual, 'rs_descent_status');self.current(status, total, improvements, role)
            self.assertEqual(int(status['work']), frames[archive]['counters'][4])
            self.values(status, source_current=1, published=0)
            ended = self.row(actual, 'rs_descent_finish');self.current(ended, 4, 2, 2, 'finished', True)
            self.values(ended, source_current=0, published=1)
            for key in ('work', 'prepare_work', 'seed_work', 'controller_work', 'sweep_work',
                        'sweeps_attempted', 'sweeps_completed', 'improvements', 'cuts_completed',
                        'moves_scored', 'target_class_cells'):
                self.assertEqual(ended[key], finish[key], key)
            if archive == seed:
                # Reconstructed seed is ALT2, but the FIRST accepted winner is PRIMARY.
                # Checked separately below at the exact first-sweep boundary.
                self.assertEqual(status['retained_is_seed'], '1')
            self.scientific(actual, owned, held.FINAL, 4)
            self.assertEqual(archive.read_bytes(), frames[archive]['raw'])
        first_owned = self.root / 'restored-first.pb'
        first = self.invoke('role0-first-promotion', prefix(basis) +
            f'rs_descent_restore(search,carrier,"{seed}");rs_drop(carrier);' + advances(9) +
            'rs_descent_status(search);' + self.finish(first_owned), submission=True)
        self.okay(first)
        self.current(self.row(first, 'rs_descent_status'), 5, 1, 1)
        self.current(self.row(first, 'rs_descent_finish'), 5, 1, 1, 'finished')
        self.scientific(first, first_owned, held.FIRST, 5)
        early_owned = self.root / 'early-seed.pb'
        early = self.invoke('early-role0-finish', prefix(basis) +
            f'rs_descent_restore(search,carrier,"{seed}");rs_drop(carrier);' + self.finish(early_owned), submission=True)
        self.okay(early);self.current(self.row(early, 'rs_descent_finish'), 7, 0, 2, 'finished')
        self.scientific(early, early_owned, held.SOURCE, 7)
        reloaded = self.invoke('fresh-owned-only', prefix(output) + 'rs_score(carrier);rs_drop(carrier);objects;')
        self.okay(reloaded);score = self.row(reloaded, 'rs_score')
        self.values(score, status='complete', completed=1, total=4, ua=1, classes=3, sites=4,
                    logical_leaves=6, physical_leaves=6)
        # Intentional hard fences are separate from the complete plateau proof.
        for label, rounds, cap, total, improvements, stop in (
                ('sweep-limit', 1, WORK, 5, 1, 'sweep_limit'),
                ('work-limit', 3, int(finish['work']) - 1, 4, 2, 'resource_limit')):
            owned = self.root / (label + '.pb')
            actual = self.invoke(label, prefix(source) + f'rs_descent_begin(search,carrier,1,{rounds});'
                f'rs_drop(carrier);rs_descent_advance(search,{NONE});' + self.finish(owned),
                ('--max-node-site-work', str(cap)), submission=True)
            self.okay(actual);row = self.row(actual, 'rs_descent_finish')
            self.current(row, total, improvements, 1 if improvements == 1 else 2, 'finished', stop=stop)
            self.assertLessEqual(int(row['work']), cap)
            self.scientific(actual, owned, held.FIRST if improvements == 1 else held.FINAL, total)
        suffix = f'load(forbidden,"{source}");'
        corrupt = self.root / 'corrupt.state'
        raw = frames[mid]['raw'];corrupt.write_bytes(raw[:24] + bytes([raw[24] ^ 1]) + raw[25:])
        foreign = self.root / 'foreign-observations.pb'
        changed = [list(row) for row in masks];changed[0][0] = 15
        foreign.write_bytes(encoded(held.SOURCE, reference, changed))
        failures = (
            ('corrupt', prefix(source), f'rs_descent_restore(search,carrier,"{corrupt}");', (), 3, 'rs_descent_restore'),
            ('foreign', prefix(foreign), f'rs_descent_restore(search,carrier,"{mid}");', (), 3, 'rs_descent_restore'),
            ('frozen-query-cap', prefix(source), f'rs_descent_restore(search,carrier,"{mid}");',
             ('--score-bytes', str((8 << 20) + 1)), 3, 'rs_descent_restore'),
            ('occupied-name', prefix(source), f'rs_descent_restore(carrier,carrier,"{mid}");', (), 3, 'rs_descent_restore'),
            ('no-replace', prefix(source) + 'rs_descent_begin(search,carrier,1,3);' + advances(1),
             f'rs_descent_checkpoint(search,"{mid}");', (), 5, 'rs_descent_checkpoint'),
            ('no-positive-batch', prefix(source) + 'rs_descent_begin(search,carrier,1,3);',
             f'rs_descent_checkpoint(search,"{self.root / "absent.state"}");', (), 4, 'rs_descent_checkpoint'))
        for label, start, command, flags, count, tag in failures:
            actual = self.invoke(label, start + command + suffix, flags, submission=True)
            self.rejected(actual, tag, count)
            for archive, saved in frames.items():
                self.assertEqual(archive.read_bytes(), saved['raw'])
                self.assertEqual(list(self.root.glob(archive.name + '.tmp.*')), [])
        self.assertFalse((self.root / 'absent.state').exists())
        for path, before in input_bytes.items():
            self.assertEqual(path.read_bytes(), before)
        self.assertEqual(corrupt.read_bytes(), raw[:24] + bytes([raw[24] ^ 1]) + raw[25:])
        self.assertEqual(type(self).children, 15)
        print('descent_session_cli complete=4/1 promotions=2 full_sweeps=3 continuation_cases=3 '
              'role0=ALT2 nextwinner=PRIMARY1 failures=6 artifacts=' + str(self.root), flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    ARTIFACTS = Path(tempfile.mkdtemp(prefix='ogi-descent-session-cli-'))
    print('descent_session_cli retained_artifacts=' + str(ARTIFACTS), flush=True)
    unittest.main(argv=[sys.argv[0], *remaining])
