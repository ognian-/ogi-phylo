"""E3. Prefix zigzag persistence on coherent folded contact-price panels.

All chain, quotient and representation maps are computed over F2 with
Python integer bitsets. No death after the observed prefix is extrapolated.
"""

from dataclasses import dataclass
from functools import lru_cache
from itertools import combinations, pairwise

import frontier_trials as ft
import numpy as np
import survive_predict as forecast
from directed_geometry import check


def reduce_vector(pivots, x, tag=0):
    while x:
        k = x.bit_length() - 1
        if k not in pivots:
            break
        v, t = pivots[k]
        x ^= v
        tag ^= t
    return x, tag


def insert(pivots, x, tag=0):
    rem, coeff = reduce_vector(pivots, x, tag)
    if rem:
        pivots[rem.bit_length() - 1] = (rem, coeff)
    return rem, coeff


def dependencies(columns):
    pivots = {}
    for i, x in enumerate(columns):
        rem, tag = insert(pivots, x, 1 << i)
        if not rem:
            yield tag


@dataclass(frozen=True)
class Complex:
    vertices: frozenset
    edges: frozenset
    faces: frozenset

    def restrict(self, vertices):
        v = self.vertices & vertices
        return Complex(
            v,
            frozenset(e for e in self.edges if all(a in v for a in e)),
            frozenset(f for f in self.faces if all(a in v for a in f)),
        )

    def intersection(self, other):
        return Complex(
            self.vertices & other.vertices,
            self.edges & other.edges,
            self.faces & other.faces,
        )

    def components(self, keys):
        active = self.vertices & keys
        while True:
            enlarged = active | frozenset(
                i for e in self.edges if any(k in active for k in e) for i in e
            )
            if enlarged == active:
                return self.restrict(active)
            active = enlarged


@dataclass
class Homology:
    generators: list
    pivots: dict

    def include(self, source):
        columns = []
        for x in source.generators:
            rem, coeff = reduce_vector(self.pivots, x)
            check(not rem, "inclusion failed")
            columns.append(coeff)
        return tuple(columns)


def quotient(cycles, boundaries):
    h = Homology([], {})
    for x in boundaries:
        insert(h.pivots, x)
    for x in cycles:
        rem, _ = insert(h.pivots, x, 1 << len(h.generators))
        if rem:
            h.generators.append(x)
    return h


