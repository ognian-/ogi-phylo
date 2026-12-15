"""Independent two-sheet and physical-menu checks for geo_stars."""

import unittest
from itertools import product
from types import SimpleNamespace

import directed_geometry as dg
import geo_stars as gs
import numpy as np
import realize_trials as rt
from numpy.testing import assert_allclose


def snapshot(names, matrix):
    return SimpleNamespace(
        names=tuple(names),
        index={n: i for i, n in enumerate(names)},
        f=SimpleNamespace(interaction=np.asarray(matrix)),
    )


def dense_oracle(system, stages, arcs):
    """Explicitly keep BOTH sheets. Project all length-two boundaries.

    Work on the full lifted graph. Apply the odd parity map only after both
    global and independent solves. This never uses the quotient Laplacian
    formula, signed port identification or compressed block assembly.
    """
    g = gs.fg.lift(stages, arcs)
    vertices = sorted(set(g.adj) | set(g.rev))
    active = {u for u in vertices if g.adj[u] and g.rev[u]}
    edges = {(u, v) for u in vertices for v in g.adj[u]}
    used = sorted(e for e in edges if active.intersection(e))
    assert len(used) == 2 * len(system.edges)
    dim = sum(1 for u in active for e in used if u in e)
    h = np.zeros((dim, dim))
    r = np.zeros((dim, len(used)))
    deck = np.zeros((len(used), len(system.edges)))
    for i, (x, y) in enumerate(used):
        j = system.edges.index((x[:2], y[:2]))
        deck[i, j] = (-1) ** x[2] / np.sqrt(2)
        assert system.signs[j] == (-1) ** (x[2] + y[2])
    start = 0
    for u in sorted(active):
        a = dg.projection(vertices, edges, u)
        ports = [(v, u) for v in vertices if (v, u) in edges] + [
            (u, v) for v in vertices if (u, v) in edges
        ]
        stop = start + len(ports)
        h[start:stop, start:stop] = a
        for i, e in enumerate(ports, start):
            r[i, used.index(e)] = 1 / np.sqrt(len(active.intersection(e)))
        start = stop
    assert start == dim
    assert_allclose(deck.T @ deck, np.eye(len(system.edges)), atol=1e-14)
    assert_allclose(r.T @ r, np.eye(len(used)), atol=1e-14)
    assert_allclose(h, h.T, atol=1e-14)
    c = r.T @ h @ r
    delta = (np.eye(dim) - r @ r.T) @ h @ r
    return h, r, c, delta, deck


def physical_fixture():
    """Generate a full prefix, grafted donors and a two-key split in memory."""
    case = "pilot-003"
    x = rt.data(case)
    costs = rt.f.scores(x)
    names = rt.f.names(x)
    stages = [rt.stage(x, costs, t) for t in range(3)]
    a, same, cross = rt.select(case, stages)

    def donor(r, bits, graft=None):
        _, _, top, total = rt.assignment(x, r, bits, graft)
        return r, bits, top, total

    def decoded(rows):
        return [gs.rg.Literal(r, b, top.tobytes(), (), c) for r, b, top, c in rows]

    prefix = []
    for i, (r, bits) in enumerate(rt.PREFIX):
        prefix.append(donor(r, bits, prefix[r][2] if i >= 2 else None))
    before = rt.closure(costs, prefix)[0]
    items, offers = [], {}

    def add(key, marks, pieces):
        out = []
        for targets in pieces:
            r = names[targets[0]][0]
            bits = rt.PREFIX[r][1]
            for z in targets:
                _, i, v = names[z]
                bits = (bits & ~(1 << i)) | (v << i)
            out.append(donor(r, bits, prefix[r][2] if key.endswith("graft") else None))
        offers[key] = decoded(out)
        items.append(
            {
                "id": key,
                "installed": marks,
                "physical": {
                    "before": before,
                    "after": rt.closure(costs, prefix + out)[0],
                },
            }
        )

    add("hold", [], [])
    add("anchor", [a], [[a]])
    add("cross", [a, cross], [[a], [cross]])
    for i, b in enumerate(same):
        for pack in rt.PACKS:
            parts = [[a], [b]] if pack == "split" else [[a, b]]
            add(f"{i}-{pack}", [a, b], parts)
    return {"stages": stages, "candidates": items}, x, decoded(prefix), offers


