"""Reprice overlapping local releases on the pinned TREEs. No offers or admissions."""

import sys
from itertools import combinations
from pathlib import Path
from time import monotonic

from repair_lift import ARCHIVE, candidates

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.larch3_shared import adaptive_pairs as paid


def basis(path, digest, stored, total):
    pin = paid.worker.pin(ARCHIVE / path)
    assert pin["sha256"] == digest
    tree = paid.Tree(pin, paid.Meter(300_000_000, monotonic() + 180, 1 << 30))
    assert tree.total == stored
    # d4's literal labeling costs 14,802. Profiles recomputes from the named
    # leaves and asserts the exact minimum including fixed UA equals 14,513.
    # Change only its in-memory comparison target. Never emit this TREE.
    tree.total = total
    return tree, paid.Profiles(tree)


def compare(basis, host, release, expected, target=None):
    """First four positives each have just one eligible pair on the smaller scope."""
    tree, profiles = basis
    atoms, rows, debit = paid.prepare(tree, profiles, host, release, 20)
    width = len(atoms)
    local = sum(r[3] for r in rows)
    assert (width, len(rows), debit, local) == expected
    potential = [r for r in rows if r[4] > r[5]]
    product = paid.Product(tree.meter)

    def changes(shape):
        return paid.quote_layout(shape, rows, width, tree.meter, "all_active")

    pairs = [
        (a, b) for a, b in combinations(potential, 2) if a[3] > a[5] or b[3] > b[5]
    ]
    if target is not None:
        assert len(pairs) == 1
        a, b = pairs[0]
        first = product.shapes(a, b, 1)[0]
        delta = changes(first)
        assert delta == target
        print(
            host,
            release,
            "width rows debit old",
            expected,
            "pair",
            a[0] + 1,
            b[0] + 1,
            "changes",
            delta,
        )
        return

    # Compare every eligible pair with at most three backtraces, even above
    # the standard debit ceiling. Also price the full repair constructor.
    best = min(
        sum(changes(shape).values())
        for a, b in pairs
        for shape in product.shapes(a, b, 3)
    )
    assert best == 0
    _, old = paid.parts(tree.children, host, release)
    terms = [
        {"mask": m, "out": e, "incumbent": v, "weight": 1} for _, m, e, v, _, _ in rows
    ]
    offers = candidates(old, terms, paired=True)
    minima = {
        key: min((sum(changes(s).values()) for s in shapes), default=None)
        for key, shapes in offers.items()
    }
    assert minima["direct"] == minima["restore"] == (3 if debit == 12 else 0)
    assert minima["resolve"] == {4: 1, 12: None, 20: -1}[debit]
    if debit == 20:
        assert {5173: -1} in [changes(s) for s in offers["resolve"]]
    print(
        host,
        release,
        "width rows debit old",
        expected,
        "best pair delta",
        best,
        "repair deltas",
        minima,
    )


def scan(basis):
    """Count eligible two-release scopes in preorder. No candidate quotes."""
    tree, profiles = basis
    width, limit, _, opened = paid.RUNGS[3]
    assert (width, limit, opened) == (36, 8, 2)
    start = tree.meter.spent
    total = low = high = restricted = rank = 0
    for host, release in paid.scopes(tree, width, opened):
        total += 1
        result = paid.prepare(tree, profiles, host, release, 20)
        if result is None:
            continue
        _, rows, debit = result
        if debit <= limit:
            low += 1
            continue
        high += 1
        if (
            tree.parent[release[1]] == release[0]
            and sum(r[4] > r[5] for r in rows) <= 4
        ):
            restricted += 1
            if (host, release) == (15265, (22239, 28492)):
                rank = restricted
    counts = total, low, high, restricted, rank
    assert counts == (17463, 2255, 619, 242, 141)
    print(
        "scan total eligible<=8 eligible9-20 chains9-20_with_<=4_potential target_rank",
        counts,
    )
    print(
        "meter units before scan",
        start,
        "additional prepare units",
        tree.meter.spent - start,
    )


if __name__ == "__main__":
    if not __debug__ or sys.argv[1:] not in ([], ["--scan"]):
        raise SystemExit(
            "Run python3 -B docs/atg/repair_aliases.py [--scan] with assertions"
        )
    d4 = basis(
        "grammar-spectral-twelve-hour/d4/gold/early/baseline.tree.pb",
        "4148dc37c5ff03ab58150783f4098080d6b5acebeac994871ff5001ed9831012",
        14802,
        14513,
    )
    compare(d4, 908, (907,), (3, 38, 0, 40), {135: -1})
    early = basis(
        "grammar-spectral-twelve-hour/operator/compound-shells/combined-verified.tree.pb",
        "fdc8e5f40c5b366886b2f3b9e7cbf225cd416e0e7cc277f89d059a79d1787c11",
        59930,
        59930,
    )
    compare(early, 9398, (9400,), (12, 34, 2, 38), {5812: -4})
    compare(early, 8700, (8383,), (11, 23, 3, 24), {27393: -1})
    compare(early, 4121, (4120,), (10, 19, 2, 20), {23131: -1})
    late = basis(
        "masked-pair-first/startmat/late-wide/verified/winner.pb",
        "ad231cd04a0520fdef3894145682e471eb3fb4e775e123515362ebfb69a8f869",
        59442,
        59442,
    )
    if "--scan" in sys.argv:
        scan(late)
    compare(late, 15265, (22239,), (15, 20, 12, 21))
    compare(late, 22239, (28492,), (11, 15, 4, 17))
    compare(late, 15265, (22239, 28492), (19, 22, 20, 25))
