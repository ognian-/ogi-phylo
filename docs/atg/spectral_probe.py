"""Regrade fixed numerical connector decks. Usage and conventions in spectral-probe.md."""

import json
import sys
from collections import Counter, defaultdict
from functools import lru_cache, reduce
from hashlib import sha256
from itertools import combinations, combinations_with_replacement
from math import hypot, sqrt
from operator import or_
from pathlib import Path


def bits(mask):
    while mask:
        bit = mask & -mask
        yield bit.bit_length() - 1
        mask ^= bit


def connected(mask, dimension):
    seen = todo = mask & -mask
    while todo:
        vertex = next(bits(todo))
        todo ^= 1 << vertex
        for axis in range(dimension):
            bit = 1 << (vertex ^ (1 << axis))
            if bit & mask and not bit & seen:
                todo |= bit
                seen |= bit
    return mask == seen


@lru_cache(None)
def supports(d):
    # A bit in a column indexes a connected vertex set of the Hamming cube.
    sets = [m for m in range(1, 1 << (1 << d)) if connected(m, d)]
    sets.sort(key=int.bit_count)
    columns = [0] * (1 << d)
    for i, mask in enumerate(sets):
        for v in bits(mask):
            columns[v] |= 1 << i
    return sets, columns


@lru_cache(None)
def hits(d, face):
    return reduce(or_, (supports(d)[1][v] for v in bits(face)))


def price(d, faces):
    candidates = -1
    for face in faces:
        candidates &= hits(d, face)
    assert candidates > 0
    return supports(d)[0][next(bits(candidates))].bit_count() - 1


def project(masks, ids):
    d = len(ids)
    full = (1 << (1 << d)) - 1
    faces = [full] * len(masks[ids[0]])
    for site, positive in zip(ids, (0xAAAA, 0xCCCC, 0xF0F0, 0xFF00)):
        positive &= full
        look = [0, full ^ positive, positive, full]
        for j, state in enumerate(masks[site]):
            faces[j] &= look[state]
    return faces


def perimeter(points):
    # Coordinates (x, y) here represent (x/2, y*sqrt(3)/2).
    def chain(order):
        out = []
        for x, y in order:
            while len(out) > 1:
                a, b = out[-2]
                u, v = out[-1]
                if (u - a) * (y - b) > (v - b) * (x - a):
                    break
                out.pop()
            out.append((x, y))
        return out[:-1]

    pts = sorted(set(points))
    hull = chain(pts) + chain(reversed(pts))
    return (
        sum(hypot(x - u, sqrt(3) * (y - v)) for (x, y), (u, v) in zip(hull, hull[1:] + hull[:1]))
        / 4
    )


@lru_cache(None)
def side(faces):
    def point(v):
        a, b, c = v & 1, v >> 1 & 1, v >> 2
        return 2 * a - b - c, b - c

    vertices = [next(bits(f)) for f in faces if f.bit_count() == 1]
    hp = max(perimeter(point(v ^ flip) for v in vertices) for flip in range(4))
    width = sum(
        any(f & p == 0 for f in faces) and any(f & ~p == 0 for f in faces)
        for p in (0xAA, 0xCC, 0xF0)
    )
    connector = price(3, faces)
    assert hp <= width + 1e-8 and width <= connector
    # The floating perimeter is an exploratory control only.
    return hp, width, connector


def active_masks(case):
    (route,) = case["routes"]
    masks = {}
    for (site, atoms, outside, old, flat, floor), boundary in zip(
        case["terms"], route["outside"], strict=True
    ):
        assert outside == boundary and floor == 1 and floor <= old <= flat
        if flat == floor:
            continue
        row = atoms + [outside]
        lo, hi = (1 << i for i in bits(reduce(or_, row)))
        masks[site] = tuple(int(bool(x & lo)) + 2 * bool(x & hi) for x in row)
        assert set(masks[site]) in ({1, 2}, {1, 2, 3})
    return masks


METHODS = ("pairs", "registered", "perimeter", "axes", "sides", "triples", "quads")


def evaluate(case, upper, requests=None):
    """Enumerate every integer surplus vector strictly below the supplied score."""
    masks = active_masks(case)
    base = case["routes"][0]["constant"] + len(case["terms"])
    assert base < upper and min(masks) > 0
    return allocations(masks, upper - base - 1, requests)