class StarsTest(unittest.TestCase):
    def compare(self, stages, scales):
        arcs = [s.f.interaction for s in stages]
        system = gs.assemble(stages, arcs)
        h, r, c, diff, deck = dense_oracle(system, stages, arcs)
        for t in scales:
            q = gs.operators(system, t)
            shared = np.linalg.inv(np.eye(len(c)) + t * c)
            qh = np.linalg.inv(np.eye(len(h)) + t * h)
            local = r.T @ qh @ r
            expected = t**2 * shared @ diff.T @ qh @ diff @ shared
            assert_allclose(local - shared, expected, atol=2e-12)
            upper = t**2 * shared @ diff.T @ diff @ shared
            for key, dense in (
                ("path", -c),
                ("first", r.T @ h @ h @ r),
                ("correction", diff.T @ diff),
                ("local", local),
                ("shared", shared),
            ):
                assert_allclose(q[key], deck.T @ dense @ deck, atol=2e-12, rtol=2e-12)
            for k in ("correction", "local", "side", "shared"):
                assert_allclose(q[k], q[k].T, atol=2e-12)
            gap = q["local"] - q["shared"]
            if len(c):
                self.assertGreaterEqual(np.linalg.eigvalsh(gap)[0], -2e-12)
                self.assertGreaterEqual(np.linalg.eigvalsh(upper - expected)[0], -2e-12)
            if np.linalg.norm(q["correction"]) < 1e-11:
                assert_allclose(gap, 0, atol=2e-12)
        return system

    def test_all_two_contact_histories(self):
        for a, b, c, d in product((-1, 0, 1), repeat=4):
            self.compare(
                [snapshot("ab", [[0, a], [b, 0]]), snapshot("ab", [[0, c], [d, 0]])],
                (0.25, 1, 3),
            )

    def test_arrivals_and_sign_transport(self):
        rng = np.random.default_rng(7551)
        for _ in range(8):
            stages, flipped = [], []
            sheet = dict(zip("abcde", rng.choice([-1, 1], 5), strict=True))
            for names in ("abcd", "bcde"):
                m = rng.integers(-1, 2, (4, 4))
                np.fill_diagonal(m, 0)
                s = [sheet[x] for x in names]
                stages.append(snapshot(names, m))
                flipped.append(snapshot(names, m * np.outer(s, s)))
            self.compare(stages, (1.3,))
            out = gs.responses(stages, "interaction")
            alt = gs.responses(flipped, "interaction")
            assert_allclose(alt, out * np.outer(s, s), atol=2e-12)

    def test_crossing_two_stars_and_small_scale(self):
        a = snapshot("abcd", [[0, 1, 0, 0], [0, 0, -1, 0], [0, 0, 0, 1], [0, 0, 0, 0]])
        # No temporal arcs. Two interior stars have exactly one shared edge.
        b = snapshot("ef", [[0, 0], [0, 0]])
        system = self.compare([a, b], (1,))
        q = gs.operators(system)
        self.assertEqual(len(system.stars), 2)
        self.assertEqual(sum(system.copies == 2), 1)
        self.assertEqual(q["local"][0, 2], 0)
        self.assertGreater(abs(q["shared"][0, 2]), 1e-4)
        t = 0.00005
        q = gs.operators(system, t)
        assert_allclose((q["local"] - q["shared"]) / t**2, q["correction"], atol=0.001)

    def test_schur_scalar(self):
        # Independent fan solves are exact for rank zero. A single
        # return value makes the scalar correction exact at any scale.
        for w in (np.zeros((2, 3)), np.outer([1, -2], [1, 1, 0]), np.eye(2, 3)):
            lap = np.block([[5 * np.eye(3), -w.T], [-w, 4 * np.eye(2)]])
            for t in (0.3, 1, 4):
                side, _ = gs.side(lap, 3, t)
                assert_allclose(side, np.linalg.inv(np.eye(5) + t * lap), atol=2e-14)
        system = gs.System((), np.array([]), np.array([]), [])
        with self.assertRaises(ValueError):
            gs.operators(system, 0)

    def test_actual_rights_and_holdout_isolation(self):
        row, x, prefix, offers = physical_fixture()
        q = gs.features(row, x, prefix, offers)
        self.assertEqual(tuple(q), gs.BLOCKS)
        self.assertTrue(any(np.any(v[:, :12]) for v in q.values()))
        for key, values in q.items():
            self.assertEqual(values.shape, (11, len(gs.NAMES[key])))
            self.assertTrue(np.all(np.isfinite(values)))
            pair = [
                i
                for i, k in enumerate(gs.NAMES[key])
                if k.startswith("physical_") and k.endswith("_pair")
            ]
            for action in ("anchor", "cross"):
                self.assertTrue(
                    (values[gs.forecast.IDS.index(action), pair] == 0).all()
                )
            # Named control is invariant to splitting and grafting.
            for j in (0, 3, 6):
                assert_allclose(values[j, 12:], values[j + 1, 12:])
                assert_allclose(values[j, 12:], values[j + 2, 12:])
        row["case"] = object()
        row["future"] = object()
        row["candidates"].reverse()
        shuffled = gs.features(row, x, prefix, offers)
        for key in q:
            assert_allclose(shuffled[key], q[key])
        row["candidates"][0]["physical"]["after"] += 1
        with self.assertRaisesRegex(ValueError, "physical quote"):
            gs.features(row, x, prefix, offers)


if __name__ == "__main__":
    unittest.main()
