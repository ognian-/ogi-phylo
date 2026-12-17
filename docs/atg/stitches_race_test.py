"""Small physical, purchase, ordering and outcome invariants for the job-four test."""

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import numpy as np
from alternatives_race_test import observation
from frontier_actions import write
from stitches_race_expand import LEASE, emit, opportunities, proof_bound
from stitches_race_gate import quote, select
from stitches_race_grade import CAP, gain, interval
from stitches_race_model import ARMS, BASE, METHODS, choices, prepare, quotes
from stitches_race_trace import compare, signal

M = 1000000


def example(parent, price, strict, dynamic, regular, shuffle):
    return {
        "parent": parent,
        "hold": price,
        "strict": strict,
        "static8": price,
        "dynamic8": dynamic,
        "quarter8": regular,
        "placebo8": shuffle,
        "residual8": 4 * regular - 3 * dynamic,
    }


class Decisions(unittest.TestCase):
    def test_strict_vs_dynamic(self):
        pair = [example("x", 1, 0, 1, -1, 2), example("y", -1, 1, -1, 2, 1)]
        votes = choices("f", pair)
        self.assertEqual(set(votes), set(METHODS))
        self.assertEqual(
            [
                votes[k]
                for k in (
                    "fixed",
                    "forced2",
                    "dynamic",
                    "strict",
                    "spectral",
                    "shuffle",
                )
            ],
            ["x", "y", "x", "y", "y", "x"],
        )
        self.assertEqual(votes, choices("f", pair))

    def test_residual_cannot_overrule_consensus(self):
        pair = [example("x", 1, 1, 1, -1, -1), example("y", -1, -1, -1, 2, 2)]
        votes = choices("f", pair)
        self.assertEqual(
            (votes["spectral"], votes["shuffle"], votes["quarter"]), ("x", "x", "y")
        )

    def test_tie_order(self):
        q = example("first", 0, 0, 0, 0, 0)
        votes = choices("f", [q, {**q, "parent": "second"}])
        self.assertTrue(
            all(
                v == "first" for k, v in votes.items() if k not in ("random", "forced2")
            )
        )
        with self.assertRaises(ValueError):
            choices("f", [q, q])

    def test_trigger_fallback(self):
        rows = {a: {**observation(i), "complete": 1} for i, a in enumerate(ARMS)}
        _, bids, plans = prepare("x", rows, True, None, None, {}, 1, 1)
        self.assertFalse(bids)
        self.assertEqual([q["method"] for q in plans], list(BASE))
        self.assertTrue(all(q["continuation"] == ",".join(ARMS) for q in plans))

    def test_partial(self):
        rows = {ARMS[0]: {**observation(0), "complete": 0}}
        _, _, plans = prepare("x", rows, False, None, None, {}, 1, 1)
        self.assertTrue(all(not q["continuation"] for q in plans))

    def test_old_linear_without_veto(self):
        first, x, y = ARMS
        bids = [
            {"parent": a, "leader": first, "linear": v, "strict": 1, "eligible": 1}
            for a, v in ((x, -2), (y, -1))
        ]
        with patch("stitches_race_model.forecast", return_value=([], bids, [])):
            _, _, out = prepare("x", {}, False, None, None, dict.fromkeys(ARMS), 1, 1)
        self.assertEqual([q["parent"] for q in out], ["", "", y, f"{y},{x}"])

    def test_signed_observation_and_shrinkage(self):
        def physical(price, feature):
            return {
                "score": price,
                "keys": {1: feature},
                "blocks": np.array([price, 0]),
                "groups": {1},
            }

        old = {a: physical(30, 0) for a in ARMS}
        current = {a: physical(25 + i, 3 * i) for i, a in enumerate(ARMS)}
        pred = {
            k: np.full((2, 3), v)
            for k, v in (("linear", 1), ("residual", 5), ("shuffle", -3))
        }
        with patch("stitches_race_model.evaluate", return_value=pred):
            rows = list(
                quotes(dict.fromkeys(("static", "dynamic")), "x", ARMS, old, current)
            )
        self.assertEqual([r["strict"] for r in rows], [2, 4])
        self.assertEqual(
            (rows[0]["dynamic8"], rows[0]["quarter8"], rows[0]["placebo8"]), (0, 1, -1)
        )


