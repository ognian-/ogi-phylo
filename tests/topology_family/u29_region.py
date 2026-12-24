"""Named binary windows with a reference-aware exterior and a literal oracle."""
from collections import Counter
import csv
from functools import cache
from hashlib import sha256
from math import prod
from pathlib import Path

from a13_response_junction import Fitch
from independent import replay
from optimal import check

PUB = Path(__file__).resolve().parents[2] / "publication"
N = 8
ALL = (1 << N)-1
DEV = {"d5", "d7", "d8", "d9"}


def leaves(mask):
    while mask:
        yield mask & -mask
        mask &= mask-1


def pair(a, b):
    check(not a[0] & b[0], "overlapping split")
    return (a[0] | b[0], a, b) if a[0] < b[0] else (a[0] | b[0], b, a)


def nodes(t):
    yield t
    if len(t) == 3:
        yield from nodes(t[1])
        yield from nodes(t[2])


def productions(t):
    return tuple((k[0], k[1][0], k[2][0]) for k in nodes(t) if len(k) == 3)


def encode(t):
    return ",".join(str(k[0]) for k in nodes(t) if len(k) == 3)


def unresolved(t):
    return [k[0] for k in nodes(t) if len(k) == 1 and k[0].bit_count() > 1]


def replace(t, branch):
    if t[0] == branch[0]:
        return branch
    if t[0] & branch[0]:
        return pair(replace(t[1], branch), replace(t[2], branch))
    return t


@cache
def splits(m):
    # Each unordered split occurs once. Normalize two-tip holes immediately.
    def child(x):
        return pair(*[(i,) for i in leaves(x)]) if x.bit_count() == 2 else (x,)
    parts = []
    a = (m-1) & m
    while a:
        if a < (m ^ a):
            parts.append(pair(child(a), child(m ^ a)))
        a = (a-1) & m
    return tuple(sorted(parts))


def volume(t):
    return prod(prod(range(1, 2*m.bit_count()-2, 2)) for m in unresolved(t))


def nn(t):
    for k in nodes(t):
        if len(k) == 3:
            for a, b in ((k[1], k[2]), (k[2], k[1])):
                if len(a) == 3:
                    yield replace(t, pair(a[1], pair(a[2], b)))
                    yield replace(t, pair(a[2], pair(a[1], b)))


def project(donor, domain):
    """Preserve the proof splits and copy a physical restriction into each hole."""
    def restrict(t, m):
        if t[0] & m == t[0]:
            return t
        a, b = t[1:]
        if not a[0] & m:
            return restrict(b, m)
        if not b[0] & m:
            return restrict(a, m)
        return pair(restrict(a, m), restrict(b, m))
    for m in unresolved(domain):
        domain = replace(domain, restrict(donor, m))
    return domain


def combine(f, a, b):
    profile, extra = f.join(a[0], b[0])
    return profile, extra+a[1]+b[1]


def soft(f, kids):
    """Each column independently. Return minimum and all cheapest root states."""
    active, profile, cost = f.ones, 0, 0
    for card in range(1, 5):
        hit = 0
        for states in range(1, 16):
            if states.bit_count() != card:
                continue
            fits = active
            for k in kids:
                fits &= ~f.empty(k & (states*f.ones))
                if not fits:
                    break
            hit |= fits
            profile |= states*fits
        active &= ~hit
        if not active:
            break
        cost += active.bit_count()
    check(not active, "empty state")
    return profile, cost


class Region:
    def __init__(self, base, span, blocks, tree):
        self.base, self.span, self.blocks, self.start = base, span, blocks, tree
        self.f = base.f
        self.tips = {1 << j: base.down[v[0]][0] for j, v in enumerate(blocks)}
        self.above = base.up[span][0]
        self.offset = base.up[span][1]+sum(base.down[v[0]][1] for v in blocks)
        self.lower, self.score = self.price((ALL,)), self.price(tree)
        check(self.lower <= self.score == base.score, "boundary charge")

    def price(self, tree):
        def visit(t):
            if len(t) == 3:
                return combine(self.f, visit(t[1]), visit(t[2]))
            if t[0] in self.tips:
                return self.tips[t[0]], 0
            return soft(self.f, tuple(self.tips[i] for i in leaves(t[0])))
        return combine(self.f, visit(tree), (self.above, self.offset))[1]

    def full(self, tree):
        """Graft, then re-evaluate every original tip and the UA edge."""
        def graft(t):
            if len(t) == 1:
                return self.blocks[t[0].bit_length()-1]
            return pair(graft(t[1]), graft(t[2]))
        t = replace(self.base.tree, graft(tree))

        def visit(k):
            if len(k) == 1:
                return self.base.f.leaves[k[0]], 0
            return combine(self.base.f, visit(k[1]), visit(k[2]))
        return combine(self.base.f, visit(t), (self.base.f.leaves[0], 0))[1]

    def compact(self):
        # Drop columns with a common state and invariant singleton patterns.
        width = self.base.width
        columns = zip(*(format(x, f"0{width}x") for x in (self.above, *self.tips.values())), strict=True)
        keep = [(1,)*(N+1)]
        for col in columns:
            x = [int(c, 16) for c in col]
            common = 15
            for v in x:
                common &= v
            if common:
                continue
            if all(v.bit_count() == 1 for v in x) and sum(k > 1 for k in Counter(x).values()) <= 1:
                self.offset += len(set(x))-1
            else:
                keep.append(x)
        self.f = Fitch(keep)
        self.tips = {b: p for b, p in self.f.leaves.items() if b}
        self.above = self.f.leaves[0]
        check((self.price((ALL,)), self.price(self.start)) == (self.lower, self.score), "compression changed bill")
        self.columns = keep[1:]


