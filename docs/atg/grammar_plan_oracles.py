"""Finite specifications for the shared-grammar plan. Run without -O from the checkout."""

import argparse
import json
import subprocess
import sys
import tempfile
from fractions import Fraction
from functools import cache
from itertools import combinations, product
from pathlib import Path

from lift_controls import score


@cache
def trees(names):
    """Unordered rooted binary trees. The first tip fixes the left side."""
    if len(names) == 1:
        return names
    return tuple(
        (left, right)
        for size in range(len(names) - 1)
        for rest in combinations(names[1:], size)
        for left in trees((names[0], *rest))
        for right in trees(tuple(i for i in names[1:] if i not in rest))
    )


def restrict(tree, tips):
    if isinstance(tree, int):
        return tree if tree in tips else None
    children = [r for t in tree if (r := restrict(t, tips)) is not None]
    if len(children) < 2:
        return children[0] if children else None
    return tuple(sorted(children, key=repr))


def clades(tree):
    if isinstance(tree, int):
        return {frozenset([tree])}
    children = set().union(*(clades(t) for t in tree))
    return children | {frozenset().union(*children)}


def proof_request():
    # A,B,C,D,Z. At the fixed UA all four reference letters are zero.
    a, b, c, d, z = range(5)
    columns = [
        tuple(int(i in pair) for i in range(5))
        for pair in [(a, b), (a, b), (a, c), (a, d)]
    ]

    def costs(tree):
        return tuple(score(tree, column) for column in columns)

    def floor(vectors):
        return tuple(map(min, zip(*vectors, strict=True)))

    x, y, w, new = (
        (region, z)
        for region in [
            ((a, c), (b, d)),
            ((a, d), (b, c)),
            (((c, d), a), b),
            ((a, b), (c, d)),
        ]
    )
    old = [x, y, w]
    assert list(map(costs, old)) == [(2, 2, 1, 2), (2, 2, 2, 1), (2, 2, 2, 2)]
    assert floor(map(costs, old)) == (2, 2, 1, 1)
    assert floor(map(costs, [y, w])) == (2, 2, 2, 1)  # bypass X
    assert costs(new) == (1, 1, 2, 2)
    assert min(sum(costs(t)) for t in old) == 7

    # A common induced shape on a,b,c,d, with z placed anywhere in the full tree.
    universe = trees(tuple(range(5)))
    rows = {restrict(t, range(5)): costs(t) for t in universe}
    assert len(universe) == len(rows) == 105
    groups = {}
    branches = {False: [], True: []}
    for t, vector in rows.items():
        groups.setdefault(restrict(t, range(4)), []).append(vector)
        branches[frozenset((a, b)) in clades(t)].append(sum(vector))
        assert vector[0] + vector[2] >= 3 and vector[1] + vector[3] >= 3
    assert len(groups) == 15
    independent = sum(floor(rows.values()))
    shared = min(sum(floor(group)) for group in groups.values())
    exact = min(map(sum, rows.values()))
    assert (independent, shared, exact) == (4, 6, 6)
    # Decompose the distance above this panel's lower into shape and within-shape costs.
    for tree, vector in rows.items():
        local = floor(groups[restrict(tree, range(4))])
        shape_loss = sum(local) - shared
        excess = sum(v - b for v, b in zip(vector, local, strict=True))
        assert min(shape_loss, excess) >= 0
        assert shape_loss + excess == sum(vector) - shared
        if tree == restrict(x, range(5)):
            assert (shape_loss, excess) == (1, 0)
    assert (min(branches[True]), min(branches[False])) == (6, 7)
    for grammar, inside, outside in [(old, 7, 6), (old + [new], 6, 6)]:
        keys = {restrict(t, range(5)) for t in grammar}
        assert min(sum(rows[t]) for t in keys) == inside
        assert min(sum(v) for t, v in rows.items() if t not in keys) == outside
        assert min(inside, outside) == exact
    print(
        "Five tips, 105 trees, 15 signatures. Singleton 4, shared 6, grammar 7 -> 6, outside 6."
    )

    return columns, old


