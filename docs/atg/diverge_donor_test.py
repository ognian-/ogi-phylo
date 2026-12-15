"""E4.1 independent set, ordering, transition and label-free coverage tests."""

import itertools
import json
import sys
import time
import unittest
from dataclasses import replace
from pathlib import Path

import diverge_donor as dd
import geo_panel
import numpy as np
import realize_trials as rt
from geo_stars_test import physical_fixture
from numpy.testing import assert_allclose


def fixture():
    row, x, prefix, offers = physical_fixture()

    def convert(t):
        genome = (1 << np.frombuffer(t.genome, np.int64)).astype(np.uint8).tobytes()
        return replace(t, genome=genome)

    return (
        row,
        x,
        list(map(convert, prefix)),
        {k: list(map(convert, v)) for k, v in offers.items()},
    )


def check(stats):
    for k, data in stats.items():
        assert data.shape == (66, len(dd.NAMES[k]))
        assert data.dtype == float and np.isfinite(data).all()
        assert 1 <= data.shape[1] <= 24 and len(set(dd.NAMES[k])) == data.shape[1]
    now, after = [
        dict(zip(dd.NAMES[k], stats[k].T, strict=True)) for k in ("current", "probe")
    ]
    for d in (now, after):
        for name in ("price_change", "root_disjoint"):
            assert np.all(d[name] <= d["disjoint"] + 1e-12)
        for name in ("race", "sticky_race", "independent"):
            assert np.all(
                (d["disjoint"] <= d[name] + 1e-12) & (d[name] <= d["possible"] + 1e-12)
            )
        assert np.all(d["regret"] >= d["point_gap"] - 1e-12)
        assert np.all(d["rf_mean"] >= d["rf_signal"] - 1e-12)
        assert_allclose(d["tied_race"] + d["price_change"], d["race"], atol=1e-12)
    assert_allclose(
        after["race"], now["race"] + after["split"] - after["merge"], atol=1e-12
    )
    assert_allclose(
        after["race"], (after["graft_race"] + after["free_race"]) / 2, atol=1e-12
    )
    assert_allclose(
        after["split"], after["conditional_split"] * (1 - now["race"]), atol=1e-12
    )


class Tests(unittest.TestCase):
    def test_support(self):
        row, x, prefix, offers = fixture()
        bank = dd.Messages(x)
        np.testing.assert_array_equal(bank.cost, rt.f.scores(x))
        legal, held, keep, probes = dd.panel(row, prefix, offers, bank)
        retained = set(dd.WORDS[keep])
        self.assertEqual(len(retained), legal.shape[-1])
        self.assertEqual(len(probes), 50)
        names = rt.f.names(x)
        for r in (0, 1):
            rights = [
                names[k][1] for k in row["stages"][-1]["contacts"] if names[k][0] == r
            ]
            combos = list(itertools.combinations(rights, 2))
            expected = {prefix[r].bits ^ (1 << i) ^ (1 << j) for i, j in combos}
            for graft in (False, True):
                actual = [
                    (b, g, p) for s, b, g, m, p in probes if s == r and m == graft
                ]
                self.assertEqual({q[0] for q in actual}, expected)
                for b, g, p in actual:
                    self.assertAlmostEqual(p, 0.25 / len(combos))
                    if graft:
                        self.assertEqual(g, prefix[r].genome)
                    else:
                        _, _, top, total = rt.assignment(x, r, b)
                        self.assertEqual(total, bank.cost[r, b])
                        self.assertEqual(g, (1 << top).astype(np.uint8).tobytes())

        def tree(t):
            return t.r, t.bits, t.genome, t.cost

        def exact(trees):
            return {256 * r + b for r, b in rt.support(trees)[0]}

        for k, action in enumerate(dd.ALL):
            for t, stage in enumerate(row["stages"]):
                context = [tree(prefix[i]) for i in stage["input"]] + list(
                    map(tree, offers[action])
                )
                self.assertEqual(exact(context), set(dd.WORDS[keep][legal[t, k]]))
                incumbent = set(dd.WORDS[keep][held[t, k]])
                cost = bank.cost.ravel()
                price = min(cost[i] for i in exact(context))
                for n in range(1, len(context) + 1):
                    earliest = {w for w in exact(context[:n]) if cost[w] == price}
                    if earliest:
                        self.assertEqual(incumbent, earliest)
                        break
            for t, (r, b, g, _, _) in enumerate(probes, start=3):
                self.assertEqual(
                    exact([*context, (r, b, g, 0)]), set(dd.WORDS[keep][legal[t, k]])
                )

    def test_swap(self):
        row, x, prefix, offers = fixture()
        baseline = dd.features(row, x, prefix, offers)
        check(baseline)
        idx = np.r_[np.arange(10, -1, -1), 11]
        by = {a: offers[dd.ALL[i]] for a, i in zip(dd.ALL, idx, strict=True)}
        order = {
            (i, j): k for k, (i, j) in enumerate(zip(dd.LEFT, dd.RIGHT, strict=True))
        }
        p = [order[tuple(sorted((idx[i], idx[j])))] for i, j in order]
        row = {
            "case": object(),
            "future": object(),
            "stages": [{"input": s["input"]} for s in row["stages"]],
        }
        alt = dd.features(row, x, prefix, by)
        for key in baseline:
            assert_allclose(alt[key], baseline[key][p], atol=1e-12)

    def test_transition(self):
        rng = np.random.default_rng(515744)
        old, new = rng.random((2, 12, 12, 5)) < 0.4
        for array in (old, new):
            array[:, :, 0] |= ~array.any(-1)
        split, merge = dd.transition(old, new)
        orders = np.array(list(itertools.permutations(range(5))))

        def agree(arr):
            earliest = arr[:, :, orders].argmax(-1)
            return earliest[:, dd.LEFT] == earliest[:, dd.RIGHT]

        before, after = agree(old), agree(new)
        assert_allclose(split, (before & ~after).mean(-1), atol=1e-12)
        assert_allclose(merge, (after & ~before).mean(-1), atol=1e-12)


