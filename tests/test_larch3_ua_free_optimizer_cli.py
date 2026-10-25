#!/usr/bin/env python3
"""UA-excluded sampling, active objective history and full-UA drift gates."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_merge_subdag_cli import actual_projection, native_bytes, roles

STATES = ((0, 0, 0), (1, 1, 1), (0, 0, 0), (1, 1, 1),
          (1, 1, 1), (1, 0, 0), (0, 0, 0))
NAMES = {3: b'a', 4: b'b', 5: b'c', 6: b'd'}
EDGES = ((0, 1, 0, -0.), (0, 2, 0, -19.25)) + tuple(
    (parent, leaf, leaf - 3, (parent * 8 + leaf) / 2)
    for parent in (1, 2) for leaf in range(3, 7))
FINAL_STATES = STATES + ((1, 0, 0), (1, 0, 0), (1, 1, 1), (0, 0, 0), (1, 0, 0))
FINAL_EDGES = EDGES + ((0, 7, 0, -0.), (7, 3, 0, 5.5), (7, 4, 1, 6.),
                       (7, 5, 2, 6.5), (7, 6, 3, 7.),
                       (0, 8, 0, -0.), (8, 9, 0, 1.), (8, 5, 1, 6.5),
                       (8, 6, 2, 7.), (9, 3, 0, 1.), (9, 4, 1, 1.),
                       (0, 10, 0, -0.), (10, 11, 0, 1.), (10, 6, 1, 7.),
                       (11, 9, 0, 1.), (11, 5, 1, 1.))


def first_ticket(logical_id):
    mask, step = (1 << 64) - 1, 0x9e3779b97f4a7c15

    def mix(value):
        value = ((value ^ (value >> 30)) * 0xbf58476d1ce4e5b9) & mask
        value = ((value ^ (value >> 27)) * 0x94d049bb133111eb) & mask
        return value ^ (value >> 31)

    return mix(((1979 ^ mix((logical_id + step) & mask)) + step) & mask) % 2


def expected():
    identities = roles(dict(enumerate(FINAL_STATES)), NAMES, FINAL_EDGES, 0)
    arcs = Counter((identities[parent], identities[child], clade, struct.pack('<f', weight),
                    tuple((position, before, (after,), b'')
                          for position, (before, after) in enumerate(
                              zip(FINAL_STATES[parent], FINAL_STATES[child]), 1)
                          if before != after))
                   for parent, child, clade, weight in FINAL_EDGES)
    return Counter(identities.values()), arcs


class UaFreeOptimizerCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f'ua_free_optimizer_cli actual_subprocesses={cls.processes}')

    def launch(self, root, setup, workers, count=1, stdin=None):
        script = root / 'commands.l3'
        script.write_text(setup, encoding='ascii')
        limits = list(LIMITS)
        aggregate = limits.index('--aggregate-bytes') + 1
        planned = (64 + 32 + 32 + 32 + 32 + count * (32 + 32 + 8 + 32)) * (1 << 20)
        limits[aggregate] = str(max(int(limits[aggregate]), planned))
        type(self).processes += 1
        actual = subprocess.run([str(OPTIONS.larch3), *limits, '--workers', str(workers),
                                 '--storage', 'chain' if workers == 1 else 'cdra',
                                 '--script-mode', 'submission', '--script', str(script),
                                 *(['--stay'] if stdin is not None else [])],
                                input=stdin, text=True, capture_output=True, timeout=90)
        self.assertEqual((actual.returncode, actual.stderr), (0, ''), actual.stderr)
        return actual.stdout

    def rows(self, stdout, tag):
        result = []
        for line in stdout.splitlines():
            if not line.startswith(tag + ' '):
                continue
            parts = line.split()
            self.assertEqual(parts[1], 'builder')
            row = dict(part.split('=', 1) for part in parts[2:])
            self.assertEqual(len(row), len(parts) - 2)
            for key, value in tuple(row.items()):
                if tag == 'optimizer_drift_policy' and key in ('initial_temperature', 'cooling_rate'):
                    row[key] = float(value)
                else:
                    self.assertTrue(value.isdecimal(), (tag, key, value))
                    row[key] = int(value)
                    self.assertLess(row[key], 1 << 64)
            result.append(row)
        return result

    def payload(self, path):
        graph, nodes, arcs = actual_projection(path)
        self.assertEqual((nodes, arcs), expected())
        self.assertEqual((len(graph['nodes']), len(graph['edges'])), (12, 26))
        self.assertEqual(sum(len(edge['mutations']) for edge in graph['edges']), 28)
        self.assertEqual(graph['reference'], b'AAA')

    def test_counted_four_rows_keep_original_objective_and_exact_profitable_union(self):
        # Literal endpoint records: rootCCC has UA3+down5, rootAAA UA0+down7.
        self.assertEqual((3 + 5, 0 + 7), (8, 7))
        with tempfile.TemporaryDirectory(prefix='ogi-ua-free-batch-') as temporary:
            root = Path(temporary)
            source, saved = root / 'source.pb', root / 'owned.pb'
            source.write_bytes(native_bytes(STATES, NAMES, EDGES))
            setup = (f'load(source,"{source}");merger_begin(builder,source);drop(source);'
                     'merger_optimize(builder,1979,0,4,sampling(minimum_ua_free_uniform,33554432,33554432),rounds(4,2,1,64,1));'
                     f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");'
                     f'load(restored,"{saved}");drop(owned);validate(restored);')
            stdout = self.launch(root, setup, 4, 4)
            summary, = self.rows(stdout, 'merger_optimize')
            self.assertEqual((summary['root_policy'], summary['sampling_domain'], summary['sampling_policy']), (1, 0, 1))
            self.assertEqual((summary['completed_iterations'], summary['patience_triggered']), (4, 1))
            self.assertEqual((summary['observed_pre_iteration_objective'], summary['best_observed_objective'],
                              summary['last_initial_minimum_mutations_including_ua']), (3, 3, 3))
            iterations = self.rows(stdout, 'merger_optimize_iteration')
            self.assertEqual([row['start'] for row in iterations], [0, 4, 8, 12])
            self.assertEqual([row['observed_pre_iteration_objective'] for row in iterations], [5, 3, 3, 3])
            self.assertEqual([row['idle_iterations'] for row in iterations], [0, 0, 1, 2])
            for index, row in enumerate(iterations):
                self.assertEqual(row['root_policy'], 1)
                for slot in range(4):
                    # Eligible AAA nested ABC (raw3) and CAA AB|C|D (raw4)
                    # roots share excluded objective3 after the second stage.
                    raw = 8 if not index else 4 if index == 1 else 3 + first_ticket(4 * index + slot)
                    self.assertEqual(row[f'sampled_mutations_{slot}'], raw)
                    self.assertEqual(row[f'fitch_score_{slot}'], 6 if not index else raw)
            self.payload(saved)

    def test_local_owned_cursor_survives_fresh_submissions_with_root_policy(self):
        with tempfile.TemporaryDirectory(prefix='ogi-ua-free-session-') as temporary:
            root = Path(temporary)
            source, saved = root / 'source.pb', root / 'owned.pb'
            source.write_bytes(native_bytes(STATES, NAMES, EDGES))
            setup = (f'load(source,"{source}");merger_begin(builder,source);drop(source);'
                     'merger_optimize_begin(builder,1979,0,0,sampling(minimum_ua_free,33554432,33554432),rounds(5,2,1,64,0));'
                     'merger_optimize_status(builder);')
            stdin = ('merger_optimize_step(builder,1);merger_optimize_status(builder);\n'
                     'merger_optimize_step(builder,2);merger_optimize_status(builder);\n'
                     f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");'
                     f'load(restored,"{saved}");drop(owned);validate(restored);quit;\n')
            stdout = self.launch(root, setup, 1, stdin=stdin)
            progress = self.rows(stdout, 'optimizer_progress')
            self.assertEqual([row['next_iteration'] for row in progress], [1, 1, 2, 2, 4, 4])
            self.assertEqual([row['best_objective'] for row in progress], [5, 5, 3, 3, 3, 3])
            for row in progress:
                self.assertEqual((row['root_policy'], row['failed'], row['scan_lanes']), (1, 0, 1))
            begin, = self.rows(stdout, 'merger_optimize_begin')
            self.assertEqual((begin['root_policy'], begin['last_initial_minimum_mutations_including_ua']), (1, 7))
            steps = self.rows(stdout, 'merger_optimize_step')
            self.assertEqual([row['last_initial_minimum_mutations_including_ua'] for row in steps], [4, 3])
            statuses = self.rows(stdout, 'merger_optimize_status')
            self.assertEqual([row['count'] for row in statuses], [1, 1, 1])
            for row in statuses:
                self.assertEqual(row['root_policy'], 1)
            self.payload(saved)

    def test_real_drift_uses_full_entry_and_post_gates_with_excluded_sampling(self):
        states = ((0, 0, 0),) + ((1, 0, 0),) * 5
        names = {3: b'c', 4: b'a', 5: b'b'}
        edges = ((0, 1, 0, -0.), (1, 2, 0, 2.), (1, 3, 1, 3.),
                 (2, 4, 0, 4.), (2, 5, 1, 5.))
        with tempfile.TemporaryDirectory(prefix='ogi-ua-free-drift-') as temporary:
            root = Path(temporary)
            source, saved = root / 'source.pb', root / 'owned.pb'
            source.write_bytes(native_bytes(states, names, edges))
            setup = (f'load(source,"{source}");merger_begin(builder,source);drop(source);'
                     'merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum_ua_free_uniform,33554432,33554432),'
                     'rounds(4,1,1,64,0),drift(uniform,final,1,0,0,1250,500000,1));'
                     'merger_optimize_status(builder);')
            stdin = ('merger_optimize_step(builder,1);merger_optimize_status(builder);\n'
                     f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");validate(owned);quit;\n')
            stdout = self.launch(root, setup, 4, stdin=stdin)
            attempt, = self.rows(stdout, 'optimizer_drift_attempt')
            self.assertEqual((attempt['root_policy'], attempt['sampling_minimum_mutations']), (1, 0))
            self.assertEqual((attempt['entry_objective'], attempt['post_objective'], attempt['best_objective']), (1, 1, 0))
            self.assertEqual((attempt['entry_observed'], attempt['post_observed'], attempt['completed'], attempt['escaped']), (1, 1, 1, 0))
            graph, _, _ = actual_projection(saved)
            self.assertEqual(graph['states'][graph['root']], (0, 0, 0))
            # Every non-UA node is CAA, so each complete tree has exactly its
            # one UA record and no internal record. This proves full gate1
            # independently of sampled topology or a requested timing win.
            for node, state in graph['states'].items():
                if node != graph['root']:
                    self.assertEqual(state, (1, 0, 0))
            for edge in graph['edges']:
                self.assertEqual(len(edge['mutations']), int(edge[2] == graph['root']))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