def check_joint(binary, root, columns, old, conflicts):
    """Measure phase C. A future exporter may improve the literal while preserving the proof."""
    checkout = Path(__file__).resolve().parents[2]
    sys.path.insert(0, str(checkout / "tests/topology_certify"))
    from repl import check_identity, load_fixture
    from replay import native, parse_tree

    def replay_run(folder):
        return json.loads(
            subprocess.check_output(
                [
                    sys.executable,
                    "-B",
                    checkout / "tools/larch3_joint_replay.py",
                    folder,
                    "--larch3",
                    binary,
                ],
                cwd=root,
                timeout=75,
            )
        )

    names = "abcdz"

    def rename(tree):
        return names[tree] if isinstance(tree, int) else tuple(map(rename, tree))

    for repeats in (1, 4):
        leaves = {
            n: bytes(b"AC"[col[i]] for col in columns) * repeats
            for i, n in enumerate(names)
        }
        reference = b"AAAA" * repeats
        x, y, w = map(rename, old)
        load_fixture(root / "X.pb", reference, leaves, [x])
        load_fixture(root / "G.pb", reference, leaves, [x, y, w])
        folder = root / f"joint-{repeats}"
        subprocess.run(
            [
                binary,
                "joint",
                "--source",
                "X.pb",
                "--donor",
                "G.pb",
                "--rounds",
                "1",
                "--seconds",
                "60",
                "--out",
                folder,
            ],
            check=True,
            cwd=root,
            capture_output=True,
            timeout=75,
        )
        summary = json.loads((folder / "RESULT.json").read_text())
        independent = replay_run(folder)
        assert (
            independent["globally_optimal"]
            and independent["lower_bound"] == 6 * repeats
        )
        g = native(folder / "witness.pb")
        obs, _, _, total, ua = parse_tree(g, literal=True)
        check_identity(summary, obs, g.reference, g.reference_id)
        assert (total, ua) == (
            summary["best_checked"]["TOTAL"],
            summary["best_checked"]["actual_UA"],
        )
        assert 6 * repeats <= total <= 7 * repeats
        first = independent["evidence"][0]
        print(
            f"Native ×{repeats}, first interval [{first['lower_bound']}, {first['upper_bound']}], "
            f"searches {summary['searches']}, optimum {independent['lower_bound']}, exported literal {total}."
        )

    # Compare the conflict certificate with the stronger complete native pipeline.
    leaves = {
        f"x{i:02}": bytes(b"AC"[j in row] for j in range(len(conflicts)))
        for i, row in enumerate(conflicts)
    }
    load_fixture(root / "conflicts.pb", b"A" * len(conflicts), leaves, [tuple(leaves)])
    folder = root / "conflicts"
    command = [
        binary,
        "joint",
        "--source",
        "conflicts.pb",
        "--out",
        folder,
        "--rounds",
        "0",
        "--proof-work",
        "500000000",
        "--seconds",
        "25",
    ]
    run = subprocess.run(
        command, check=False, cwd=root, capture_output=True, timeout=40
    )
    assert run.returncode in (0, 3), run.stderr
    result = replay_run(folder)
    assert result["proofs"] and result["upper_bound"] >= 24
    stages = {}
    proof = folder / result["evidence"][0]["dir"] / "proof.txt"
    for line in proof.read_text().splitlines():
        if line.startswith("topology_certify_stage S "):
            fields = dict(item.split("=", 1) for item in line.split()[2:])
            stages[fields["phase"]] = fields["lower"]
    print(
        f"Native conflict control. Replayed interval [{result['lower_bound']}, {result['upper_bound']}]. "
        f"Stage diagnostics {stages}."
    )


def correlated_choices():
    # All four recombinations have the same clades available individually.
    # The two root productions each require both children of that production.
    left = [((0, 1), 2), ((0, 2), 1)]
    right = [((3, 4), 5), ((3, 5), 4)]
    legal = list(zip(left, right, strict=True))
    available = set().union(*(clades(t) for t in legal))
    for a, b in product(left, right):
        assert clades((a, b)) <= available
        # The intersection enforces the same root production on both sides.
        accepting = {i for i, t in enumerate(left) if t == a} & {
            i for i, t in enumerate(right) if t == b
        }
        assert bool(accepting) == ((a, b) in legal)
    assert (score((0, 1, 2), [1, 1, 0]), score(((0, 1), 2), [1, 1, 0])) == (2, 1)
    print(
        "Four locally supported combinations, two legal. Fixed star 2, free refinement 1."
    )


