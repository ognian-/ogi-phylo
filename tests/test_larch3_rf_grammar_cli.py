#!/usr/bin/env python3
"""Authored RF modes, exact signed observations and source-free DAG payloads."""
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

STATES = ((0, 0, 0),) * 5 + ((1, 0, 0),) + ((0, 0, 0),) * 5
NAMES = {7: b'a', 8: b'b', 9: b'c', 10: b'd'}
EDGES = ((0, 1, 0, -0.), (0, 2, 0, 2.),
         (1, 3, 0, 3.), (1, 4, 1, 4.), (2, 5, 0, -3.5), (2, 6, 1, 6.),
         (3, 7, 0, 7.), (3, 8, 1, 8.), (4, 9, 0, 9.), (4, 10, 1, 10.),
         (5, 7, 0, 11.), (5, 9, 1, 0.), (6, 8, 0, 13.), (6, 10, 1, 14.))
ENRICHED_STATES = STATES + ((0, 0, 0),)
ENRICHED_EDGES = EDGES + ((2, 11, 0, -3.5), (11, 7, 0, 11.), (11, 9, 1, 0.))
SIGNED = {'observed_sampled_rf_sum', 'best_sampled_rf_sum', 'sampled_rf_sum'}
for prefix in ('last_initial_', 'last_refresh_'):
    SIGNED.update(prefix + key for key in
                  ('strict_optimal_rf_sum', 'rf_shift_sum', 'rf_optimal_unshifted_sum'))
    SIGNED.update(f'{prefix}row{row}_sampled_rf_sum' for row in range(4))


def expected():
    identities = roles(dict(enumerate(ENRICHED_STATES)), NAMES, ENRICHED_EDGES, 0)
    arcs = Counter((identities[parent], identities[child], clade, struct.pack('<f', weight),
                    tuple((position, before, (after,), b'')
                          for position, (before, after) in enumerate(
                              zip(ENRICHED_STATES[parent], ENRICHED_STATES[child]), 1)
                          if before != after))
                   for parent, child, clade, weight in ENRICHED_EDGES)
    return Counter(identities.values()), arcs


def rf_sums(worlds):
    # Proper rooted clades; common root/singletons cancel. Repeated physical
    # worlds stay separate, despite equal topology and differing genomes.
    return [sum(len(left ^ right) for right in worlds) for left in worlds]


class RfGrammarCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f'rf_grammar_cli actual_subprocesses={cls.processes}')

    def launch(self, root, setup, workers, count=1, stdin=None):
        script = root / 'commands.l3'
        script.write_text(setup, encoding='ascii')
        limits = list(LIMITS)
        # Preserve each real private LIMIT; COUNT4 needs608MiB under this
        # existing CLI geometry, rather than the inherited512MiB aggregate.
        aggregate = limits.index('--aggregate-bytes') + 1
        planned = (64 + 32 + 32 + 32 + 32 + count * (32 + 32 + 8 + 32)) * (1 << 20)
        limits[aggregate] = str(max(int(limits[aggregate]), planned))
        type(self).processes += 1
        flags = ['--stay'] if stdin is not None else []
        actual = subprocess.run([str(OPTIONS.larch3), *limits, '--workers', str(workers),
                                 '--storage', 'chain' if workers == 1 else 'cdra',
                                 '--script-mode', 'submission', '--script', str(script), *flags],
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
                if key in SIGNED:
                    row[key] = int(value)
                    self.assertEqual(value, str(row[key]))
                    self.assertTrue(-(1 << 63) <= row[key] < (1 << 63))
                else:
                    self.assertTrue(value.isdecimal(), (tag, key, value))
                    row[key] = int(value)
                    self.assertLess(row[key], 1 << 64)
            result.append(row)
        return result

    def objective(self, row, score):
        self.assertEqual((row['observed_sampled_rf_sum'], row['best_sampled_rf_sum']), (score, score))
        self.assertNotIn('observed_sampled_edge_weight', row)

    def payload(self, saved):
        graph, nodes, arcs = actual_projection(saved)
        self.assertEqual((nodes, arcs), expected())
        self.assertEqual(graph['reference'], b'AAA')

    def test_local_two_and_counted_four_match_physical_rf_and_owned_payload(self):
        self.assertEqual(rf_sums([frozenset((3, 12)), frozenset((5, 10))]), [4, 4])
        self.assertEqual(rf_sums([frozenset((3, 12)), frozenset((5, 10)),
                                  frozenset((5, 10))]), [8, 4, 4])
        with tempfile.TemporaryDirectory(prefix='ogi-rf-grammar-batches-') as temporary:
            root = Path(temporary)
            source = root / 'source.pb'
            source.write_bytes(native_bytes(STATES, NAMES, EDGES))
            for mode, count, workers, maximum in (('rf_minsum', 2, 1, False),
                                                   ('rf_maxsum_uniform', 4, 4, True)):
                with self.subTest(mode=mode):
                    saved = root / f'owned-{mode}.pb'
                    setup = (f'load(source,"{source}");merger_begin(builder,source);drop(source);'
                             'const unit=1048576;'
                             f'merger_optimize(builder,1900+79,0,{count},sampling({mode},32*unit,32*unit),rounds(2,4,1,64,1));'
                             f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");'
                             f'load(restored,"{saved}");drop(owned);validate(restored);')
                    stdout = self.launch(root, setup, workers, count)
                    summary, = self.rows(stdout, 'merger_optimize')
                    natural = 8 if maximum else 4
                    self.objective(summary, natural)
                    self.assertEqual((summary['count'], summary['completed_iterations']), (count, 2))
                    self.assertEqual((summary['sampling_domain'], summary['sampling_policy']), (5 if maximum else 4, int(maximum)))
                    self.assertEqual((summary['last_initial_prepared'], summary['last_initial_rf_prepared']), (0, 1))
                    self.assertEqual((summary['last_initial_rf_represented_trees'], summary['last_initial_rf_optimal_trees']),
                                     (3, 1 if maximum else 0))
                    self.assertEqual((summary['last_initial_strict_optimal_rf_sum'], summary['last_initial_rf_shift_sum'],
                                      summary['last_initial_rf_optimal_unshifted_sum']), (natural, 21, natural - 21))
                    self.assertNotIn('observed_rf_sample_id', summary)
                    iterations = self.rows(stdout, 'merger_optimize_iteration')
                    self.assertEqual([row['observed_sampled_rf_sum'] for row in iterations], [4, natural])
                    self.assertEqual([row['observed_rf_sample_id'] for row in iterations], [0, count])
                    self.assertEqual([row['idle_iterations'] for row in iterations], [0, 0 if maximum else 1])
                    for index, row in enumerate(iterations):
                        self.assertEqual((row['iteration'], row['start']), (index, count * index))
                        self.assertEqual((row['observed_pre_iteration_objective'], row['best_observed_objective']), (0, 0))
                        for slot in range(count):
                            self.assertEqual(row[f'fitch_score_{slot}'], 0)
                    initial = self.rows(stdout, 'merger_optimize_initial')
                    self.assertEqual([row['id'] for row in initial], list(range(count, 2 * count)))
                    self.assertEqual([row['sampled_rf_sum'] for row in initial], [natural] * count)
                    self.payload(saved)

    def test_persistent_minimum_counted_and_maximum_local_sessions(self):
        with tempfile.TemporaryDirectory(prefix='ogi-rf-grammar-sessions-') as temporary:
            root = Path(temporary)
            source = root / 'source.pb'
            source.write_bytes(native_bytes(STATES, NAMES, EDGES))
            for mode, workers, maximum in (('rf_minsum_uniform', 4, False), ('rf_maxsum', 1, True)):
                with self.subTest(mode=mode):
                    saved = root / f'session-{mode}.pb'
                    setup = (f'load(source,"{source}");merger_begin(builder,source);drop(source);'
                             f'merger_optimize_begin(builder,1979,0,0,sampling({mode},33554432,33554432),rounds(3,4,1,64,0));'
                             'merger_optimize_status(builder);')
                    stdin = ('merger_optimize_status(builder);\n'
                             'merger_optimize_step(builder,1+1);merger_optimize_status(builder);\n'
                             f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");'
                             f'load(restored,"{saved}");drop(owned);validate(restored);quit;\n')
                    stdout = self.launch(root, setup, workers, stdin=stdin)
                    progress = self.rows(stdout, 'optimizer_progress')
                    self.assertEqual([row['next_iteration'] for row in progress], [1, 1, 1, 3, 3])
                    for row in progress:
                        self.objective(row, 8 if maximum and row['next_iteration'] > 1 else 4)
                        self.assertNotIn('observed_rf_sample_id', row)
                        self.assertEqual((row['failed'], row['best_objective'], row['scan_lanes']), (0, 0, workers))
                        self.assertEqual(row['terminal'], int(row['next_iteration'] == 3))
                    begin, = self.rows(stdout, 'merger_optimize_begin')
                    step, = self.rows(stdout, 'merger_optimize_step')
                    self.objective(begin, 4)
                    self.objective(step, 8 if maximum else 4)
                    self.assertEqual(begin['last_initial_row0_sampled_rf_sum'], 4)
                    self.assertEqual(step['last_initial_row0_sampled_rf_sum'], 8 if maximum else 4)
                    self.assertEqual(begin['last_initial_rf_optimal_unshifted_sum'], -10)
                    self.assertEqual(step['last_initial_rf_optimal_unshifted_sum'], -13 if maximum else -17)
                    statuses = self.rows(stdout, 'merger_optimize_status')
                    self.assertEqual([row['count'] for row in statuses], [1, 1, 1])
                    for row in statuses:
                        self.assertNotIn('observed_rf_sample_id', row)
                    iterations = self.rows(stdout, 'optimizer_iteration')
                    self.assertEqual([row['iteration'] for row in iterations], [0, 1, 2])
                    self.assertEqual([row['observed_rf_sample_id'] for row in iterations], [0, 1, 2])
                    self.assertEqual([row['observed_sampled_rf_sum'] for row in iterations], [4, 8, 8] if maximum else [4, 4, 4])
                    self.payload(saved)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
