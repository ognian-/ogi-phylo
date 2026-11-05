#!/usr/bin/env python3
"""Independent App348 authored MAT/reference-policy/owned native pipeline.

Frozen public contracts and old tuple/Sankoff/wire oracles only. No producer
implementation, native transcript or observed winner chooses these witnesses.
"""
import argparse
from copy import deepcopy
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_sampling_campaign import integer, message, varint
from test_larch3_weighted_command_cli import Model
from test_larch3_budgeted_command_cli import fixture as six_fixture, NAMES, STATES, LINKS
from test_larch3_merge_prepared_cli import actual_projection
from test_larch3_checkpoint_command_cli import union as tree_union


def partitions(model):
    def leaves(node):
        return (model.names[node],) if node in model.names else tuple(sorted(
            name for child in model.children[node] for name in leaves(child)))
    return {tuple(sorted(leaves(c) for c in children)) for node, children in model.children.items()
            if node != 0 and children}


def plan(model, pc=0, nc=1, k=1, reference=True):
    baseline, ua = model.score()
    domain = []
    for index, row in enumerate(model.enumerate(2)):
        if row['valid'] and row['score'] - baseline <= (0 if nc and reference else -1):
            domain.append(dict(row, index=index))
    domain.sort(key=lambda row: (row['score'], row['src'], row['dst'], row['index']))
    shortlist = domain[:k * (3 if nc else 1)]
    dictionary = partitions(model)
    evaluated = []
    for row in shortlist:
        changed = deepcopy(model);changed.apply(row['src'], row['dst'])
        novel = len(partitions(changed) - dictionary) if nc else 0
        cost = pc * (row['score'] - baseline) + (-nc if reference else nc) * novel
        evaluated.append(dict(row, novel=novel, cost=cost))
    accepted = [row for row in evaluated if row['cost'] <= 0] if reference else [row for row in evaluated if row['cost'] < 0]
    accepted.sort(key=lambda row: (row['cost'], row['src'], row['dst'], row['index']))
    return dict(baseline=baseline, ua=ua, domain=domain, evaluated=evaluated,
                negative=sum(row['cost'] < 0 for row in evaluated), selected=accepted[:k])


def literal(model, weights, move=None):
    """One bounded literal surgery and independent whole endpoint assignment."""
    m = deepcopy(model);weights = dict(weights)
    if move:
        src, dst = move;parent = m.parents();p, dp = parent[src], parent[dst]
        binary = len(m.children[p]) == 2
        if binary:
            sibling = next(c for c in m.children[p] if c != src);grand = parent[p]
            del weights[grand, p];del weights[p, sibling];weights[grand, sibling] = 1.
        del weights[p, src];del weights[dp, dst]
        graft = m.next;weights[dp, graft] = weights[graft, dst] = weights[graft, src] = 1.
        m.apply(src, dst)
    order = [0]
    for node in order: order.extend(m.children[node])
    assigned = {node: [] for node in order}
    for site in range(3):
        cost = {}
        for node in reversed(order):
            cost[node] = [int(state != m.states[node][site]) * 1000000 if node in m.names else
                          sum(min(cost[c][s] + int(state != s) for s in range(4)) for c in m.children[node]) for state in range(4)]
        parent = m.parents()
        for node in order:
            preferred = m.states[0][site] if node == 0 else assigned[parent[node]][site]
            choices = [state for state in range(4) if cost[node][state] == min(cost[node])]
            assigned[node].append(preferred if node == 0 or preferred in choices else choices[0])
    def leaves(node):
        return (m.names[node],) if node in m.names else tuple(sorted(name for c in m.children[node] for name in leaves(c)))
    edges = [(parent, child, rank, weights[parent, child]) for parent in order
             for rank, child in enumerate(sorted(m.children[parent], key=leaves))]
    return {node: tuple(values) for node, values in assigned.items()}, edges


