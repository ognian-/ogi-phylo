"""Standard-library D2 tests against explicit parses and fixed-UA Sankoff."""

from collections import Counter
from contextlib import redirect_stdout
from io import StringIO
from itertools import combinations, product
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory

from d1_contacts import Menu
from d1_tests import fixture
from d2_circuit import compile_panel
from lift_controls import score
from paired_clades import Union


def catalogue(menu, physical):
    """Enumerate physical labeled trees or pool equal named partitions."""
    u = menu.u

    def trees(v):
        if v in u.leaves:
            yield (), v, (v,)
            return
        pools = []
        p = menu.canon[v]
        for j, cover in enumerate(u.partitions[v]):
            installed = (
                u.groups[v][j]
                if physical
                else set().union(*(u.groups[w][j] for w in menu.aliases[p]))
            )
            installed = installed if physical else {menu.canon[w] for w in installed}
            options = []
            for w in sorted(u.by_cover[cover]):
                c = menu.canon[w]
                if not physical and c != w:
                    continue
                if w in installed:
                    label = ()
                elif (p, j, c) in menu.contact:
                    label = (menu.contact.index((p, j, c)),)
                else:
                    continue
                for marks, body, trace in trees(w):
                    options.append((marks + label, body, trace))
            pools.append(options)
        for entries in product(*pools):
            marks = tuple(sorted(i for row, _, _ in entries for i in row))
            yield (
                marks,
                tuple(t for _, t, _ in entries),
                (v,) + tuple(w for _, _, trace in entries for w in trace),
            )

    return [t for v in (u.roots if physical else menu.tops) for t in trees(v)]


def restrict(tree, anchors):
    if isinstance(tree, int):
        return tree if tree in anchors else None
    children = [s for t in tree if (s := restrict(t, anchors)) is not None]

    def first(x):
        return x if isinstance(x, int) else min(first(t) for t in x)

    if len(children) < 2:
        return children[0] if children else None
    return tuple(sorted(children, key=first))


def oracle(menu, columns, physical, anchors, allowed=None):
    rows = [
        (
            marks,
            sum(score(tree, col) for col in columns),
            restrict(tree, anchors),
            trace,
        )
        for marks, tree, trace in catalogue(menu, physical)
        if allowed is None or all(m in allowed for m in marks)
    ]
    model = compile_panel(
        menu, range(len(columns)), allowed, physical=physical, anchors=anchors
    )
    base = min(c for t, c, _, _ in rows if not t)
    assert model.baseline == base
    assert model.minima == tuple(
        min(c for t, c, _, _ in rows if len(t) <= d) for d in range(4)
    )
    assert set(model.shapes) == {r[2] for r in rows}
    forms = {}
    for d in range(4):
        for s in combinations(range(len(menu.contact)), d):
            matching = [r for r in rows if r[0] == s]
            inspected = model.inspect(s)
            assert inspected["count"] == len(matching)
            assert inspected["improving"] == sum(c < base for _, c, _, _ in matching)
            assert inspected["weight"] == sum(
                max(0, base - c) for _, c, _, _ in matching
            )
            assert inspected["cost"] == min(
                (c for _, c, _, _ in matching), default=None
            )
            if matching:
                assert (
                    s,
                    inspected["cost"],
                    inspected["shape"],
                    inspected["nodes"],
                ) in matching
            else:
                assert inspected["nodes"] == ()
        for metric in ("weight", "improving", "count", "optimal"):
            expected = Counter()
            best = min((c for t, c, _, _ in rows if len(t) == d), default=None)
            assert best == model.exact_minima[d]
            for t, c, _, _ in rows:
                if len(t) == d:
                    expected[t] += {
                        "weight": max(0, base - c),
                        "improving": int(c < base),
                        "count": 1,
                        "optimal": int(c == best),
                    }[metric]
            assert model.terms(d, metric=metric) == dict(+expected)
            if d == 3:
                forms[metric] = dict(+expected)
    for shape in model.shapes:
        expected = Counter()
        for t, c, s, _ in rows:
            if s == shape and len(t) == 3:
                expected[t] += max(0, base - c)
        assert model.terms(shape=shape) == dict(+expected)
        for t in forms["count"]:
            assert model.inspect(t, shape=shape)["weight"] == expected[t]
    return model, forms


def direct(terms, u, v):
    values = Counter()
    for marks, n in terms.items():
        for k in marks:
            a, b = (i for i in marks if i != k)
            values[k] += n * (u[a] * v[b] + u[b] * v[a])
    return {i: z for i, z in values.items() if z}


