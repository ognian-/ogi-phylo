#!/usr/bin/env python3
"""Real weight-mode submissions, copied observations and source-free DAGs."""
import argparse
from collections import Counter
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_merge_subdag_cli import actual_projection, native_bytes, roles


STATES = ((0, 0, 0),) * 5 + ((1, 0, 0),) + ((0, 0, 0),) * 5
NAMES = {7: b'a', 8: b'b', 9: b'c', 10: b'd'}
EDGES = ((0, 1, 0, -0.), (0, 2, 0, -41.),
         (1, 3, 0, 3.), (1, 4, 1, 4.), (2, 5, 0, -3.5), (2, 6, 1, 6.),
         (3, 7, 0, 7.), (3, 8, 1, 8.), (4, 9, 0, 9.), (4, 10, 1, 10.),
         (5, 7, 0, 11.), (5, 9, 1, 0.), (6, 8, 0, 13.), (6, 10, 1, 14.))
ENRICHED_STATES = STATES + ((0, 0, 0),)
ENRICHED_EDGES = EDGES + ((2, 11, 0, -3.5), (11, 7, 0, 11.), (11, 9, 1, 0.))
DOUBLES = {'observed_sampled_edge_weight', 'best_sampled_edge_weight',
           'sampled_edge_weight', 'last_initial_strict_minimum_edge_weight',
           'last_refresh_strict_minimum_edge_weight'}


def expected(states, names, edges):
    identities = roles(dict(enumerate(states)), names, edges, 0)
    arcs = Counter((identities[parent], identities[child], clade, struct.pack('<f', weight),
                    tuple((position, before, (after,), b'')
                          for position, (before, after) in enumerate(zip(states[parent], states[child]), 1)
                          if before != after))
                   for parent, child, clade, weight in edges)
    return Counter(identities.values()), arcs


class WeightModesCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f'weight_modes_cli actual_subprocesses={cls.processes}')

    def launch(self, root, setup, stdin, workers, stay):
        script = root / 'setup.l3'
        script.write_text(setup, encoding='ascii')
        type(self).processes += 1
        flags = ('--stay',) if stay else ()
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, '--workers', str(workers),
                               '--storage', 'chain' if workers == 1 else 'cdra',
                               '--script-mode', 'submission', '--script', str(script), *flags],
                              input=stdin, text=True, capture_output=True, timeout=90)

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
                if key in DOUBLES:
                    row[key] = float(value)
                    self.assertTrue(math.isfinite(row[key]))
                    self.assertEqual(value, format(row[key], '.17g'))
                else:
                    self.assertTrue(value.isdecimal(), (tag, key, value))
                    row[key] = int(value)
                    self.assertLessEqual(row[key], 2**64 - 1)
            result.append(row)
        return result

    def assert_weight(self, row, observed, best):
        self.assertEqual(row['observed_sampled_edge_weight'], observed)
        self.assertEqual(row['best_sampled_edge_weight'], best)

    def test_local_and_counted_sessions_keep_negative_patience_and_owned_payload(self):
        with tempfile.TemporaryDirectory(prefix='ogi-script-weight-stay-') as temporary:
            root = Path(temporary)
            source = root / 'source.pb'
            source.write_bytes(native_bytes(STATES, NAMES, EDGES))
            # One serial local run and one configured-width4 counted run cover
            # the two exposed policies, without assuming COUNT1 uses one pool lane.
            for mode, workers in (('edge_weight', 1), ('edge_weight_uniform', 4)):
                with self.subTest(mode=mode, workers=workers):
                    saved = root / f'owned-{mode}.pb'
                    setup = (f'load(source,"{source}");merger_begin(builder,source);drop(source);'
                             'const bytes=33554432;'
                             f'merger_optimize_begin(builder,1900+79,0,0,sampling({mode},bytes,bytes),rounds(4,1,1,64,0));'
                             'merger_optimize_status(builder);')
                    stdin = ('merger_optimize_status(builder);\n'
                             'const chunk=1;merger_optimize_step(builder,chunk);merger_optimize_status(builder);\n'
                             f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");'
                             f'load(restored,"{saved}");drop(owned);validate(restored);quit;\n')
                    actual = self.launch(root, setup, stdin, workers, True)
                    self.assertEqual((actual.returncode, actual.stderr), (0, ''), actual.stderr)
                    progress = self.rows(actual.stdout, 'optimizer_progress')
                    self.assertEqual([row['next_iteration'] for row in progress], [1, 1, 1, 2, 2])
                    for row in progress:
                        self.assert_weight(row, -.5, -.5)
                        terminal = int(row['next_iteration'] == 2)
                        self.assertEqual((row['best_objective'], row['failed'], row['pending_resume']), (0, 0, 0))
                        self.assertEqual((row['terminal'], row['patience_triggered'], row['iteration_limit_reached']),
                                         (terminal, terminal, 0))
                        self.assertEqual((row['total_iterations'], row['scan_lanes']), (4, workers))
                    iterations = self.rows(actual.stdout, 'optimizer_iteration')
                    self.assertEqual([(row['iteration'], row['start'], row['idle_iterations'])
                                      for row in iterations], [(0, 0, 0), (1, 1, 1)])
                    for row in iterations:
                        self.assert_weight(row, -.5, -.5)
                        self.assertEqual((row['pre_objective'], row['best_objective'], row['completed']), (0, 0, 1))
                    begin = self.rows(actual.stdout, 'merger_optimize_begin')
                    step = self.rows(actual.stdout, 'merger_optimize_step')
                    self.assertEqual((len(begin), len(step)), (1, 1))
                    for index, row in enumerate(begin + step):
                        self.assert_weight(row, -.5, -.5)
                        self.assertEqual(row['last_initial_strict_minimum_edge_weight'], -.5)
                        self.assertEqual((row['last_initial_weight_preparation_attempted'], row['last_initial_weight_prepared']), (1, 1))
                        self.assertEqual(row['last_initial_weight_sampling_policy'], int(workers == 4))
                        self.assertEqual(row['last_initial_weight_minimum_trees'], (index + 1) if workers == 4 else 0)
                        self.assertEqual((row['last_refresh_weight_preparation_attempted'], row['last_refresh_weight_prepared']), (0, 0))
                    graph, nodes, arcs = actual_projection(saved)
                    self.assertEqual((nodes, arcs), expected(ENRICHED_STATES, NAMES, ENRICHED_EDGES))
                    self.assertEqual(graph['reference'], b'AAA')

    def test_near_ties_print_actual_sum_separately_from_strict_root(self):
        states = ((0, 0, 0),) * 13
        names = {9: b'a', 10: b'b', 11: b'c', 12: b'd'}
        d = struct.unpack('<f', struct.pack('<f', 1e-10))[0]
        outside = struct.unpack('<f', struct.pack('<f', 3e-10))[0]
        edges = ((0, 2, 0, -0.), (0, 6, 0, d), (1, 9, 0, 0.), (1, 10, 1, 0.),
                 (2, 9, 0, 0.), (2, 10, 1, 0.), (2, 11, 2, 0.), (2, 12, 3, 0.),
                 (3, 9, 0, 0.), (3, 8, 1, 0.), (4, 9, 0, 0.), (4, 11, 1, 0.),
                 (5, 1, 0, 0.), (5, 11, 1, 0.), (6, 3, 0, 0.), (6, 5, 0, d),
                 (6, 7, 0, outside), (6, 12, 1, 0.), (7, 4, 0, 0.), (7, 10, 1, 0.),
                 (8, 10, 0, 0.), (8, 11, 1, 0.))
        with tempfile.TemporaryDirectory(prefix='ogi-script-weight-near-') as temporary:
            root = Path(temporary)
            source, saved = root / 'source.pb', root / 'owned.pb'
            source.write_bytes(native_bytes(states, names, edges))
            setup = (f'load(source,"{source}");merger_begin(builder,source);drop(source);'
                     'merger_optimize(builder,1979,18,1,sampling(edge_weight,33554432,33554432),rounds(4,2,1,64,1));'
                     f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");'
                     f'load(restored,"{saved}");drop(owned);validate(restored);')
            actual = self.launch(root, setup, '', 1, False)
            self.assertEqual((actual.returncode, actual.stderr), (0, ''), actual.stderr)
            summaries = self.rows(actual.stdout, 'merger_optimize')
            self.assertEqual(len(summaries), 1)
            summary = summaries[0]
            self.assert_weight(summary, 2 * d, 0.)
            self.assertEqual((summary['completed_iterations'], summary['patience_triggered']), (4, 1))
            self.assertEqual((summary['observed_pre_iteration_objective'], summary['best_observed_objective']), (0, 0))
            self.assertEqual(summary['last_initial_strict_minimum_edge_weight'], 0.)
            self.assertEqual((summary['last_initial_prepared'], summary['last_initial_weight_prepared']), (0, 1))
            iterations = self.rows(actual.stdout, 'merger_optimize_iteration')
            self.assertEqual([row['observed_sampled_edge_weight'] for row in iterations], [2 * d, 0., d, 2 * d])
            self.assertEqual([row['best_sampled_edge_weight'] for row in iterations], [2 * d, 0., 0., 0.])
            self.assertEqual([row['idle_iterations'] for row in iterations], [0, 0, 1, 2])
            for index, row in enumerate(iterations):
                self.assertEqual((row['iteration'], row['start']), (index, 18 + index))
                self.assertEqual((row['sampled_mutations_0'], row['fitch_score_0'], row['fitch_ua_score_0']), (0, 0, 0))
            initial = self.rows(actual.stdout, 'merger_optimize_initial')
            self.assertEqual(len(initial), 1)
            self.assertEqual(initial[0]['sampled_edge_weight'], 2 * d)
            _, nodes, arcs = actual_projection(saved)
            self.assertEqual((nodes, arcs), expected(states, names, edges))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