def edge(a, b):
    # Global, injective coordinates even after arbitrary vertex deletion.
    return 1 << (b * (b - 1) // 2 + a)


def homology(k):
    edges = sorted(k.edges)
    check(
        all(a < b and a in k.vertices and b in k.vertices for a, b in edges), "bad edge"
    )
    d1 = [(1 << a) ^ (1 << b) for a, b in edges]
    d2 = []
    for f in k.faces:
        boundary = list(combinations(f, 2))
        check(len(boundary) == 3 and set(boundary) <= k.edges, "bad face")
        d2.append(sum(edge(*e) for e in boundary))
    circles = [
        sum(edge(*e) for i, e in enumerate(edges) if (mask >> i) & 1)
        for mask in dependencies(d1)
    ]
    return quotient((1 << v for v in sorted(k.vertices)), d1), quotient(circles, d2)


def persistence(dims, maps):
    """Generalized rank on every subinterval, then finite differences.

    maps[k] = (u, v, columns) is the homology map u -> v on the k-th
    adjacent link, in either direction. A section satisfies f(x_u)=x_v.
    Its common image in the colimit has dimension one per spanning bar.
    """
    n = len(dims)
    check(len(maps) == n - 1, "incomplete path")
    r = {}
    for i in range(n):
        r[i, i] = dims[i]
        for j in range(i + 1, n):
            offsets = {}
            size = 0
            for k in range(i, j + 1):
                offsets[k] = size
                size += dims[k]
            equations = [0] * size
            relations = {}
            base = 0
            for u, v, columns in maps[i:j]:
                check(len(columns) == dims[u], "wrong map dimension")
                for a, x in enumerate(columns):
                    check(0 <= x < 1 << dims[v], "invalid target")
                    equations[offsets[u] + a] ^= x << base
                    insert(relations, (1 << (offsets[u] + a)) ^ (x << offsets[v]))
                for b in range(dims[v]):
                    equations[offsets[v] + b] ^= 1 << (base + b)
                base += dims[v]
            before = len(relations)
            for section in dependencies(equations):
                insert(relations, section & ((1 << dims[i]) - 1))
            r[i, j] = len(relations) - before
    bars = {}
    for (i, j), rank in r.items():
        multiplicity = (
            rank
            - r.get((i - 1, j), 0)
            - r.get((i, j + 1), 0)
            + r.get((i - 1, j + 1), 0)
        )
        check(multiplicity >= 0, "negative interval multiplicity")
        if multiplicity:
            bars[i, j] = multiplicity
    return bars


def barcode(slices, groups=homology):
    expanded = [slices[0]]
    for a, b in pairwise(slices):
        expanded.extend((a.intersection(b), b))
    hs = [groups(k) for k in expanded]
    out = []
    for d in (0, 1):
        maps = []
        dims = [len(h[d].generators) for h in hs]
        for i in range(len(hs) - 1):
            u, v = (i + 1, i) if i % 2 == 0 else (i, i + 1)
            maps.append((u, v, hs[v][d].include(hs[u][d])))
        out.append(persistence(dims, maps))
    return out


@dataclass
class Snapshot:
    graph: Complex
    all_pairs: Complex
    signed: dict
    measured: frozenset
    triples: frozenset


def snapshots(row, x):
    """Pay for all 512 assignment scores once, then force support by set."""
    catalog = ft.names(x)
    codes = {k: (r * ft.N + i) * 2 + v for k, (r, i, v) in catalog.items()}
    costs = ft.scores(x)
    result = []
    for p in row["stages"]:
        names = p["contacts"]
        ids = [codes[a] for a in names]
        check(len(set(ids)) == len(ids), "ambiguous contacts")
        installed = {codes[a] for a in p["installed"]}
        measured = set()
        triangles = set()
        qualified = set()
        price = {}
        for root in p["roots"]:
            r = ft.ROOTS.index(root["root"])
            choices = [(r * ft.N + i) * 2 for i in range(ft.N)]
            exact = {}
            for bits, cost in enumerate(costs[r]):
                required = tuple(
                    k + ((bits >> i) & 1)
                    for i, k in enumerate(choices)
                    if k + ((bits >> i) & 1) not in installed
                )
                if len(required) <= 3:
                    exact[required] = min(exact.get(required, cost), cost)
            b = root["B"]
            check(b == exact[()], "unmarked root price")
            check(len(root["single"]) == len(ids), "single coverage")
            for key, price_at_root in zip(ids, root["single"], strict=True):
                expected = (
                    min(b, exact.get((key,), b)) if key // (2 * ft.N) == r else None
                )
                check(price_at_root == expected, "single price")
            pairs = {}
            for i, j, c in root["pairs"]:
                check(0 <= i < j < len(ids), "pair index")
                a, d = sorted((ids[i], ids[j]))
                check((a, d) not in measured and a != d, "duplicate pair")
                ca, cd = root["single"][i], root["single"][j]
                check(c == min(ca, cd, exact.get((a, d), b)), "pair price")
                measured.add((a, d))
                if (a, d) not in exact:
                    continue
                pairs[a, d] = c
                price[a, d] = ca + cd - b - c
            vertices = sorted(
                ids[i] for i, v in enumerate(root["single"]) if v is not None
            )
            for face in combinations(vertices, 3):
                boundary = tuple(combinations(face, 2))
                if face not in exact or not all(q in pairs for q in boundary):
                    continue
                triangles.add(face)
                if exact[face] <= min(pairs[q] for q in boundary):
                    qualified.add(face)
        live = frozenset(e for e, value in price.items() if abs(value) >= 1)
        filled = frozenset(f for f in qualified if set(combinations(f, 2)) <= live)
        vertices = frozenset(ids)
        result.append(
            Snapshot(
                Complex(vertices, live, filled),
                Complex(vertices, frozenset(price), frozenset(qualified)),
                price,
                frozenset(measured),
                frozenset(triangles),
            )
        )
    check(len(result) == 3, "three paid panels required")
    return result, codes


AGE = tuple(f"h{d}_birth_{i}" for d in (0, 1) for i in range(5))
NAMES = {
    "raw": tuple(
        f"{k}_{t}"
        for t in range(3)
        for k in (
            "present",
            "possible",
            "measured",
            "coherent",
            "triples",
            "signed",
            "strength",
            "degree",
            "filled",
        )
    ),
    "age": AGE,
    "deletion": tuple("drop_" + k for k in AGE),
    "control": tuple(
        method + "_" + k for method in ("unfiltered", "common") for k in AGE
    ),
}


def raw(s, bundle):
    available = s.graph.vertices & bundle
    possible = sum(
        1
        for a, b in combinations(s.graph.vertices, 2)
        if a // (2 * ft.N) == b // (2 * ft.N) and available.intersection((a, b))
    )

    def incident(items):
        return sum(bool(available.intersection(q)) for q in items)

    signs = [v for e, v in s.signed.items() if available.intersection(e)]
    return [
        len(available),
        possible,
        incident(s.measured),
        len(signs),
        incident(s.triples),
        sum(signs),
        sum(map(abs, signs)),
        incident(s.graph.edges),
        incident(s.graph.faces),
    ]


def features(row, x, prefix, offers):
    """Folded comparison. Packaging is deliberately invisible at fixed rights."""
    del prefix, offers
    panels, ids = snapshots(row, x)
    standard = tuple(s.graph for s in panels)
    all_pairs = tuple(s.all_pairs for s in panels)
    common_vertices = frozenset.intersection(*(k.vertices for k in all_pairs))
    common_edges = frozenset.intersection(*(k.edges for k in all_pairs))
    common_faces = frozenset.intersection(*(s.triples for s in panels))
    mask = Complex(common_vertices, common_edges, common_faces)
    common = tuple(k.intersection(mask) for k in standard)
    groups = lru_cache(None)(homology)

    @lru_cache(None)
    def age(slices):
        bars = barcode(slices, groups)
        return np.array([b.get((i, 4), 0) for b in bars for i in range(5)], float)

    full = age(standard)
    actions = {
        a["id"]: frozenset(ids[name] for name in a["installed"])
        for a in row["candidates"]
    }

    @lru_cache(None)
    def profile(bundle):
        def near(path):
            return age(tuple(k.components(bundle) for k in path))

        after = age(tuple(k.restrict(k.vertices - bundle) for k in standard))
        return {
            "raw": np.array([raw(s, bundle) for s in panels], float).ravel(),
            "age": near(standard),
            "deletion": full - after,
            "control": np.r_[near(all_pairs), near(common)],
        }

    rows = [profile(actions[a]) for a in forecast.IDS]
    return {k: np.stack([r[k] for r in rows]) for k in NAMES}
