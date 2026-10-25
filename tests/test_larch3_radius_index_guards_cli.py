#!/usr/bin/env python3
"""Real CLI selection/default and invalid-policy-before-script-open guards."""
import argparse
from pathlib import Path
import subprocess
import unittest
from test_larch3_extract_cli import LIMITS

class RadiusIndexCliGuards(unittest.TestCase):
    processes = 0
    def invoke(self, flags):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input='',
                              text=True, capture_output=True, timeout=30)
    def test_default_and_both_explicit_modes(self):
        for mode in ((), ('--spr-scoring', 'full'), ('--spr-scoring', 'index')):
            with self.subTest(mode=mode):
                result = self.invoke([*mode, '--script', '-', '--script-mode', 'submission'])
                self.assertEqual((result.returncode, result.stdout, result.stderr), (0, '', ''))
    def test_invalid_modes_reject_before_opening_input(self):
        for value in ('bad', '', '0', None):
            flags = ['--script', '/nonexistent/ogi-radius-index-guard.pb', '--spr-scoring']
            if value is not None:
                flags.append(value)
            with self.subTest(value=value):
                result = self.invoke(flags)
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stdout, '')
                self.assertIn('--spr-scoring', result.stderr)
                self.assertNotIn('/nonexistent/ogi-radius-index-guard.pb', result.stderr)
    @classmethod
    def tearDownClass(cls):
        print(f'radius_index_guards_cli actual_subprocesses={cls.processes}')

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', required=True, type=Path)
    OPTIONS, rest = parser.parse_known_args()
    unittest.main(argv=[__file__, *rest])