class Price(unittest.TestCase):
    def test_safety_threshold(self):
        q = {
            "left": 20 * M,
            "median_work": 20 * M,
            "high_work": 21 * M,
            "private": 0,
            "benefit": 1,
            "pred_linear": -1,
            "pred_residual": 1,
            "pred_placebo": 0,
        }
        self.assertEqual(
            select(q),
            {
                "median": True,
                "high": False,
                "either": True,
                "both": False,
                "linear": False,
                "residual": True,
                "placebo": False,
            },
        )
        q["left"] -= 1
        self.assertFalse(any(select(q).values()))

    def test_low_remaining_budget(self):
        q = {
            "left": 12 * M - 1,
            "median_work": 0,
            "high_work": 0,
            "private": 1,
            "benefit": 1,
            "pred_linear": 1,
            "pred_residual": 1,
            "pred_placebo": 1,
        }
        self.assertFalse(any(select(q).values()))

    def test_nearest_twelve(self):
        rows = np.array(
            [[0, 20 * M, 10, 8 * M, 1, i] for i in range(12)]
            + [[1, 20 * M, 10, 8 * M, 1, 1000]]
        )
        self.assertEqual(quote(rows, observation(0)).tolist(), [5, 9])

    def test_extra_tail_and_recheck(self):
        args = [14, 12, 10, 0, 4, 0.2, 0.1]
        self.assertFalse(any(opportunities(*args, 26 * M - 1, 10 * M).values()))
        v = opportunities(*args, 26 * M, 10 * M)
        self.assertTrue(v["all"] and v["strict"] and not v["price"])

    def test_common_gain(self):
        before = {"score": 12, "lower": 8, "jobs": 10, "used": 100}
        after = {"score": 10, "lower": 9, "jobs": 8, "used": 120}
        route = [
            {"step": "step2", "arm": "c", "score": 10, "work": 30, "jobs": 2},
            {"step": "step2", "arm": "a", "score": 13},
        ]
        result = gain("x", before, after, route, "c")
        self.assertEqual(
            (result["loss"], result["gain"], result["net"], result["displaced"]),
            (1, 3, 2, 4),
        )


class Evidence(unittest.TestCase):
    def test_owner_identity(self):
        with tempfile.TemporaryDirectory() as root:
            a, b = Path(root) / "a", Path(root) / "b"
            a.write_bytes(b"same")
            b.write_bytes(b"same")
            call = {
                "owner": "original",
                "arm": "case",
                "step": "terminal",
                "limit": LEASE,
                "sequence": "3000000/1000000",
            }
            write(Path(root) / "request.json", call)
            row = {**call, "folder": root, "source": a, "score": 15, "case": "x"}
            winner = {
                "arm": "case",
                "commit": "original",
                "witness": b,
                "score": 15,
                "case": "x",
            }
            proof_bound(row, winner)
            with self.assertRaises(ValueError):
                proof_bound(row, {**winner, "commit": "alternate"})
            b.write_bytes(b"other")
            with self.assertRaises(ValueError):
                proof_bound(row, winner)

    def test_two_terminals_distinct_owners(self):
        record = {
            "score": 18,
            "lower": 12,
            "proof": "old",
            "witness": "a",
            "work": M,
            "jobs": 1,
            "producer_work": 0,
            "verify_work": 1,
        }
        new = {**record, "score": 16, "witness": "b"}
        stronger = {**record, "proof": "new", "lower": 14, "jobs": 0}
        with patch("stitches_race_expand.proof_bound"):
            result, paid = emit(
                [record, new], CAP - LEASE - 2 * M, [(stronger, record), (new, new)]
            )
        self.assertEqual(len(paid), 3)
        self.assertEqual(
            (result["lower"], result["score"], result["proof"], result["witness"]),
            (14, 16, "new", "b"),
        )

    def test_paired(self):
        self.assertEqual(interval([-1] * 64)["lo"], -64)
        with self.assertRaises(ValueError):
            interval([0] * 63)

    def test_utility_mask(self):
        fields = dict.fromkeys(
            (
                "hold",
                "strict",
                "static",
                "dynamic",
                "residual",
                "quarter",
                "placebo",
                "spectral",
                "shuffle",
            ),
            1,
        )
        row = next(
            compare([{**fields, "horizon": 8, "disagree": 0, "gap": 1, "utility": 0}])
        )
        self.assertEqual((row["raw"], row["exposed"], row["regret"]), (1, 0, 0))

    def test_signal(self):
        point = {"dynamic8": 1, "quarter8": -1, "placebo8": 3}
        self.assertEqual(signal(point, "spectral", 8, 0), 1)
        self.assertEqual(signal(point, "spectral", 8, 1), -1)
        self.assertEqual(signal(point, "shuffle", 8, 1), 3)


if __name__ == "__main__":
    unittest.main()
