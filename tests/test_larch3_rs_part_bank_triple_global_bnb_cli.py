#!/usr/bin/env python3
"""Distinct global whole authority; actual OFF/local/global owned controls."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import rs_part_bank_triple_global_oracle as global_oracle
import rs_part_bank_triple_bnb_oracle as local_oracle
import test_larch3_rs_part_bank_triple_bnb_cli as previous

literal, old = global_oracle.literal, global_oracle.literal.old
CLI_CALLS = 0
CENSOR_STAGES = []
CALL_MATRIX = {'D8_D12_storage_partition_three_owned_reload_controls': 32,
               'tie_reverse_identityC_onlyC_three_owned_reload_controls': 16,
               'surface_caps_and_fresh_recovery': 8}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())

class GlobalTripleCli(unittest.TestCase):
    rows = staticmethod(previous.TripleBnbCli.rows)
    row = previous.TripleBnbCli.row
    success = previous.TripleBnbCli.success
    retired = previous.TripleBnbCli.retired
    inputs = staticmethod(previous.TripleBnbCli.inputs)
    begin = previous.TripleBnbCli.begin
    score = previous.TripleBnbCli.score
    wire = previous.TripleBnbCli.wire
    owned_reload = previous.TripleBnbCli.owned_reload

    def invoke(self, script='', flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, '--max-search-leaves', '14',
            '--max-node-site-work', str(old.WORK), '--tile-sites', '4', *flags],
            input=script, text=True, capture_output=True, timeout=45)

    @staticmethod
    def command(name='winner', b=None, c=None, kind='rs_part_bank_global_bnb'):
        return f'{kind}({name},bank,{b or literal.SELECTORS[1]},{c or literal.SELECTORS[2]});'

    def scenario(self, root, trees, actions, observations, mode, storage, values):
        paths = self.inputs(root, observations, trees)
        pool = (trees[0],)
        for index, secondary in actions:
            pool = literal.stage(pool, trees[index], secondary, mode)
        declared = literal.domain(pool, mode)
        expected = global_oracle.prediction(declared, observations)
        self.assertEqual(expected['values'], values)
        outputs = {name: root / (name + '.pb') for name in ('off', 'local', 'winner')}
        script = self.begin(paths, mode, actions)
        for name, kind in (('off', 'rs_part_bank_joint'), ('local', 'rs_part_bank_bnb'),
                           ('winner', 'rs_part_bank_global_bnb')):
            script += self.command(name, kind=kind)
        script += 'rs_part_bank_stats(bank);objects;rs_part_bank_retire(bank);objects;'
        for name, path in outputs.items():
            script += f'rs_score({name});rs_checkpoint({name},"{path}");rs_drop({name});'
        actual = self.invoke(script + 'objects;', ('--storage', storage))
        self.retired(actual)
        literal.fields(self, self.row(actual, 'rs_part_bank_joint off '), declared, observations, mode)
        local_oracle.fields(self, self.row(actual, 'rs_part_bank_bnb local '), declared, observations, mode)
        row = self.row(actual, 'rs_part_bank_global_bnb winner ')
        global_oracle.fields(self, row, declared, observations, mode)
        for name, path in outputs.items():
            self.score(actual, name, expected)
            self.owned_reload(path, observations, expected, storage)
        self.assertEqual(outputs['off'].read_bytes(), outputs['local'].read_bytes())
        self.assertEqual(outputs['off'].read_bytes(), outputs['winner'].read_bytes())
        return expected, row

    def test_D8_D12_fresh_currentD_and_original_order(self):
        for mode in ('strict', 'partitioned'):
            for storage in ('chain', 'cdra'):
                for twelve in (False, True):
                    factory = lambda a=0, b=0, c=0, donor=False: literal.display(a, b, c, donor=donor, partitioned=mode == 'partitioned')
                    trees = (factory(), factory(0, 0, 1, True), factory(1, 1, 0, True), factory(0, 2, 0, True))
                    actions = [(1, 0), (1, 2)]
                    if twelve and storage == 'cdra': actions.append((3, 1))
                    actions.append((2, 0))
                    if twelve and storage == 'chain': actions.append((3, 1))
                    actions.append((1, 2))
                    values = (((21, 3), (20, 2)) * 3 + ((21, 3), (20, 2), (18, 3), (17, 2), (18, 3), (17, 2))
                              if twelve else ((21, 3), (20, 2)) * 3 + ((18, 3), (17, 2)))
                    with tempfile.TemporaryDirectory(prefix='ogi-global-currentD-') as temporary:
                        expected, row = self.scenario(Path(temporary), trees, actions, literal.observations(), mode, storage, values)
                        self.assertEqual(expected['value'], (17, 2))
                        self.assertEqual(tuple(expected['values'][at][0] for at in expected['strict_gains']), (20, 18, 17))
                        self.assertEqual(row['incumbents_verified'], '3')

    def test_ties_reverse_and_unscored_singleton_C0(self):
        cases = (
            ('strict', 'chain', (literal.display(), literal.display(0, 0, 1, donor=True), literal.display(1, 1, 0, donor=True)),
             ((1, 2), (2, 0)), literal.observations(True), ((2, 1),) * 4 + ((2, 0),) * 4),
            ('strict', 'cdra', (literal.display(1, 1, 1), literal.display(1, 1, 0, donor=True), literal.display(0, 0, 1, donor=True)),
             ((1, 2), (2, 0)), literal.observations(), ((17, 2), (18, 3)) + ((20, 2), (21, 3)) * 3),
            ('partitioned', 'cdra', (literal.display(), literal.display(1, 1, 0, donor=True, partitioned=True)),
             ((1, 0),), literal.observations(), ((21, 3), (21, 3), (21, 3), (18, 3))),
            ('partitioned', 'chain', (literal.display(), literal.display(0, 0, 1, donor=True, partitioned=True)),
             ((1, 2),), literal.observations(), ((21, 3), (20, 2))),
        )
        for mode, storage, trees, actions, observations, values in cases:
            with tempfile.TemporaryDirectory(prefix='ogi-global-edges-') as temporary:
                expected, row = self.scenario(Path(temporary), trees, actions, observations, mode, storage, values)
                if len(values) == 4:
                    self.assertEqual(expected['selected'], 3)
                    self.assertEqual((row['c_derivations'], row['total'], row['ua']), ('1', '18', '3'))
                    self.assertIn(3, expected['scored'])
                elif len(values) == 2:
                    self.assertEqual((row['working_peak_bytes'], row['global_ab_materializations']), ('0', '0'))
                else:
                    self.assertEqual(expected['selected'], 0)

    def test_surface_caps_and_fresh_recovery(self):
        with tempfile.TemporaryDirectory(prefix='ogi-global-censors-') as temporary:
            root = Path(temporary)
            observations = literal.observations()
            trees = (literal.display(), literal.display(0, 0, 1, donor=True), literal.display(1, 1, 0, donor=True))
            paths = self.inputs(root, observations, trees)
            setup = self.begin(paths, 'strict', ((1, 2), (2, 0)))
            forbidden = root / 'forbidden.pb'
            commands = (self.command(b=literal.SELECTORS[0]), self.command(c=literal.SELECTORS[1]),
                        self.command(c='clade("absent_complete",4)'), self.command(c='4'))
            probes = [(command, (), 'invalid_' + str(index)) for index, command in enumerate(commands)]
            probes += [(self.command(), (flag, '1'), flag + '_actual_setup_or_query_stage')
                       for flag in ('--working-bytes', '--score-bytes', '--output-bytes')]
            for command, flags, label in probes:
                actual = self.invoke(setup + command + f'rs_checkpoint(winner,"{forbidden}");', flags)
                self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
                self.assertTrue(actual.stderr)
                self.assertEqual(self.rows(actual, 'rs_part_bank_global_bnb winner '), [])
                self.assertFalse(forbidden.exists())
                self.assertEqual(list(root.glob(forbidden.name + '.tmp.*')), [])
                for word in ('ownership imbalance', 'AddressSanitizer', 'runtime error:'):
                    self.assertNotIn(word, actual.stderr)
                CENSOR_STAGES.append(dict(case=label, bank_prepared=bool(self.rows(actual, 'rs_part_bank_begin bank ')),
                                          global_published=False))
            actual = self.invoke(setup + self.command() + 'rs_part_bank_retire(bank);rs_score(winner);rs_drop(winner);objects;')
            self.retired(actual)
            declared = literal.domain(trees, 'strict')
            expected = global_oracle.fields(self, self.row(actual, 'rs_part_bank_global_bnb winner '), declared, observations, 'strict')
            self.score(actual, 'winner', expected)


def main():
    global OPTIONS
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    OPTIONS, arguments = parser.parse_known_args()
    if not OPTIONS.larch3.is_file(): parser.error('--larch3 must identify an executable')
    successful = False
    try:
        result = unittest.main(argv=[sys.argv[0], *arguments], exit=False).result
        successful = result.wasSuccessful()
        return 0 if successful else 1
    finally:
        print(json.dumps(dict(case='global-triple-bank-cli', cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS, call_matrix=CALL_MATRIX,
            observed_censor_stages=CENSOR_STAGES), sort_keys=True))
        if successful and CLI_CALLS != EXPECTED_CLI_CALLS:
            raise AssertionError(f'actual CLI calls {CLI_CALLS} != reviewed {EXPECTED_CLI_CALLS}')

if __name__ == '__main__': sys.exit(main())
