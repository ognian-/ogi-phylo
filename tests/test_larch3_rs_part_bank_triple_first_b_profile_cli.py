#!/usr/bin/env python3
"""One retained first-B profile; current whole authority and original-group ownership."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import rs_part_bank_triple_global_oracle as global_oracle
import rs_part_bank_triple_bnb_oracle as local_oracle
import test_larch3_rs_part_bank_triple_global_bnb_cli as previous

literal, old = global_oracle.literal, global_oracle.literal.old
CLI_CALLS = 0
EXPECTED_CLI_CALLS = 18
CALL_MATRIX = dict(two_A_groups_one_B_lane=3, later_B_keeps_A_lane=3,
                   first_B_nonzero_row00=3, singleton_B_no_owner=3,
                   singleton_A_no_owner=3, current_UA_TOTAL_tie=3)


class FirstBProfileCli(unittest.TestCase):
    rows = staticmethod(previous.GlobalTripleCli.rows)
    row = previous.GlobalTripleCli.row
    success = previous.GlobalTripleCli.success
    retired = previous.GlobalTripleCli.retired
    inputs = staticmethod(previous.GlobalTripleCli.inputs)
    begin = previous.GlobalTripleCli.begin
    score = previous.GlobalTripleCli.score
    wire = previous.GlobalTripleCli.wire
    owned_reload = previous.GlobalTripleCli.owned_reload
    command = staticmethod(previous.GlobalTripleCli.command)

    def invoke(self, script='', flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, '--max-search-leaves', '14',
            '--max-node-site-work', str(old.WORK), '--tile-sites', '4', *flags],
            input=script, text=True, capture_output=True, timeout=45)

    def scenario(self, label, kind, storage):
        topology_mode = 'partitioned' if kind in ('A3', 'B3', 'rowB') else 'strict'

        def reverse_A(tree):
            if literal.pair.members(tree) == literal.ANCHORS[0]:
                return tuple(reversed(tree))
            return tree if isinstance(tree, str) else tuple(reverse_A(child) for child in tree)

        def factory(a=0, b=0, c=0, donor=False):
            tree = literal.display(1 if a else 0, 2 if kind == 'rowB' and b else b, c, donor=donor,
                                   partitioned=topology_mode == 'partitioned')
            return reverse_A(tree) if kind == 'A3' and a == 1 else tree

        trees = (factory(), factory(0, 0, 1, True),
                 factory(0 if kind == 'A1' else 1, 0 if kind == 'B1' else 1, 0, True))
        if kind == 'A3': trees += (factory(2, 1, 0, True),)
        if kind == 'B3': trees += (factory(0, 2, 0, True),)
        actions = [(1, 2)]
        if kind == 'B3': actions.append((3, 1))
        actions.append((2, 1 if kind == 'A1' else 0))
        if kind == 'A3': actions.append((3, 0))
        observations = literal.observations(kind == 'tie')
        if kind == 'tie':
            observations = observations[0], tuple((2 if 4 <= leaf < 6 else 1 if 6 <= leaf < 8 else 15,)
                                                 for leaf in range(14))
        pool = (trees[0],)
        for index, secondary in actions: pool = literal.stage(pool, trees[index], secondary, topology_mode)
        declared = literal.domain(pool, topology_mode)
        expected = global_oracle.prediction(declared, observations)
        if kind == 'A3':
            values = ((21, 3), (20, 2)) * 3 + ((18, 3), (17, 2)) + ((21, 3), (20, 2), (18, 3), (17, 2))
            self.assertEqual(tuple(axis['derivations'] for axis in declared['axes']), (3, 2, 2))
            self.assertEqual(tuple(declared['axes'][0]['coordinates']), ((0, 0, 0), (0, 1, 0), (1, 0, 0)))
            self.assertEqual(expected['selected'], 7)
        elif kind == 'B3':
            values = ((21, 3), (20, 2)) * 3 + ((21, 3), (20, 2), (18, 3), (17, 2), (18, 3), (17, 2))
            self.assertEqual(tuple(axis['derivations'] for axis in declared['axes']), (2, 3, 2))
            self.assertEqual(declared['axes'][1]['coordinates'][2], (1, 0, 0))
            self.assertEqual(expected['selected'], 9)
        elif kind in ('B1', 'A1'):
            values = ((21, 3), (20, 2)) * 2
            self.assertEqual(tuple(axis['derivations'] for axis in declared['axes']), (2, 1, 2) if kind == 'B1' else (1, 2, 2))
            self.assertEqual(expected['selected'], 1)
        elif kind == 'rowB':
            values = ((21, 3), (20, 2)) * 3 + ((18, 3), (17, 2))
            self.assertEqual(tuple(axis['derivations'] for axis in declared['axes']), (2, 2, 2))
            self.assertEqual(declared['axes'][1]['coordinates'][1], (1, 0, 0))
            self.assertEqual(expected['selected'], 7)
        else:
            values = ((2, 1), (2, 1), (2, 0), (2, 0)) * 2
            self.assertEqual((expected['selected'], expected['value']), (0, (2, 1)))
        self.assertEqual(expected['values'], values)
        with tempfile.TemporaryDirectory(prefix='ogi-first-B-' + label + '-') as temporary:
            root = Path(temporary); paths = self.inputs(root, observations, trees)
            outputs = {name: root / (name + '.pb') for name in ('off', 'winner')}
            script = self.begin(paths, topology_mode, actions)
            for name, command in (('off', 'rs_part_bank_joint'), ('local', 'rs_part_bank_bnb'),
                                  ('winner', 'rs_part_bank_global_bnb')):
                script += self.command(name, kind=command)
            script += 'rs_part_bank_stats(bank);objects;rs_part_bank_retire(bank);objects;'
            for name in ('off', 'local', 'winner'):
                script += f'rs_score({name});'
                if name in outputs: script += f'rs_checkpoint({name},"{outputs[name]}");'
                script += f'rs_drop({name});'
            actual = self.invoke(script + 'objects;', ('--storage', storage))
            self.retired(actual)
            literal.fields(self, self.row(actual, 'rs_part_bank_joint off '), declared, observations, topology_mode)
            local_oracle.fields(self, self.row(actual, 'rs_part_bank_bnb local '), declared, observations, topology_mode)
            row = self.row(actual, 'rs_part_bank_global_bnb winner ')
            global_oracle.fields(self, row, declared, observations, topology_mode)
            da, db = (axis['derivations'] for axis in declared['axes'][:2])
            groups = da - 1 if db > 1 else 0
            classes = len(set(zip(observations[0], *observations[1])))
            hits = groups * max(db - 2, 0)
            for axis, fills, profile_hits in (('a', groups, hits), ('b', int(bool(groups)), groups)):
                wanted = dict(fills=fills, hits=profile_hits, capture_classes=fills * classes,
                              replay_classes=profile_hits * classes, retirements=fills,
                              peak_payload_bytes=32 * classes if fills else 0)
                self.assertEqual({key: int(row['global_' + axis + '_profile_' + key]) for key in wanted}, wanted)
                charge = int(row['global_' + axis + '_profile_peak_charge_bytes'])
                if fills: self.assertGreater(charge, 32 * classes)
                else: self.assertEqual(charge, 0)
                self.assertLessEqual(charge, int(row['query_peak_bytes']))
                self.assertGreater(int(row['global_' + axis + '_profile_work']), 0)
                self.assertLessEqual(int(row['global_' + axis + '_profile_work']),
                                     int(row['global_c_context_work']) + int(row['global_control_work']))
            for name in ('off', 'local', 'winner'): self.score(actual, name, expected)
            for path in outputs.values(): self.owned_reload(path, observations, expected, storage)
            self.assertEqual(outputs['off'].read_bytes(), outputs['winner'].read_bytes())

    def test_first_B_across_groups_current_closure_and_final_owned_whole(self):
        self.scenario('two_A_groups_one_B_lane', 'A3', 'chain')
        self.scenario('later_B_keeps_A_lane', 'B3', 'cdra')
        self.scenario('first_B_nonzero_row00', 'rowB', 'chain')
        self.scenario('singleton_B_no_owner', 'B1', 'cdra')
        self.scenario('singleton_A_no_owner', 'A1', 'chain')
        self.scenario('current_UA_TOTAL_tie', 'tie', 'chain')


def main():
    global OPTIONS
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file(): parser.error('--larch3 must identify an executable')
    completed = False
    try:
        result = unittest.main(argv=[sys.argv[0], *arguments], exit=False).result
        completed = result.wasSuccessful() and CLI_CALLS == EXPECTED_CLI_CALLS
        if result.wasSuccessful() and not completed:
            raise AssertionError(f'actual CLI calls {CLI_CALLS} != reviewed {EXPECTED_CLI_CALLS}')
        return 0 if completed else 1
    finally:
        print(json.dumps(dict(case='first-B-profile-cli', cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
            completed=completed), sort_keys=True))


if __name__ == '__main__': sys.exit(main())
