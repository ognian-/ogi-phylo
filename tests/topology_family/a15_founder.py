"""Named d10 SPR actions on persistent binary trees, with no pruning.

Larch3 mask order and the literal reference edge are shared by all arms.
Rebuilding a parent includes a strict partition check. Leaf observations
come from dataset(), never from a stored ancestral state.
"""

import json
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256

from a13_response_junction import Fitch
from boxes import constraints
from campaign import table
from independent import dataset, replay, sankoff
from optimal import check
from resumed import terminals
from signals import measurements
from strassen_founders import productions
from strassen_windows import paths


def tags(masks):
    return ",".join(f"{m:x}" for m in sorted(masks)) or "-"


def parse(value):
    return frozenset(int(m, 16) for m in value.split(",")) if value != "-" else frozenset()


def nodes(t):
    yield t
    if t.left:
        yield from nodes(t.left)
        yield from nodes(t.right)


def proper(t):
    return frozenset(x.mask for x in nodes(t) if x.left and x != t)


def named(t, mask):
    while t.mask != mask:
        if not t.left or not mask or mask & ~t.mask:
            return None
        t = t.left if mask & t.left.mask else t.right
    return t


def nni(t):
    for p in nodes(t):
        if p.left:
            for c, s in ((p.left, p.right), (p.right, p.left)):
                if c.left:
                    for move in (c.left, c.right):
                        yield (move.mask, s.mask), c.mask, p.mask


@dataclass(eq=False, slots=True, frozen=True)
class Node:
    mask: int
    profile: int
    cost: int
    key: bytes
    left: object = None
    right: object = None

    @property
    def rule(self):
        return self.mask, self.left.mask, self.right.mask


class Experiment:
    def __init__(self, source):
        plan = source / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
        founder = source / "larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"
        self.names, self.columns, _, _, self.identity = dataset(founder, plan)
        self.ranks = {name.encode(): i for i, name in enumerate(self.names)}
        self.refid = replay.native(founder).reference_id.decode()
        self.n = n = len(self.names)
        self.full = (1 << n) - 1
        self.boxes = {i: constraints(r, n) for i, r in terminals(plan).items()}
        priority = json.loads((plan / "disjoint.json").read_bytes())["priority"].split(",")
        self.eight = {sum(1 << j for j, v in enumerate(self.columns[int(i) - 1][1:]) if v & int(s))
                      for i, s in (tag.split("/") for tag in priority)}
        check(len(self.eight) == 8 and len(self.boxes) == 134, "d10 partition")
        self.fitch = Fitch(self.columns)
        self.tips = {m: Node(m, r, 0, sha256(m.to_bytes(40, "little")).digest())
                     for m, r in self.fitch.leaves.items() if m}
        self.work = Counter()

    def join(self, a, b):
        check(a and b and not a.mask & b.mask, "overlapping or missing child")
        self.work["join"] += 1
        if a.mask > b.mask:
            a, b = b, a
        profile, cost = self.fitch.join(a.profile, b.profile)
        key = sha256(a.key + b.key).digest()
        return Node(a.mask | b.mask, profile, a.cost + b.cost + cost, key, a, b)

    def score(self, tree):
        check(tree.mask == self.full, "incomplete tree")
        self.work["reference"] += 1
        return tree.cost + self.fitch.join(tree.profile, self.fitch.leaves[0])[1]

    def read(self, topology):
        front = self.tips.copy()
        for c, rules in productions([topology], self.n).items():
            (a, b), = rules
            front[c] = self.join(front[a], front[b])
        tree = front[self.full]
        check(proper(tree) == topology, "altered named clades")
        return tree

    def labels(self, clades):
        ids = [i for i, (need, ban) in self.boxes.items() if need <= clades and not ban & clades]
        check(len(ids) <= 1, "overlapping labels")
        return next(iter(ids), 0), len(self.eight & clades)

    def move(self, t, action):
        """Cut one named component, suppress its parent, graft above another.

        Both named masks must be present *before* cutting. Exclude null
        regrafts, ancestral overlap and changes to the rooted side of the UA.
        Rebuild only the two paths and their common ancestors.
        """
        self.work["probe"] += 1
        cut, graft = action
        branch = named(t, cut)
        if cut & graft or not branch or not named(t, graft) or named(t, cut | graft):
            self.work["illegal"] += 1
            return None

        def visit(p):
            if p.mask == graft:
                return self.join(branch, p)
            if p.left.mask == cut:
                return p.right if not p.right.mask & graft else visit(p.right)
            if p.right.mask == cut:
                return p.left if not p.left.mask & graft else visit(p.left)
            a = visit(p.left) if p.left.mask & (cut | graft) else p.left
            b = visit(p.right) if p.right.mask & (cut | graft) else p.right
            return self.join(a, b)

        result = visit(t)
        check(result.mask == self.full and t.key != result.key, "invalid regraft")
        return result

    def verify(self, samples):
        for score, trees in sorted(samples.items()):
            # sankoff interns repeated conditional rows across the whole batch.
            ordered = [tuple(sorted(t)) + (self.full,) for t in trees]
            sankoff(self.n, self.columns, [], ordered, score)
            self.work["verified"] += len(ordered)

    def export(self, tree, path):
        """Literal Fitch traceback and independent parser/score check."""
        assigned = {}
        width = len(self.columns)
        ref = [col[0].bit_length() - 1 for col in self.columns]

        def trace(node, old):
            row = []
            for prev, ch in zip(old, format(node.profile, f"0{width}x"), strict=True):
                mask = int(ch, 16)
                row.append(prev if mask & (1 << prev) else (mask & -mask).bit_length() - 1)
            key = ((trace(node.left, row), trace(node.right, row)) if node.left
                   else self.names[node.mask.bit_length() - 1])
            assigned[key] = row
            return key

        key = trace(tree, ref)
        dna = bytes(b"ACGT"[v] for v in ref)
        replay.bound["encode_source"](path, dna, [(key, assigned)], reference_name=self.refid)
        score, _, present, _ = measurements(path, self.ranks, self.identity, self.columns)
        check(score == self.score(tree) and proper(tree) == present - self.tips.keys() - {self.full},
              "export changed tree")
        self.work["export"] += 1


def winners(source, experiment):
    journeys, trees, col, n = paths(source)
    entries = json.loads((source / "atg-horizons.MyeWrJQf/signal/anchors.json").read_bytes())
    check(col == experiment.columns and n == experiment.n, "different columns")
    for entry, seq in zip(entries, journeys, strict=True):
        if seq[-1][1] in trees:
            tree = experiment.read(seq[-1][1])
            check(experiment.score(tree) == 629 and experiment.labels(proper(tree)) == (42, 8),
                  "founder mismatch")
            yield entry["name"], tree