def sketches(model, terms):
    signs = list(product((-1, 1), repeat=4))
    rows = list(combinations(range(4), 2))
    m = [[terms.get(tuple(sorted((*t, k))), 0) for k in range(4)] for t in rows]
    exact = [[sum(r[i] * r[j] for r in m) for j in range(4)] for i in range(4)]
    contrast = {s: i - 1 for i, s in enumerate(model.shapes)}
    empirical = [[0] * 4 for _ in range(4)]
    for u, v in product(signs, repeat=2):
        grad = model.grad(u, v)
        assert grad == direct(terms, u, v)
        parts = {s: model.grad(u, v, shape=s) for s in model.shapes}
        signed = model.grad(u, v, contrasts=contrast)
        for i in range(4):
            assert grad.get(i, 0) == sum(g.get(i, 0) for g in parts.values())
            assert signed.get(i, 0) == sum(
                contrast[s] * g.get(i, 0) for s, g in parts.items()
            )
            for j in range(4):
                empirical[i][j] += grad.get(i, 0) * grad.get(j, 0)
    assert empirical == [[2 * len(signs) ** 2 * v for v in r] for r in exact]
    for i in range(4):
        assert model.gram({i: 1}) == {j: c for j, c in enumerate(exact[i]) if c}
    for i, j in rows:
        assert model.grad({i: 1}, {j: 1}) == {
            k: r for k, r in enumerate(m[rows.index((i, j))]) if r
        }
    assert list(model.signs(10, 11)) == list(model.signs(10, 11))
    return exact


def replay_duplicate(menu):
    # Build two physically distinct labeled sources, then insert both again.
    u = menu.u
    (top,) = u.roots

    def selected(v, choice):
        kids = [min(slot) for slot in u.groups.get(v, [])]
        if v == top and choice:
            kids[0] = choice
        return {v: kids, **{x: k for w in kids for x, k in selected(w, choice).items()}}

    with TemporaryDirectory() as folder, redirect_stdout(StringIO()):
        paths = []
        for i, child in enumerate([None, menu.contact[0][2]]):
            path = Path(folder) / f"source-{i}.pb"
            u.write(path, top, selected(top, child))
            paths.append(path)
        combined = Union()
        forms = []
        for _ in range(2):
            for path in paths:
                combined.add(path)
            model = compile_panel(Menu(combined), [0], physical=True)
            forms.append(model.terms(0, metric="count"))
        assert forms == [{(): 2}, {(): 2}]


def limits(menu):
    for cap in ("max_joins", "max_states", "max_gates"):
        try:
            compile_panel(menu, [0], **{cap: 1})
        except RuntimeError:
            pass
        else:
            raise AssertionError(cap)
    try:
        compile_panel(menu, [0]).terms(max_terms=1)
    except RuntimeError:
        pass
    else:
        raise AssertionError("term cap")
    for args in (
        {"paid": [1]},
        {"paid": [0, 0]},
        {"paid": [0], "anchors": [12]},
        {"paid": [0], "allowed": [4]},
    ):
        try:
            compile_panel(menu, **args)
        except ValueError:
            pass
        else:
            raise AssertionError(args)
    chart = compile_panel(menu, [0])
    for s in ((0, 0), (0, 1, 2, 3), (-1,), (4,)):
        try:
            chart.inspect(s)
        except ValueError:
            pass
        else:
            raise AssertionError(s)


def main():
    columns = [[1, 1, 0, 0] * 3]
    menu = fixture(columns)
    anchors = (0, 1, 2)
    for physical in (False, True):
        chart, forms = oracle(menu, columns, physical, anchors)
        weights = forms["weight"]
        assert sorted(weights.values()) == ([1, 2] if physical else [1, 1])
        assert len(catalogue(menu, physical)) == (16 if physical else 12)
        gram = sketches(chart, weights)
        assert gram[0][1] > 0 and chart.inspect((0, 1))["count"] == 0
        print(
            "physical",
            physical,
            "coefficients",
            weights,
            "256 covariance probes passed",
        )
    limits(menu)
    replay_duplicate(menu)
    # Install only one physical alias at an existing named adjacency.
    pid, j, c = next(key for key in menu.contact if len(menu.aliases[key[2]]) > 1)
    menu.u.groups[pid][j].add(c)
    oracle(Menu(menu.u), columns, True, anchors)
    rng = Random(87)
    for trial in range(24):
        cols = [[rng.randrange(4) for _ in range(12)] for _ in range(3)]
        cols.append(cols[0])
        m = fixture(cols)
        anchors = tuple(rng.sample(range(12), 4))
        for physical in (True, False):
            model, forms = oracle(m, cols, physical, anchors, range(trial % 5))
            for metric, terms in forms.items():
                u, v = ([rng.randrange(-5, 6) for _ in range(4)] for _ in range(2))
                assert model.grad(u, v, metric=metric) == direct(terms, u, v)
    print(
        "48 random panels, original multiplicity, anchors, alias legality, duplicate donors and caps passed"
    )


if __name__ == "__main__":
    main()
