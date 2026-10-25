#!/usr/bin/env python3
"""Explicit script COUNT batches observe MIN original whole sums and first IDs."""
import argparse
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_merge_subdag_cli import actual_projection, native_bytes
from test_larch3_weight_modes_cli import (DOUBLES, EDGES, ENRICHED_EDGES,
                                         ENRICHED_STATES, NAMES, STATES, expected)


class WeightBatchesCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f'weight_batches_cli actual_subprocesses={cls.processes}')

    def launch(self, root, source, mode, count, workers, start, iterations, patience):
        saved = root / f'owned-{mode}-{count}-{start}.pb'
        script = root / 'commands.l3'
        script.write_text(
            f'load(source,"{source}");merger_begin(builder,source);drop(source);'
            'const unit=1048576;'
            f'merger_optimize(builder,1900+79,{start},{count},sampling({mode},32*unit,32*unit),'
            f'rounds({iterations},{patience},1,64,1));'
            f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");'
            f'load(restored,"{saved}");drop(owned);validate(restored);', encoding='ascii')
        # MAIN64 + MERGE32 + CTRL32 + original/refresh SOURCE32 each,
        # then COUNT * (TREE32 + extraction32 + WORK8 + assignment32).
        # Preserve every private LIMIT and raise only this test's aggregate
        # when its real batch reservation exceeds the inherited512MiB.
        limits = list(LIMITS)
        aggregate = limits.index('--aggregate-bytes') + 1
        planned = (64 + 32 + 32 + 32 + 32 + count * (32 + 32 + 8 + 32)) * (1 << 20)
        limits[aggregate] = str(max(int(limits[aggregate]), planned))
        type(self).processes += 1
        result = subprocess.run([str(OPTIONS.larch3), *limits, '--workers', str(workers),
                                 '--storage', 'chain' if workers == 1 else 'cdra',
                                 '--script-mode', 'submission', '--script', str(script)],
                                text=True, capture_output=True, timeout=90)
        self.assertEqual((result.returncode, result.stderr), (0, ''), result.stderr)
        return result.stdout, saved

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
                    self.assertTrue(value.isdecimal(), (key, value))
                    row[key] = int(value)
                    self.assertLessEqual(row[key], 2**64 - 1)
            result.append(row)
        return result

    def test_counted_four_and_local_two_select_row_one_then_first_exact_tie(self):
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
        with tempfile.TemporaryDirectory(prefix='ogi-weight-batch-near-') as temporary:
            root = Path(temporary)
            source = root / 'source.pb'
            source.write_bytes(native_bytes(states, names, edges))
            # COUNT4 gives two exact zero winners49/50. COUNT2 still proves
            # row0's nonzero nested tolerance sum is not the batch objective.
            for mode, count, workers, start, weights in (
                    ('edge_weight_uniform', 4, 4, 48, [2 * d, 0., 0., 2 * d]),
                    ('edge_weight', 2, 1, 18, [2 * d, 0.])):
                with self.subTest(mode=mode, count=count):
                    stdout, saved = self.launch(root, source, mode, count, workers, start, 1, 1)
                    summaries = self.rows(stdout, 'merger_optimize')
                    self.assertEqual(len(summaries), 1)
                    summary = summaries[0]
                    self.assertEqual((summary['count'], summary['completed_iterations']), (count, 1))
                    self.assertEqual((summary['observed_sampled_edge_weight'], summary['best_sampled_edge_weight']), (0., 0.))
                    self.assertEqual(summary['last_initial_strict_minimum_edge_weight'], 0.)
                    self.assertEqual((summary['last_initial_prepared'], summary['last_initial_weight_prepared']), (0, 1))
                    self.assertEqual(summary['last_initial_weight_minimum_trees'], 3 if count == 4 else 0)
                    self.assertNotIn('observed_weight_sample_id', summary)
                    iterations = self.rows(stdout, 'merger_optimize_iteration')
                    self.assertEqual(len(iterations), 1)
                    iteration = iterations[0]
                    self.assertEqual((iteration['observed_weight_sample_id'], iteration['start']), (start + 1, start))
                    self.assertEqual((iteration['observed_sampled_edge_weight'], iteration['best_sampled_edge_weight']), (0., 0.))
                    initial = self.rows(stdout, 'merger_optimize_initial')
                    self.assertEqual([row['id'] for row in initial], list(range(start, start + count)))
                    self.assertEqual([row['sampled_edge_weight'] for row in initial], weights)
                    for row in initial:
                        self.assertEqual((row['sampled_mutations'], row['fitch_score'], row['fitch_ua_score']), (0, 0, 0))
                    _, nodes, arcs = actual_projection(saved)
                    self.assertEqual((nodes, arcs), expected(states, names, edges))

    def test_four_negative_rows_keep_patience_and_source_free_enrichment(self):
        with tempfile.TemporaryDirectory(prefix='ogi-weight-batch-negative-') as temporary:
            root = Path(temporary)
            source = root / 'source.pb'
            source.write_bytes(native_bytes(STATES, NAMES, EDGES))
            stdout, saved = self.launch(root, source, 'edge_weight', 4, 4, 0, 4, 2)
            summaries = self.rows(stdout, 'merger_optimize')
            self.assertEqual(len(summaries), 1)
            summary = summaries[0]
            self.assertEqual((summary['completed_iterations'], summary['patience_triggered']), (3, 1))
            self.assertEqual((summary['observed_sampled_edge_weight'], summary['best_sampled_edge_weight']), (-.5, -.5))
            self.assertNotIn('observed_weight_sample_id', summary)
            iterations = self.rows(stdout, 'merger_optimize_iteration')
            self.assertEqual([row['observed_weight_sample_id'] for row in iterations], [0, 4, 8])
            self.assertEqual([row['idle_iterations'] for row in iterations], [0, 1, 2])
            for index, row in enumerate(iterations):
                self.assertEqual((row['iteration'], row['start']), (index, 4 * index))
                self.assertEqual((row['observed_sampled_edge_weight'], row['best_sampled_edge_weight']), (-.5, -.5))
                self.assertEqual((row['observed_pre_iteration_objective'], row['best_observed_objective']), (0, 0))
                for slot in range(4):
                    self.assertEqual(row[f'fitch_score_{slot}'], 0)
                    if not index:
                        self.assertEqual(row[f'sampled_mutations_{slot}'], 3)
            _, nodes, arcs = actual_projection(saved)
            self.assertEqual((nodes, arcs), expected(ENRICHED_STATES, NAMES, ENRICHED_EDGES))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