def allocations(masks, budget, requests=None):
    active = sorted(masks)
    prices = {
        d: {ids: price(d, project(masks, ids)) for ids in combinations(active, d)}
        for d in (2, 3, 4)
    }
    if requests is None:
        requests = prices[3].keys()
    terms = {x: prices[3][x] for x in requests}
    checks = []
    for x in terms:
        faces = project(masks, x)
        for marker in active:
            if marker in x:
                continue
            left, right = (
                side(frozenset(f for f, m in zip(faces, masks[marker]) if m == state))
                for state in (1, 2)
            )
            checks.append((x, marker, tuple(a + b for a, b in zip(left, right))))

    feasible = defaultdict(list)
    retained = defaultdict(set)
    # Site zero is padding for slack below the strict cutoff.
    for surplus in combinations_with_replacement([0] + active, budget):
        extra = Counter(surplus)

        def amount(x, extra=extra):
            return len(x) + sum(extra[i] for i in x)

        def satisfies(bounds):
            return all(amount(x) >= v for x, v in bounds.items())

        if not satisfies(prices[2]):
            continue
        feasible["pairs"].append(surplus)
        if not satisfies(terms):
            continue
        good = ["registered"]
        for j, method in enumerate(("perimeter", "axes", "sides")):
            tol = 1e-8 if method == "perimeter" else 0
            if all(extra[y] or amount(x) + tol >= floors[j] for x, y, floors in checks):
                good.append(method)
        if satisfies(prices[3]):
            good.append("triples")
            if satisfies(prices[4]):
                good.append("quads")
        for method in good:
            feasible[method].append(surplus)
            retained[method].update(x for x, v in terms.items() if amount(x) == v)
    return terms, feasible, retained


def synthetic():
    terminals = [2, 11, 18, 23, 25, 29, 30]
    masks = {i: [1 + (v >> (i - 1) & 1) for v in terminals] for i in range(1, 6)}
    _, feasible, _ = allocations(masks, 3)
    assert feasible["quads"] == [(1, 3, 4)]
    assert not feasible["sides"]
    faces = project(masks, (1, 2, 4))
    assert [price(3, [f for f, m in zip(faces, masks[5]) if m == state]) for state in (1, 2)] == [
        2,
        4,
    ]
    assert connected(sum(1 << v for v in terminals + [3, 7, 31]), 5)
    print("Synthetic five-bit fixture passes. Unconditioned quads 8, connected sides 9.")


def load(path):
    return json.loads(path.read_bytes())


def deck(root, pin):
    rel = pin["path"].split("/ogi-phylo-results/", 1)[1]
    raw = (root / rel).read_bytes()
    assert sha256(raw).hexdigest() == pin["sha256"]
    return {c["id"]: c for c in json.loads(raw)["physical_scopes"]}


def acquisition(root, name):
    folder = root / "spectral-triplet-acquisition"
    common = load(folder / (name + "-COMMON.json"))
    cases = deck(root, common["deck"])
    paid = {r["id"]: r["best_paid"] for r in common["states"]}
    groups = defaultdict(dict)
    for a in common["actions"]:
        groups[a["scope"]][tuple(a["originals"])] = a["numeric_id"]
    result = {s: evaluate(cases[s], paid[s], menu) for s, menu in groups.items()}

    # First access to triplet outcomes. The complete grades include unpurchased rows.
    labels = load(folder / (name + "-GRADE.json"))["complete_live_registered_grade"]
    seen, strict = set(), set()
    for q in labels:
        s, x = q["scope"], tuple(q["originals"])
        (quote,) = q["routes"]
        assert q["status"] == "exact" and q["numeric_id"] == groups[s][x]
        assert quote["selected_exact_price"] == result[s][0][x]
        seen.add((s, x))
        if quote["whole_score"] < paid[s]:
            strict.add((s, x))
    assert seen == {(s, x) for s in groups for x in groups[s]}
    assert len(seen) == len(labels) == len(common["actions"])
    print(
        name,
        "scopes/actions/keys/strict actions",
        len(result),
        len(labels),
        len({key for menu in groups.values() for key in menu.values()}),
        len(strict),
    )
    for method in METHODS:
        closed = [s for s, (_, counts, _) in result.items() if not counts[method]]
        kept = {(s, x) for s, (_, _, k) in result.items() for x in k[method]}
        assert all(s not in closed for s, _ in strict)
        if method != "pairs":
            assert strict <= kept
        counts = (
            ()
            if method == "pairs"
            else ("retained actions/keys", len(kept), len({groups[s][x] for s, x in kept}))
        )
        print(" ", method, "closed", len(closed), *counts)
    print(
        "  closed only after sides vs registered",
        [
            s[:10]
            for s, (_, counts, _) in result.items()
            if counts["registered"] and not counts["sides"]
        ],
    )


def reference(root, rel):
    saved = load(root / rel)
    cases = deck(root, saved["deck"])
    counts = Counter()
    for row in saved["scopes"]:
        c = cases[row["scope"]]
        _, feasible, _ = evaluate(c, c["incumbent"])
        if row["whole_score"] < c["incumbent"]:
            assert all(feasible[m] for m in METHODS)
        counts.update(m for m in METHODS if not feasible[m])
    print(rel, len(saved["scopes"]), "closed", [counts[m] for m in METHODS])


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    synthetic()
    if sys.argv[1:] == ["--synthetic"]:
        sys.exit(0)
    default = Path(__file__).resolve().parents[3] / "ogi-phylo-results"
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else default
    for cohort in ("early-dev", "early-held", "late-held"):
        acquisition(root, cohort)
    for cohort in ("FROZEN-59442", "EARLY", "EARLY-WIDE", "LATE"):
        reference(root, f"late-arity-and-bundles/quotient/{cohort}-REFERENCE.json")
    reference(root, "spectral-raised-cap-late/exact/PROSPECTIVE-59434-ACTIVE-QUOTIENT.json")
