#!/usr/bin/env python3
"""Complementary original-A raw inside; independent owned whole-tree controls."""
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
EXPECTED_CLI_CALLS = 12
CALL_MATRIX = dict(B_only_A_singleton=3, partitioned_D12=3,
                   B_current_UA_TOTAL_tie=3, reversed_ORIGINAL_order=3)


class OriginalAInsideCli(unittest.TestCase):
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

    def scenario(self, label, mode='strict', storage='chain', only_b=False,
                 twelve=False, tie_b=False, reverse=False):
        def factory(a=0, b=0, c=0, donor=False):
            if reverse: a, b, c = 1 - a, 1 - b, 1 - c
            return literal.display(a, b, c, donor=donor, partitioned=mode == 'partitioned')
        trees = (factory(), factory(0, 0, 1, True),
                 factory(0 if only_b else 1, 1, 0, True))
        if twelve: trees += (factory(0, 2, 0, True),)
        actions = [(1, 2)]
        if twelve and storage == 'cdra': actions.append((3, 1))
        actions.append((2, 1 if only_b else 0))
        if twelve and storage == 'chain': actions.append((3, 1))
        observations = literal.observations(tie_b)
        if tie_b:
            observations = observations[0], tuple((2 if 4 <= leaf < 6 else 1 if 6 <= leaf < 8 else 15,)
                                                 for leaf in range(14))
        pool = (trees[0],)
        for index, secondary in actions: pool = literal.stage(pool, trees[index], secondary, mode)
        declared = literal.domain(pool, mode)
        expected = global_oracle.prediction(declared, observations)
        if tie_b:
            values = ((2, 1), (2, 1), (2, 0), (2, 0)) * 2
            self.assertEqual((expected['selected'], expected['value']), (0, (2, 1)))
        elif reverse:
            values = ((17, 2), (18, 3)) + ((20, 2), (21, 3)) * 3
            self.assertEqual(expected['selected'], 0)
        elif only_b:
            values = ((21, 3), (20, 2)) * 2
            self.assertEqual((declared['axes'][0]['derivations'], expected['selected']), (1, 1))
        else:
            values = ((21, 3), (20, 2)) * 3 + ((21, 3), (20, 2), (18, 3), (17, 2), (18, 3), (17, 2))
            self.assertEqual(expected['selected'], 9)
        self.assertEqual(expected['values'], values)
        if mode == 'partitioned':
            self.assertEqual(declared['axes'][0]['coordinates'][1], (1, 0, 0))
            self.assertEqual(declared['axes'][1]['coordinates'][2], (1, 0, 0))
        with tempfile.TemporaryDirectory(prefix='ogi-original-A-' + label + '-') as temporary:
            root = Path(temporary); paths = self.inputs(root, observations, trees)
            outputs = {name: root / (name + '.pb') for name in ('off', 'winner')}
            script = self.begin(paths, mode, actions)
            for name, kind in (('off', 'rs_part_bank_joint'), ('local', 'rs_part_bank_bnb'),
                               ('winner', 'rs_part_bank_global_bnb')):
                script += self.command(name, kind=kind)
            script += 'rs_part_bank_stats(bank);objects;rs_part_bank_retire(bank);objects;'
            for name in ('off', 'local', 'winner'):
                script += f'rs_score({name});'
                if name in outputs: script += f'rs_checkpoint({name},"{outputs[name]}");'
                script += f'rs_drop({name});'
            actual = self.invoke(script + 'objects;', ('--storage', storage))
            self.retired(actual)
            literal.fields(self, self.row(actual, 'rs_part_bank_joint off '), declared, observations, mode)
            local_oracle.fields(self, self.row(actual, 'rs_part_bank_bnb local '), declared, observations, mode)
            row = self.row(actual, 'rs_part_bank_global_bnb winner ')
            global_oracle.fields(self, row, declared, observations, mode)
            da, db = (axis['derivations'] for axis in declared['axes'][:2])
            prefixes, extra = da * db, da - 1 + db - 1 + (da - 1) * (db - 1)
            classes = len(set(zip(observations[0], *observations[1])))
            self.assertEqual(tuple(int(row[key]) for key in ('global_c_context_inside_reuses',
                'global_c_context_reused_forms', 'global_c_context_evaluated_forms',
                'global_c_context_reused_classes')),
                (prefixes - 1, 7 * (prefixes - 1 + extra),
                 21 * (prefixes - 1) - 6 * extra, classes * (prefixes - 1 + extra)))
            for name in ('off', 'local', 'winner'): self.score(actual, name, expected)
            for path in outputs.values(): self.owned_reload(path, observations, expected, storage)
            self.assertEqual(outputs['off'].read_bytes(), outputs['winner'].read_bytes())

    def test_complementary_A_and_held_B_and_original_authority(self):
        self.scenario('B_only_A_singleton', only_b=True)
        self.scenario('partitioned_D12', mode='partitioned', storage='cdra', twelve=True)
        self.scenario('B_current_UA_TOTAL_tie', tie_b=True)
        self.scenario('reversed_ORIGINAL_order', storage='cdra', reverse=True)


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
        print(json.dumps(dict(case='original-A-inside-cli', cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
            completed=completed), sort_keys=True))


if __name__ == '__main__': sys.exit(main())
