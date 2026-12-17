"""Small adversarial tests of horizon estimation, prefix binding and accounting."""

import json
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from unittest.mock import patch

import numpy as np
from horizons_value_fit import SCALE, Mark, decode, encode, history, quote
from horizons_value_grade import matched, point
from horizons_value_guard import conditions
from horizons_value_lock import cost_curve
from horizons_value_native import decision
from horizons_value_policy import METHODS, choose, native, select
from horizons_value_turns import components


def example():
    return Mark(
        "01000",
        83,
        10,
        (91, 85),
        (((2, 7, 0, 10, 1), (3, 4, 0, 12, 1)), ((4, 1, 1, 50, 0), (0, 1, 7, 7, 4))),
        (),
        "w",
        "s",
    )


class Horizon(unittest.TestCase):
    def test_modes(self):
        target = [[3, 1], [3, 1]]
        share, contrast = components(target, [[4, 2], [4, 0]])
        self.assertEqual(list(share), [1, 0])
        self.assertEqual(list(contrast), [0, 1])
        with self.assertRaises(ValueError):
            components(target, [[4, 2]])

    def test_guard(self):
        x = [0, 500000]
        self.assertTrue(conditions(x, x, x, x, x, False)["no_greedy_half"])
        self.assertFalse(conditions(x, x, x, x, x, True)["no_greedy_half"])
        self.assertFalse(conditions(x, x, x, x, x, False)["work_rate"])
        with self.assertRaises(ValueError):
            conditions([1000001], x, x, x, x, False)

    def test_features(self):
        m = example()
        self.assertEqual(m.inputs(0)[:12], (1, 0, 83, 8, 2, 0, 3, 2, 7, 0, 10, 1))
        self.assertEqual(m.inputs(1)[:12], (1, 1, 83, 2, 8, 3, 0, 4, 1, 1, 50, 0))
        self.assertEqual(replace(m, prices=(10**8, 100)).inputs(0)[3], SCALE)
        with self.assertRaises(ValueError):
            replace(m, probes=(m.probes[0], ())).inputs(0)

    def test_heads(self):
        m = np.zeros((4, 2, 27), np.int64)
        m[2, 0, 0] = 1_100_000
        m[2, 1, 0] = 1_234_567
        m[2, 0, 1] = -850_000
        h = decode(encode(m))
        self.assertEqual(
            quote(h, example().inputs(0), 6), (SCALE, 1_234_567, 1_234_567)
        )
        self.assertEqual(
            quote(h, example().inputs(1), 6), (250_000, 1_234_567, 308_641)
        )
        self.assertEqual(quote(h, example().inputs(0), 4), (0, 0, 0))
        with self.assertRaises(ValueError):
            decode(encode(h) + ",0")
        h[1, 0, 0] = 10**9 + 1
        with self.assertRaises(ValueError):
            encode(h)

    def test_stop(self):
        m = example()
        table = np.zeros((4, 2, 27), np.int64)
        table[:, :, 0] = SCALE
        data = [{"native": quote(table, m.inputs(k), 6)} for k in (0, 1)]
        proposed = native(m, 6, data)
        self.assertEqual((proposed["cursor"], proposed["stop"]), (1, 1))
        e = {**proposed, "searches": 5, "snapshot": "search-000004"}
        decision(e, m, table, 6, True)
        with self.assertRaises(ValueError):
            decision({**e, "age1": 2}, m, table, 6, True)
        e["stop"] = False
        decision(e, m, table, 6, False)
        self.assertEqual(choose((8, 8), (2, 2)), 0)
        incomplete = native(replace(m, probes=((), ())), 6, [])
        self.assertEqual((incomplete["stop"], incomplete["cursor"]), (0, 1))

    def test_paths(self):
        def row(i, stop=False):
            return {k: i for k in METHODS} | {"native_stop": stop, "rate_stop": stop}

        votes = {"01": row(0), "01000": row(1, True)}
        rules = select(votes, 3)
        self.assertEqual(rules["native_stop"], "01000")
        self.assertEqual(rules["native_fixed"], "01000000")
        self.assertEqual(rules["native_review"], "01000111")
        self.assertEqual(rules["tbr"], "tbr32")
        self.assertEqual(select({"01": row(1, True)}, 1)["native_stop"], "01")

    def test_work(self):
        a, b = [(7, 50, 32), (25, 40, 35), (30, 40, 38)], [(10, 45, 33), (28, 34, 36)]
        self.assertEqual(matched(a, b), (28, a[1], b[1]))
        self.assertEqual(
            point(
                [{"used": "10", "price": "32"}, {"used": "17", "price": "30"}], 10, 6
            ),
            32,
        )
        m = example()
        series = [
            m,
            replace(m, used=8_000_010, total=79),
            replace(m, used=16_000_011, total=78),
        ]
        self.assertEqual(cost_curve(series, 1, 3), {"8": 4, "16": 4, "24": 5, "40": 5})

    def test_history_does_not_read_suffix(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d) / "run"
            root.mkdir()
            events = []
            for i in range(2):
                directory = f"search-{i:06d}"
                events.extend(
                    [
                        {
                            "event": "commit",
                            "snapshot": directory,
                            "total": 30 - i,
                            "online_used": i,
                            "source_sha256": "s",
                            "witness_sha256": "w",
                        },
                        {
                            "event": "search",
                            "dir": directory,
                            "cursor": i,
                            "cursor_before": 32,
                            "cursor_after": 31,
                        },
                    ]
                )
            source = root / "LEDGER.jsonl"

            def write(events):
                source.write_text(
                    "".join(json.dumps(e) + chr(10) for e in events) + "corrupt future"
                )

            write(events)

            def transitions(folder):
                return [
                    {
                        "event": "cursor",
                        "index": int(folder.name[-1]),
                        "before": 32,
                        "after": 31,
                        "path": str(folder / "checked"),
                    },
                    {"event": "enrichment-job", "input_TOTAL": 32},
                ]

            with patch("horizons_value_fit.ledger", side_effect=transitions):
                self.assertEqual(history(d, "01")[-1].total, 29)
                events[3]["cursor"] = 0
                write(events)
                with self.assertRaises(ValueError):
                    history(d, "01")


if __name__ == "__main__":
    unittest.main()