def coverage(root):
    import flow_panel

    records = flow_panel.records(root)
    tables = []
    start = time.process_time()
    for rec in records:
        args = geo_panel.decode(rec)
        stats = dd.features(*args)
        check(stats)
        q = {c["id"]: c["physical"]["after"] for c in args[0]["candidates"]}
        prices = np.array([q[a] for a in dd.ALL])
        np.testing.assert_array_equal(
            stats["current"][:, dd.NAMES["current"].index("point_gap")],
            np.abs(prices[dd.LEFT] - prices[dd.RIGHT]),
        )
        tables.append(stats)
    print(f"{time.process_time() - start:.3f} CPU seconds", file=sys.stderr)
    now, later = [
        dict(zip(dd.NAMES[k], np.vstack([t[k] for t in tables]).T, strict=True))
        for k in ("current", "probe")
    ]
    result = {"prefixes": len(records), "probes_each": 50, "actions_each": len(dd.ALL)}
    for label, mask in {
        "all": np.ones_like(now["race"], bool),
        "equal_price": now["point_gap"] == 0,
        "equal_winner_sets": now["race"] == 0,
        "same_unique_winner": now["possible"] == 0,
        "disjoint_winners": now["disjoint"] == 1,
    }.items():
        result[label] = {
            "pairs": int(mask.sum()),
            "positive_race": int((later["race"][mask] > 1e-12).sum()),
            "forced": int((later["disjoint"][mask] > 1 - 1e-12).sum()),
            "mean": {k: round(float(v[mask].mean()), 9) for k, v in later.items()},
        }
    print(json.dumps(result, sort_keys=True, indent=2))


def gate(root):
    """Check the one-product update and gate by an independent enumeration."""
    from collections import Counter

    import flow_panel

    totals = {mode: Counter() for mode in ("free", "graft")}
    for rec in flow_panel.records(root):
        row, x, prefix, offers = geo_panel.decode(rec)
        bank = dd.Messages(x)
        legal, _, keep, probes = dd.panel(row, prefix, offers, bank)
        costs = bank.cost.ravel()
        words = dd.WORDS[keep]
        reach = np.where(legal, costs[keep], np.inf)
        prices = reach.min(-1)
        full = reach == prices[..., None]
        old = [frozenset(words[f]) for f in full[2]]
        by = [[*prefix, *offers[a]] for a in dd.ALL]
        for t, (r, b, g, graft, _) in enumerate(probes, start=3):
            meter = totals["graft" if graft else "free"]
            added = []
            winners = []
            for a, menu in enumerate(by):
                affected = [(r, p.bits, g, 0) for p in menu if p.key == (r, g)]
                one_key = rt.support([*affected, (r, b, g, 0)])[0]
                delta = frozenset(256 * z + u for z, u in one_key)
                reduced = old[a] | delta
                low = min(costs[v] for v in reduced)
                best = frozenset(v for v in reduced if costs[v] == low)
                assert best == frozenset(words[full[t, a]])
                meter["updates"] += 1
                added.append(delta)
                winners.append(best)
            for i, j in itertools.combinations(range(12), 2):
                meter["comparisons"] += 1
                if old[i] != old[j]:
                    continue
                meter["equal_sets"] += 1
                same = added[i] == added[j]
                behind = min(costs[v] for v in added[i] | added[j]) > prices[2, i]
                if same:
                    meter["equal_product"] += 1
                elif behind:
                    meter["behind"] += 1
                else:
                    meter["unresolved"] += 1
                if same or behind:
                    assert winners[i] == winners[j]
                if winners[i] != winners[j]:
                    meter["different_sets"] += 1
                if not winners[i] & winners[j]:
                    meter["disjoint_sets"] += 1
    print(json.dumps(totals, sort_keys=True, indent=2))


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--gate":
        gate(Path(sys.argv[2]))
    elif len(sys.argv) == 2 and Path(sys.argv[1]).is_dir():
        coverage(Path(sys.argv[1]))
    else:
        unittest.main()
