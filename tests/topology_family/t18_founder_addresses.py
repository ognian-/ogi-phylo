"""Named, rooted TBR addresses and source-side rerooting for T18 d10.

An action (m,d,x) names the moved component, the destination *after*
deleting m and an optional root edge inside m. x=0 preserves its root.
d=0 means reroot in place. Neither source nor destination node IDs travel.
"""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, named, parse, table
from a15_founder_native import digest, read

TRAIN = "larch3-A17-B17.qrfvZtIE"
PINS = {
    "founder": "cbd1106d64cb07df56c803a11dd7d310fd181425956700be38cfbeab55789d56",
    "memory": "f3e1d3289277e3619e20894649548087616f5a27678006dea502ebfe28bd64e1"
}


def halves(m, front):
    a = front[m & -m]
    b = m ^ a
    check(a & m == a and b and front.pop(b & -b) == b, "invalid named clades")
    front[m & -m] = m
    return min(a, b), max(a, b)


class Shape:
    """Topology-only access. No site states or prices."""
    def __init__(self, e, clades):
        self.full = e.full
        self.clades = clades
        self.all = clades | e.tips.keys() | {self.full}
        self.sister = {e.full: 0}
        self.children = {}
        front = {x: x for x in e.tips}
        for m in sorted(clades | {e.full}):
            a, b = halves(m, front)
            self.sister[a], self.sister[b] = b, a
            self.children[m] = a, b
        check(len(front) == 1 and len(clades) == e.n - 2, "nonbinary tree")

    def render(self, e):
        live = e.tips.copy()
        for m, (a, b) in self.children.items():
            live[m] = e.join(live[a], live[b])
        return live[self.full]

    def legal(self, action):
        m, d, x = action
        if m not in self.all or not (d or x) or d == self.sister[m] and d:
            return False
        if d and (d & m or (d not in self.all and (d | m) not in self.all)):
            return False
        if x and (x & m != x or x == m or (x not in self.all and (x ^ m) not in self.all)
                  or x in self.children[m]):
            return False
        return True

    def inside(self, m):
        return self.children.get(m, (0, 0))[0]


def rethink(e, t, x):
    """Orient an unrooted component on one of its original edges."""
    if not t.left or not x or x == t.mask or x & t.mask != x:
        return None
    if not named(t, x):
        x ^= t.mask
        if not named(t, x):
            return None
    other = None
    while t.mask != x:
        p, q = (t.left, t.right) if t.left.mask & x else (t.right, t.left)
        other = q if other is None else e.join(other, q)
        t = p
    return e.join(t, other)


def replace(e, tree, address, value):
    if tree.mask == address:
        return value
    p, q = (tree.left, tree.right) if tree.left.mask & address else (tree.right, tree.left)
    new = replace(e, p, address, value)
    return e.join(q, new) if new else q


def apply(e, t, act):
    """One attempted address, with both endpoints interpreted on t."""
    m, d, x = act
    if d and not x and not d & m and named(t, d):
        return e.move(t, (m, d))
    e.work["probe"] += 1
    cut = named(t, m)
    if cut is not None and not d & m:
        new = rethink(e, cut, x) if x else cut
        if new and (not x or new.key != cut.key):
            if not d:
                return replace(e, t, m, new)
            if not any(c.mask == d for c in siblings(t, m)) and (named(t, d) or named(t, d | m)):
                rest = replace(e, t, m, None)
                p = named(rest, d)
                if p:
                    return replace(e, rest, d, e.join(p, new))
    e.work["illegal"] += 1
    return None


def siblings(t, m):
    if t.mask == m:
        return ()
    while t.left:
        p, q = (t.left, t.right) if t.left.mask & m else (t.right, t.left)
        if p.mask == m:
            return (q,)
        t = p
    return ()


def describe(e, left, right, key):
    """Infer a canonical replay by witness equality, never by event metadata."""
    t = left.render(e)
    candidates = []
    for m in left.all & right.all:
        d = right.sister[m] if left.sister[m] != right.sister[m] else 0
        x = right.inside(m) if left.inside(m) != right.inside(m) else 0
        if left.legal((m, d, x)):
            candidates.append((m, d, x))
    for action in sorted(candidates, key=lambda a: (bool(a[2]), a[0].bit_count(), a)):
        trial = apply(e, t, action)
        check(trial is not None, "legal address failed")
        if trial.key.hex() == key:
            return action
    return None


def decode(row):
    return tuple(int(row[k], 16) for k in ("m", "d", "x"))


def encode(action):
    return [f"{m:x}" for m in action]


def trajectories(root):
    paths = defaultdict(list)
    for r in read(root / "parent-history.tsv"):
        if r["phase"] in ("direct", "tbr"):
            paths[r["lineage"]].append(r)
    return paths


def train(root, out):
    e = Experiment(root)
    rows, inputs = [], []
    for old, pin in PINS.items():
        path = root / TRAIN / old
        check(digest(path / "parent-history.tsv") == pin, "training histories changed")
        for n, seq in trajectories(path).items():
            prev = seq[0]
            direct = left = Shape(e, parse(prev["clades"]))
            inputs.append([n, prev["clades"]])
            for i, current in enumerate(seq[1:]):
                before, after = int(prev["score"]), int(current["score"])
                if after == before:
                    check(i == len(seq) - 2, "nonterminal flat scan")
                    break
                right = Shape(e, parse(current["clades"]))
                a = describe(e, left, right, current["key"])
                row = [n, i, before - after]
                if a:
                    m, d, x = a
                    row.extend([*encode(a), int(direct.legal(a)), f"{left.sister[m]:x}",
                                f"{left.inside(m):x}", f"{left.inside(d):x}"])
                else:
                    row.extend([None] * 7)
                rows.append(row)
                left, prev = right, current
    table(out / "training.tsv", "lineage step gain m d x active sister split target", rows)
    table(out / "prior.tsv", "lineage clades", inputs)
    table(out / "training-cost.tsv", "metric count", sorted(e.work.items()))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    train(a.root, a.out)