def expected(model, weights, selected, baselines=2):
    trees = [literal(model, weights) for _ in range(baselines)]
    trees += [literal(model, weights, (row['src'], row['dst'])) for row in selected]
    return tree_union(trees, model.names)[:2]


def mat_fixture():
    # Two bad groups under one parent: raw4 / raw9; corrected dense order is
    # a,c,b,d. All inherited states, full names and original edge weights stay.
    names = {2: b'a-original-full-name', 3: b'b-original-full-name',
             4: b'c-original-full-name', 5: b'd-original-full-name'}
    states = {0: (0, 0, 0), 1: (0, 0, 0), 2: (1, 1, 0),
              3: (2, 2, 0), 4: (3, 3, 0), 5: (0, 0, 0)}
    edges = ((0, 1, 0, -0.), (1, 2, 4, 2.), (1, 3, 4, 3.), (1, 4, 9, 4.), (1, 5, 9, 5.))
    data = message(3, b'mat-reference-pipeline') + message(4, b'AAA')
    for i, (parent, child, clade, weight) in enumerate(edges):
        edge = integer(1, 1700 + i) + integer(2, parent) + integer(3, clade) + integer(4, child)
        for site, (before, after) in enumerate(zip(states[parent], states[child]), 1):
            if before != after:edge += message(5, integer(1, site) + integer(2, before) + message(3, varint(after)))
        data += message(1, edge + varint(6 << 3 | 5) + struct.pack('<f', weight))
    for node in range(6):data += message(2, integer(1, node) + (message(2, names[node]) if node in names else b''))
    # Automatic rounds sample CURRENT from the canonical merger snapshot,
    # not the repaired import's raw clade order. The closed merge rank fixture
    # fixes leaf suffix IDs by full-name lexical rank and its clades likewise:
    # UA0/root1/leaves2a,3b,4c,5d. Fresh Fitch preserves that runtime order.
    m = Model();m.names = dict(names);m.states = dict(states)
    m.children = {0: [1], 1: [2, 3, 4, 5], 2: [], 3: [], 4: [], 5: []}
    m.next = 6;m.edge_slots = 5
    weights = {(p, c): w for p, c, _, w in edges}
    return data, m, weights


