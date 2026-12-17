"""Small regressions for simultaneous pricing and admissible menu merges."""

import itertools
import subprocess
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

import numpy as np
from alternatives_growth import drop, duos
from alternatives_growth_cross import cube
from alternatives_growth_merge import collect


class Checks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.so = Path(temp.name) / "duos.so"
        subprocess.run(
            [
                "g++",
                "-std=c++20",
                "-fPIC",
                "-shared",
                Path(__file__).with_name("alternatives_growth.cpp"),
                "-o",
                cls.so,
            ],
            check=True,
        )

    def test_interaction_does_not_move_one_site_at_a_time(self):
        # A checkerboard in a constant cell gains three vertices jointly,
        # versus a gain of one from each singleton.
        raw = np.array([[0, 0, 0, 0], [0, 0, 1, 1], [0, 1, 0, 1], [0, 0, 1, 1]])
        got = duos(self.so, raw, [(0,)], range(4), [0, 1, 1, 1], 3, 7, 0)
        self.assertEqual(list(got[0, :, 2]), [4, 4, 2])

    def test_joint_cell_count(self):
        rng = np.random.default_rng(42)
        for tips in [4, 65, 191, 298, 512]:
            raw = rng.integers(0, 4, (10, tips), dtype=np.uint8)
            raw[0] = 0
            cores = [(), (0,), (1, 3), (0, 1, 2, 3)]
            cost = rng.random(10)
            got = duos(self.so, raw, cores, range(10), cost, 50, 73, 0)
            for core, prices in zip(cores, got, strict=True):
                expected = {}
                for i, j in itertools.combinations(
                    sorted(set(range(10)) - set(core)), 2
                ):
                    cells = len(set(zip(*raw[list(core) + [i, j]], strict=True)))
                    expected[i, j] = cells
                pairs = {(i, j): d for i, j, d in prices if d >= 0}
                self.assertEqual(pairs, expected)
                scores = [d - cost[i] - cost[j] for i, j, d in prices if d >= 0]
                self.assertEqual(scores, sorted(scores, reverse=True))

    def test_input_guards(self):
        raw = np.array([[0, 1, 0], [1, 1, 0], [1, 0, 1]])
        for core, ids in [((0, 0), [0, 1]), ((), [1, 2, 2]), ((3,), [0, 1])]:
            with self.assertRaises(ValueError):
                duos(self.so, raw, [core], ids, [0, 0, 0], 4, 5, 0)

    def test_nomination_rejects_bad_shapes(self):
        for raw, core in [
            (np.array([[256, 0, 1], [0, 1, 1]]), ()),
            (np.zeros((33, 8), dtype=int), tuple(range(31))),
        ]:
            with self.assertRaises(ValueError):
                duos(self.so, raw, [core], [0, 1], np.zeros(len(raw)), 1, 7, 0)

    def test_width(self):
        rows = [tuple(range(32)), tuple(range(3))]
        for core in drop(rows, 10, np.random.default_rng(4)):
            self.assertLessEqual(len(core), 30)
        self.assertEqual(
            set(cube((0, 1, 2), (0, 1, 3))),
            {(0, 1), (0, 1, 2), (0, 1, 3), (0, 1, 2, 3)},
        )

    def test_merge_respects_paid_cuts(self):
        s = SimpleNamespace(
            bank=SimpleNamespace(sites=5),
            B=[3, 2],
            keys={0: (0, 1), 1: (2, 3)},
            cuts=[[0]],
        )
        with TemporaryDirectory() as d:
            f = Path(d) / "menu.json"
            f.write_text("[[[0,1],4],[[2,3],3],[[2,3],5],[[3,4],2]]")
            kept, pool = collect(s, [f])
            self.assertEqual(kept, {(2, 3): 5, (3, 4): 2})
            self.assertEqual(pool[0, 1], 4)
            for line in ["[[[1,0],1]]", "[[[0,5],1]]", "[[[0,1],2.2]]"]:
                f.write_text(line)
                with self.assertRaises(ValueError):
                    collect(s, [f])
