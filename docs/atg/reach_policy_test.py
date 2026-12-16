"""Small adversarial controls for ownership, limits and exact rooted language counting."""

import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np

from reach_policy_language import grammar, language
from reach_policy_limits import allowance, intake_target, partition, transfer
from reach_policy_run import command
from reach_policy_sites import sankoff


def example(mode):
    # Two partitions on each side of the root. Parent aliases can admit only
    # matched pairs or can independently choose alternatives on both sides.
    names = {i: bytes([65 + i]) for i in range(6)}
    edges = []

    def add(parent, *children):
        names[parent] = b""
        for slot, kids in enumerate(children):
            for child in kids:
                edges.append((parent, slot, child, []))

    add(6, [0], [1])
    add(7, [1], [2])
    add(8, [6], [2])
    add(9, [0], [7])
    add(10, [3], [4])
    add(11, [4], [5])
    add(12, [10], [5])
    add(13, [3], [11])
    if mode == "full":
        add(14, [8, 9], [12, 13])
        add(18, [14])
    else:
        add(14, [8], [12])
        add(15, [9], [13])
        if mode == "duplicate":
            add(16, [8], [12])
            add(18, [14, 15, 16])
        else:
            add(18, [14, 15])
    return SimpleNamespace(names=names, edges=edges)


class PolicyTest(unittest.TestCase):
    def test_partition(self):
        p = partition(512000000)
        self.assertEqual(p["producer"], 336666669)
        self.assertEqual(sum(p.values()) + 10000000, 512000000)

    def test_grants(self):
        self.assertEqual(allowance(401, "regional"), 200)
        self.assertEqual(allowance(401, "exchange"), 401)
        self.assertEqual(allowance(60_000_000_001, "exchange"), 60_000_000_000)
        self.assertEqual(allowance(120_000_000, "paid", 3, True), 120_000_000)
        self.assertEqual(allowance(120_000_000, "paths"), 5_000_000)

    def test_transfer(self):
        limits = {"intake": 60, "producer": 121}
        used = {"intake": 30, "producer": 20}
        self.assertEqual(intake_target(limits, used, 50, 5), 110)
        self.assertEqual(intake_target(limits, used, 2, 5), 42)
        event = {"last_intake": 2, "producer_limit": 139, "intake_reserve": 42}
        self.assertEqual(transfer(limits, event, used, 2, 5)["producer"], 139)
        with self.assertRaises(ValueError):
            transfer(limits, {**event, "intake_reserve": 43}, used, 2, 5)
        with self.assertRaises(ValueError):
            transfer(
                limits,
                {**event, "intake_reserve": 43, "producer_limit": 138},
                used,
                2,
                5,
            )

    def test_command(self):
        row = {"source": "input", "scope": "historical", "snapshot": ""}
        base = command(Path("/opt"), Path("/tmp"), row, "base", "main")
        self.assertEqual(
            command(Path("/opt"), Path("/tmp"), row, "release", "main"),
            [*base, "--online-release"],
        )
        self.assertEqual(
            command(Path("/opt"), Path("/tmp"), row, "regions", "main"),
            [*base, "--online-regions"],
        )

    def test_alias_correlations(self):
        owners = [grammar(example(x)) for x in ("paired", "duplicate", "full")]
        self.assertEqual([x.paths for x in owners], [2, 3, 4])
        support, _ = language(owners)
        self.assertEqual(support, {frozenset((0, 1, 2)): 2, frozenset((2,)): 2})
        with self.assertRaises(ValueError):
            language(owners, cap=1)

    def test_sankoff_changes(self):
        # Left wants AB grouped together. Right wants EF. Only the full
        # grammar can realize both requirements on the same site.
        ref = np.array([1, 1], dtype=np.uint8)
        tips = {
            bytes([65 + i]): np.array(
                [2 if i in (0, 1, 4, 5) else 1, 1], dtype=np.uint8
            )
            for i in range(6)
        }
        self.assertEqual(list(sankoff(example("paired"), ref, tips)), [3, 0])
        self.assertEqual(list(sankoff(example("full"), ref, tips)), [2, 0])


if __name__ == "__main__":
    unittest.main()