class ReferenceWeightedCli(unittest.TestCase):
    processes = 0

    def invoke(self, script, flags=(), submission=False):
        type(self).processes += 1
        record = ARTIFACTS / f'{type(self).processes:03d}'
        record.mkdir()
        script_path = record / 'submission.l3'
        script_path.write_text(script, encoding='utf-8')
        paths = sorted({Path(value) for value in re.findall(r'"(/[^\"]+)"', script)})
        def retain(phase):
            for index, path in enumerate(paths):
                if path.is_file():shutil.copyfile(path, record / f'{phase}-{index}-{path.name}')
        command = [str(OPTIONS.larch3), *LIMITS, '--max-node-site-work', '1000000000', *flags]
        if submission:
            command += ['--stay', '--script-mode', 'submission', '--script', str(script_path)]
        (record / 'argv.json').write_text(json.dumps(command, indent=2) + '\n')
        retain('before')
        try:
            raw = subprocess.run(command, input=b'' if submission else script.encode(), capture_output=True, timeout=60)
        except subprocess.TimeoutExpired as failure:
            (record / 'stdout.bin').write_bytes(failure.stdout or b'')
            (record / 'stderr.bin').write_bytes(failure.stderr or b'')
            retain('after')
            raise
        (record / 'stdout.bin').write_bytes(raw.stdout)
        (record / 'stderr.bin').write_bytes(raw.stderr)
        (record / 'returncode.txt').write_text(str(raw.returncode) + '\n')
        retain('after')
        print(f'reference_weighted_cli child={type(self).processes} exit={raw.returncode} retained={record}', flush=True)
        return subprocess.CompletedProcess(raw.args, raw.returncode, raw.stdout.decode('utf-8', 'replace'), raw.stderr.decode('utf-8', 'replace'))

    @staticmethod
    def rows(result, tag=None):
        return [dict(word.split('=', 1) for word in line.split() if '=' in word)
                for line in result.stdout.splitlines() if tag is None or line.startswith(tag + ' ')]

    def okay(self, result):
        self.assertEqual((result.returncode, result.stderr), (0, ''), result.stdout)
        inventory = self.rows(result, 'objects')[-1]
        self.assertEqual(tuple(inventory[key] for key in ('graphs', 'folds', 'private_owned_bytes', 'private_reserved_bytes')), ('0',) * 4)

    def science(self, path, model, weights, selected, identity, baselines=2):
        graph, nodes, arcs = actual_projection(path)
        self.assertEqual((nodes, arcs), expected(model, weights, selected, baselines))
        # Canonical merge snapshots retain reference DNA and omit source ID.
        self.assertEqual((graph['reference'], graph['reference_id']), (b'AAA', identity))
        self.assertEqual({name: graph['states'][node] for node, name in graph['nodes'].items() if name is not None},
                         {name: model.states[node] for node, name in model.names.items()})
        # Complete projected endpoint states, clade partitions, source weights,
        # full names and mutation tuples above make an owned structural witness.
        for row in selected:
            whole = literal(model, weights, (row['src'], row['dst']))
            total = sum(a != b for p, c, _, _ in whole[1] for a, b in zip(whole[0][p], whole[0][c]))
            ua = sum(a != b for p, c, _, _ in whole[1] if p == 0 for a, b in zip(whole[0][p], whole[0][c]))
            self.assertEqual((total, ua), (row['score'], row['ua']))

    def optimize(self, saved, lanes, reference=True):
        selector = 'reference_weighted_best,' if reference else ''
        if saved:
            # Two real chunks on the same strict plateau. No candidate changes
            # the prefix, so three baseline contributions have an exact oracle.
            execution = f'execution(1,{lanes},4194304,16777216,scoring(1,0,16777216))'
            return ('merger_optimize_begin(builder,1979,12,0,sampling(minimum,33554432,33554432),'
                    f'rounds({selector}2,2,1,64,0,{execution},1));'
                    'merger_optimize_status(builder);merger_optimize_step(builder,1);merger_optimize_status(builder);')
        execution = f'execution(1,{lanes},4194304,16777216,scoring(0,1,16777216))'
        return ('merger_optimize(builder,1979,12,1,sampling(minimum,33554432,33554432),'
                f'rounds({selector}1,1,1,64,1,{execution}));')

    def continued(self, actual):
        begin = self.rows(actual, 'merger_optimize_begin');step = self.rows(actual, 'merger_optimize_step')
        self.assertEqual((len(begin), len(step)), (1, 1), actual.stdout)
        for iteration, row in enumerate((begin[0], step[0])):
            self.assertEqual(tuple(row[key] for key in ('first_iteration', 'attempted_iterations', 'completed_iterations', 'baseline_added', 'alternatives_added', 'public_add_attempts', 'run_completed')),
                             (str(iteration), '1', '1', '1', '0', '1', str(iteration)))
            self.assertEqual((row['move_policy'], row['cost_policy'], row['parsimony_coefficient'], row['novelty_coefficient'], row['delta_ceiling']), ('3', 'reference_nodes', '1', '0', '-1'))
            self.assertEqual((row['last_row0_eligible_candidates'], row['last_row0_shortlisted_candidates']), ('0', '0'))
        progress = self.rows(actual, 'optimizer_progress')
        self.assertEqual([row['next_iteration'] for row in progress], ['1', '1', '2', '2'])
        self.assertEqual([row['terminal'] for row in progress], ['0', '0', '1', '1'])
        self.assertTrue(all(row['total_iterations'] == '2' and row['failed'] == '0' for row in progress))
        iterations = self.rows(actual, 'optimizer_iteration')
        self.assertEqual([(row['iteration'], row['start'], row['baseline_added'], row['alternatives_added']) for row in iterations], [('0', '12', '1', '0'), ('1', '13', '1', '0')])

    def test_repaired_mat_to_reference_policy_owned_reload(self):
        for storage, workers, lanes, saved in (('chain', '1', 1, False), ('cdra', '4', 4, True)):
            with self.subTest(storage=storage, saved=saved), tempfile.TemporaryDirectory(prefix='ogi-mat-reference-cli-') as temporary:
                root = Path(temporary);source, target = root / 'mat.pb', root / 'owned.pb'
                data, model, weights = mat_fixture();source.write_bytes(data)
                truth = plan(model, pc=1 if saved else 0, nc=0 if saved else 1)
                self.assertEqual((truth['baseline'], truth['ua']), (6, 0))
                if saved:self.assertEqual((truth['domain'], truth['evaluated'], truth['selected'], truth['negative']), ([], [], [], 0))
                else:
                    self.assertEqual((len(truth['domain']), len(truth['evaluated']), truth['negative']), (12, 3, 3))
                    self.assertEqual((truth['selected'][0]['src'], truth['selected'][0]['dst'], truth['selected'][0]['novel'], truth['selected'][0]['cost']), (2, 3, 2, -2))
                script = (f'load(source,"{source}");stats(source);validate(source);merger_begin(builder,source);drop(source);' +
                          self.optimize(saved, lanes) +
                          f'merger_publish(owned,builder);merger_retire(builder);validate(owned);save(owned,"{target}");drop(owned);'
                          f'load(reloaded,"{target}");stats(reloaded);validate(reloaded);drop(reloaded);objects;')
                actual = self.invoke(script, ('--storage', storage, '--workers', workers), submission=True)
                self.okay(actual);self.assertEqual(source.read_bytes(), data)
                if saved:self.continued(actual)
                stats = self.rows(actual, 'stats');self.assertEqual(len(stats), 2, actual.stdout)
                self.assertEqual(tuple(stats[0][key] for key in ('native_clade_groups_repaired', 'native_clade_edges_reassigned')), ('2', '4'))
                self.assertGreater(int(stats[0]['native_clade_repair_work']), 0)
                self.assertTrue(all(key not in stats[1] for key in ('native_clade_groups_repaired', 'native_clade_edges_reassigned', 'native_clade_repair_work')))
                policies = [row for row in self.rows(actual) if row.get('cost_policy') == 'reference_nodes']
                self.assertTrue(policies, actual.stdout)
                for row in policies:self.assertEqual((row['move_policy'], row['combined_inclusive']), ('3', '1'))
                self.science(target, model, weights, truth['selected'], b'', 3 if saved else 2)
                fresh = self.invoke(f'load(owned,"{target}");validate(owned);drop(owned);objects;')
                self.okay(fresh);self.science(target, model, weights, truth['selected'], b'', 3 if saved else 2)

    def test_whole_plateau_shortlist_stable_ties_and_old_positive_policy(self):
        m = Model();weights = {(p, c): w for p, c, _, w in LINKS}
        for saved, lanes, reference in ((False, 1, True), (True, 4, True), (False, 1, False)):
            with self.subTest(saved=saved, lanes=lanes, reference=reference), tempfile.TemporaryDirectory(prefix='ogi-reference-shortlist-cli-') as temporary:
                root = Path(temporary);source, target = root / 'six.pb', root / 'owned.pb';source.write_bytes(six_fixture())
                truth = plan(m, pc=1 if saved else 0, nc=0 if saved else 1, reference=reference)
                if saved:self.assertEqual((truth['domain'], truth['evaluated'], truth['selected'], truth['negative']), ([], [], [], 0))
                elif reference:
                    self.assertEqual((truth['baseline'], truth['ua'], len(truth['domain']), len(truth['evaluated']), truth['negative']), (2, 1, 18, 3, 3))
                    self.assertEqual((truth['selected'][0]['index'], truth['selected'][0]['src'], truth['selected'][0]['dst'], truth['selected'][0]['cost']), (5, 3, 4, -2))
                else:self.assertEqual(truth['selected'], [])
                script = (f'load(source,"{source}");merger_begin(builder,source);drop(source);' + self.optimize(saved, lanes, reference) +
                          f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{target}");drop(owned);'
                          f'load(reloaded,"{target}");validate(reloaded);drop(reloaded);objects;')
                actual = self.invoke(script, ('--workers', '4' if lanes > 1 else '1'))
                self.okay(actual)
                if saved:self.continued(actual)
                self.science(target, m, weights, truth['selected'], b'', 3 if saved else 2)
                if not reference:self.assertNotIn('cost_policy=reference_nodes', actual.stdout)

    def test_policy_errors_preserve_prefix_and_partial_overlap_validation_boundary(self):
        with tempfile.TemporaryDirectory(prefix='ogi-reference-policy-guards-') as temporary:
            root = Path(temporary);source, before, forbidden = root / 'six.pb', root / 'prefix.pb', root / 'forbidden.pb'
            source.write_bytes(six_fixture());original = source.read_bytes()
            command = self.optimize(False, 1).replace('scoring(0,1,16777216)', 'scoring(0,1,1)')
            script = (f'load(source,"{source}");merger_begin(builder,source);merger_publish(prior,builder);save(prior,"{before}");drop(prior);' + command +
                      f'merger_publish(forbidden,builder);save(forbidden,"{forbidden}");')
            actual = self.invoke(script)
            self.assertEqual(actual.returncode, 1, actual.stderr);self.assertFalse(forbidden.exists())
            self.assertNotIn('ownership imbalance', actual.stderr);self.assertEqual(source.read_bytes(), original)
            self.assertTrue(before.exists(), actual.stderr)
            graph, nodes, arcs = actual_projection(before);m = Model();weights = {(p, c): w for p, c, _, w in LINKS}
            self.assertEqual((nodes, arcs), tree_union([literal(m, weights)], m.names)[:2])
            bad = ('rounds(reference_weighted_best,1,1,1,64,1)',
                   'rounds(reference_weighted_best,1,1,1,64,1,execution(1,1,4194304,16777216))',
                   'rounds(reference_weighted_best,1,1,1,64,1,execution(1,1,4194304,16777216,scoring(2147483648,1,16777216)))')
            for rounds in bad:
                text = (f'load(source,"{source}");merger_begin(builder,source);'
                        f'merger_optimize(builder,1979,12,1,sampling(minimum,33554432,33554432),{rounds});')
                denied = self.invoke(text, submission=True)
                self.assertEqual(denied.returncode, 1);self.assertEqual(denied.stdout, '')
                self.assertIn('committed_commands=0;', denied.stderr)
            # Reuse the unchanged closed partial-overlap wire fixture; unlike
            # the all-disjoint MAT above it must retain the old validation stage.
            from test_larch3_validate_cli import contradictory_clades
            overlap = root / 'overlap.pb';overlap.write_bytes(contradictory_clades())
            failed = self.invoke(f'load(bad,"{overlap}");objects;validate(bad);')
            self.assertEqual(failed.returncode, 1);self.assertIn('committed_commands=2;', failed.stderr)
            self.assertEqual(len(self.rows(failed, 'loaded')), 1);self.assertEqual(self.rows(failed, 'validated'), [])


if __name__ == '__main__':
    parser = argparse.ArgumentParser();parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--artifacts', type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    artifact_parent = OPTIONS.artifacts or Path(tempfile.gettempdir()) / 'ogi-reference-weighted-artifacts'
    artifact_parent.mkdir(parents=True, exist_ok=True)
    ARTIFACTS = Path(tempfile.mkdtemp(prefix='run-', dir=artifact_parent))
    print(f'reference_weighted_artifacts={ARTIFACTS}', flush=True)
    unittest.main(argv=[sys.argv[0], *remaining])
