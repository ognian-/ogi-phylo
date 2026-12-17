"""Small tests of eligibility, independent publication cuts and alias repair."""

import unittest

from cursors_rights import trigger
from cursors_rights_bridge import replacements, select, target_edges
from cursors_rights_grade import History, route
from cursors_rights_relax import collapse
from preserve_signal_quotient import language


def tree(letter, left, right):
    u = letter, (7, 56)
    edges = {(None, 63, u)}
    for mask, alone in [(7, left), (56, right)]:
        other = mask - alone
        pair = tuple(1 << j for j in range(6) if other >> j & 1)
        v = letter, (alone, other)
        cherry = letter, pair
        edges.update([(u, mask, v), (v, alone, alone), (v, other, cherry)])
        for k in pair:
            edges.add((cherry, k, k))
    return frozenset(edges)


class CursorTests(unittest.TestCase):
    def test_strict_filter_keeps_tied_incumbent(self):
        a = {"start": 7, "case": "x", "best": 7}
        b = {**a, "best": 6}
        self.assertTrue(trigger(a, b))
        self.assertFalse(trigger(b, b))
        with self.assertRaises(ValueError):
            trigger(b, a)

    def test_paired_choices_use_only_first_pair(self):
        arms = {"solo_a": {"job2": 13, "job8": 99}, "solo_b": {"job2": 13, "job8": 1}}
        self.assertEqual(route("race", arms), ["solo_a", "solo_b", "solo_a", "solo_a"])
        arms["solo_b"]["job2"] = 12
        self.assertEqual(route("race", arms)[2:], ["solo_b", "solo_b"])
        self.assertEqual(route("independent", arms), ["solo_a", "solo_b"] * 2)

    def test_paused_branch_only_pays_for_new_work(self):
        a = [
            {"paid": 3, "jobs": 0, "point": "boot", "score": 10, "floor": 0},
            {"paid": 11, "jobs": 2, "point": "s1", "score": 9, "floor": 0},
            {"paid": 15, "jobs": 2, "point": "proof-001", "score": 9, "floor": 7},
            {"paid": 24, "jobs": 4, "point": "s2", "score": 9, "floor": 7},
        ]
        b = [
            {"paid": 4, "jobs": 0, "point": "boot", "score": 12, "floor": 0},
            {"paid": 10, "jobs": 2, "point": "s1", "score": 8, "floor": 0},
        ]
        h = History()
        h.append("a", a, 2, 0)
        h.append("b", b, 2, 2)
        h.append("a", a, 4, 4)
        self.assertEqual((h.paid, h.score, h.floor), (34, 8, 7))
        self.assertEqual(h.events[-1]["jobs"], 6)
        self.assertEqual(h.best, "b/run/s1/witness.pb")
        self.assertEqual(h.proof, "a/run/proof-001/proof.txt")

    def test_one_missing_edge_opens_a_crossover(self):
        a = tree(b"A", 1, 8)
        b = tree(b"B", 2, 16)
        source = a | b
        before = language(source)
        after = language(collapse(source))
        self.assertEqual((len(before), len(after)), (2, 4))
        for t in after - before:
            absent = target_edges(source, t) - source
            self.assertEqual(len(absent), 1)
            candidates = [
                (donor, r)
                for donor in (a, b)
                for _, _, r in replacements(donor, list(absent), source)
            ]
            self.assertTrue(candidates)
            for original, relabel in candidates:
                self.assertEqual(language(original), language(relabel))
                self.assertIn(t, language(source | relabel))
                self.assertLessEqual(language(source | relabel), after)
        for t in before:
            self.assertFalse(target_edges(source, t) - source)

    def test_minimum_cover_takes_joint_labels(self):
        score, pick = select((0, 1), [(1, 1, 1), (2, 1, 1), (3, 2, 5), (3, 2, 4)])
        self.assertEqual(pick, (3,))
        self.assertEqual(score, (1, 2, 4))
        with self.assertRaises(ValueError):
            select((0, 1), [(1, 1, 1)])


if __name__ == "__main__":
    unittest.main()