class Base:
    def __init__(self, path, score, identity=None):
        self.pin = sha256(path.read_bytes()).hexdigest()
        g = replay.native(path)
        obs, ch, root, raw, _ = replay.parse_tree(g, literal=True)
        self.raw = raw
        self.identity = replay.bound["reference_and_observations_pin"](obs, g.reference, g.reference_id)
        check(score == raw and (identity is None or self.identity == identity), "changed input")
        ids = {x: j for j, x in enumerate(sorted(obs))}
        reference = [1 << b"ACGT".index(v) for v in g.reference.upper()]
        self.width = len(reference)
        cols = [bytearray([v])*(len(ids)+1) for v in reference]
        for x, j in ids.items():
            for i, v in obs[x]:
                cols[i-1][j+1] = v
        f = self.f = Fitch(cols)

        def visit(v):
            if not ch[v]:
                return (1 << ids[g.names[v]],)
            group = sorted((visit(k) for k in ch[v]), key=lambda k: k[0] & -k[0])
            while len(group) > 1:
                group = [pair(a, b) for a, b in zip(group[::2], group[1::2])] + (
                    [group[-1]] if len(group) % 2 else [])
            return group[0]

        self.tree = visit(root)
        order = list(nodes(self.tree))
        self.down, self.up = {}, {self.tree[0]: (f.leaves[0], 0)}
        for t in reversed(order):
            self.down[t[0]] = (combine(f, self.down[t[1][0]], self.down[t[2][0]]) if len(t) == 3
                               else (f.leaves[t[0]], 0))
        for t in order:
            if len(t) == 3:
                for a, b in ((t[1], t[2]), (t[2], t[1])):
                    self.up[a[0]] = combine(f, self.up[t[0]], self.down[b[0]])
        self.score = combine(f, self.up[self.tree[0]], self.down[self.tree[0]])[1]
        check(self.score <= self.raw, "resolution raised witness price")

    def candidates(self):
        for t in nodes(self.tree):
            if t[0].bit_count() < N:
                continue
            blocks = [t]
            while len(blocks) < N:
                k = max(blocks, key=lambda x: (x[0].bit_count(), x[0]))
                blocks.remove(k)
                blocks.extend(k[1:])
            blocks.sort()
            ids = {k[0]: 1 << j for j, k in enumerate(blocks)}

            def local(a):
                if a[0] in ids:
                    return (ids[a[0]],)
                return pair(local(a[1]), local(a[2]))
            yield Region(self, t[0], blocks, local(t))

    def select(self):
        choices = sorted(self.candidates(), key=lambda a: (a.lower, a.span))
        check(len(choices) >= 2, "short input")
        first = choices[0]
        second = next((r for r in choices[1:] if not first.span & r.span), choices[1])
        for r in (first, second):
            r.compact()
            yield r


def regions(data):
    with (PUB / "benchmark-founders.tsv").open() as stream:
        founders = {r["case"]: r for r in csv.DictReader(stream, delimiter="\t")}
    with (PUB / "R21-replay.tsv").open() as stream:
        cold = {r["case"]: r for r in csv.DictReader(stream, delimiter="\t") if r["panel"] == "cold"}
    for i in (5, 7, 8, 9, 1, 2, 3, 4, 6, 10):
        c = f"d{i}"
        f = founders[c]
        folder = data / "larch3-r21.e5SIe8JE/candidate/panels" / ("public" if i == 10 else "validation")
        founder = Base(data / f["source"], int(f["initial_TOTAL"]))
        check(founder.pin == f["source_sha256"], "changed founder")
        solution = Base(folder / "cold" / c / "solution/witness.pb", int(cold[c]["tree"]), founder.identity)
        check(solution.pin == cold[c]["witness_sha256"], "changed R21 solution")
        for start, base in (("founder", founder), ("cold", solution)):
            for j, r in enumerate(base.select(), 1):
                r.name = f"{c}-{start}-{j}"
                r.case, r.start_kind, r.dev = c, start, c in DEV
                yield r