def contact_sketch():
    # An unmarked slot has two derived singleton tips and an ancestral cherry.
    # Marks 0,1,2 exchange these roles. Mark 3 replaces slot 0 by two cherries.
    def slot(i, mark):
        a, b, c, d = range(4 * i, 4 * i + 4)
        if mark is None:
            return (a, b, (c, d))
        if mark == 3:
            return ((a, b), (c, d))
        return ((a, b), c, d)

    def derivations():
        for marks in product([None, 0, 3], [None, 1], [None, 2]):
            tree = tuple(slot(i, mark) for i, mark in enumerate(marks))
            used = tuple(sorted(m for m in marks if m is not None))
            yield used, score(tree, [1, 1, 0, 0] * 3)

    costs = dict(derivations())
    assert len(costs) == 12
    baseline = costs[()]
    assert baseline == 4
    contacts = range(4)
    triples = list(combinations(contacts, 3))
    pairs = list(combinations(contacts, 2))
    assert all(c >= baseline for marks, c in costs.items() if len(marks) < 3)
    weights = {
        marks: max(0, baseline - c) for marks, c in costs.items() if len(marks) == 3
    }
    assert weights == {(0, 1, 2): 1, (1, 2, 3): 1}

    # M has one row per unordered pair. Infeasible triples contribute zero.
    matrix = [
        [weights.get(tuple(sorted((*pair, k))), 0) for k in contacts] for pair in pairs
    ]
    signs = list(product([-1, 1], repeat=4))
    gram = [
        [sum(row[i] * row[j] for row in matrix) for j in contacts] for i in contacts
    ]
    cross = [[0] * 4 for _ in contacts]
    for u, v in product(signs, repeat=2):
        # Coefficient of epsilon*eta in grad Z(epsilon*u + eta*v).
        r = [0] * 4
        for triple in triples:
            for k in triple:
                i, j = (i for i in triple if i != k)
                r[k] += weights.get(triple, 0) * (u[i] * v[j] + u[j] * v[i])
        for i, j in product(contacts, repeat=2):
            cross[i][j] += r[i] * r[j]
    assert cross == [[2 * len(signs) ** 2 * a for a in row] for row in gram]
    assert gram[0][3] == 1  # Same useful partners, although 0 and 3 cannot coexist.
    print(
        "Twelve parses. All singles and pairs flat or worse, two winning triples. All 256 sketch pairs passed."
    )


def conflict_certificate():
    # Tip i has ones at i + {0,2,6,9} modulo 13. The UA has none.
    n = 13
    sites = range(n)
    rows = [{(i + k) % n for k in (0, 2, 6, 9)} for i in sites]
    supports = [{i for i in sites if j in rows[i]} for j in sites]

    def distance(i, j):
        return min((i - j) % n, (j - i) % n)

    def conflict(i, j):
        a, b = supports[i], supports[j]
        return bool(a & b and a - b and b - a)

    assert all(
        conflict(i, j) == (distance(i, j) in (2, 3, 4, 6))
        for i, j in combinations(sites, 2)
    )
    subsets = [set(t) for size in range(n + 1) for t in combinations(sites, size)]
    assert (
        max(
            len(t)
            for t in subsets
            if not any(conflict(i, j) for i, j in combinations(t, 2))
        )
        == 2
    )
    cliques = [t for t in subsets if all(conflict(i, j) for i, j in combinations(t, 2))]
    assert max(map(len, cliques)) == 4
    assert all(t in cliques for t in rows)
    assert all(sum(i in t for t in rows) == 4 for i in sites)
    # All cliques allow x_i=1/4. The thirteen tip cliques bound sum(x) by 13/4.
    assert all(Fraction(k, 4) <= k // 2 for k in range(3, n + 1, 2))
    # Integer matrix 5Q. Positive exact pivots certify Q > 0.
    m = [
        [Fraction([14, 0, 6, 6, 7, 0, 7][distance(i, j)] - 5) for j in sites]
        for i in sites
    ]
    minors = []
    determinant = 1
    for k in sites:
        pivot = m[k][k]
        assert pivot > 0
        determinant *= pivot
        minors.append(determinant)
        for i, j in product(range(k + 1, n), repeat=2):
            m[i][j] -= m[i][k] * m[k][j] / pivot
    assert minors == [
        9,
        56,
        320,
        1824,
        7120,
        25704,
        26999,
        27755,
        21939,
        4320,
        741,
        29,
        1,
    ]
    assert 2 * n - n // 4 == 23
    assert 2 * n - 14 // 5 == 24
    print(
        "Connected 13-site conflict graph. Pair/clique/odd-cycle LP rounds to 23, rational PSD lower to 24."
    )

    return rows


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run with assertions enabled")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--larch3",
        type=Path,
        help="optionally run native phase C and replay the resulting receipts",
    )
    binary = parser.parse_args().larch3
    columns, old = proof_request()
    correlated_choices()
    contact_sketch()
    conflicts = conflict_certificate()
    if binary:
        with tempfile.TemporaryDirectory() as tmp:
            check_joint(binary.resolve(strict=True), Path(tmp), columns, old, conflicts)
