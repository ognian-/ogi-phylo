"""A paid exact continuation, exploratory after the prospective U30 experiment.

Every unexpanded region has one fixed context and zero or more holes.
The same unconstrained clade can serve many holes and many contexts.
Represent a state by context, clade and minimizing Fitch profile. Never
merge alternatives from different contexts based on their price alone.
"""
from argparse import ArgumentParser
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
from itertools import product
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode, leaves, pair, soft, splits, volume
from u29_walk import Board
from u30_run import rows
from u30_walk import Engine
from u30_window import regions

LOCK = "531b3a0a9ccd156c7f7ccd0dd1b6801f0f7c1d329b13b1ddfff8ad4e943c6ee2"
ARMS = ("start", "physical", "shared", "uncut")
MAXIMUM = 216
COST = "outside products checks verify"
HEAD = ("region arm prefix threshold lower known open done domains "+COST+
        " spent states rejected status price count nodes rules roots champion")


class Recorder(Board):
    """The ordinary proof receipt also needs names for already closed ties."""
    def __init__(self, r):
        super().__init__(r)
        self.operation = None
        self.done = {}

    def admit(self, t, price):
        if self.operation == "B":
            check(t not in self.done, "repeated complete proof tree")
            self.done[t] = price
        super().admit(t, price)


class Refusal(Exception):
    pass


@dataclass(eq=False, slots=True)
class Node:
    mask: int
    cost: int
    count: int
    edges: list


class Chart:
    def __init__(self, r, cap, work):
        self.r, self.cap, self.left = r, cap, work
        self.suffix, self.memo, self.meter = {}, {}, Counter()
        self.states = self.rejected = 0

    def pay(self, k, units):
        if self.left < units:
            raise Refusal
        self.meter[k] += units
        self.left -= units

    def outside(self, m):
        if m not in self.suffix:
            rest = self.r.all ^ m
            self.pay("outside", rest.bit_count())
            others = [self.r.above, *(self.r.tips[b] for b in leaves(rest))]
            self.suffix[m] = soft(self.r.f, others) if rest else (self.r.above, 0)
        return self.suffix[m]

    def candidates(self, m, left, right):
        return left, right

    def visit(self, t):
        if t in self.memo:
            return self.memo[t]
        r, m = self.r, t[0]
        if m in r.tips:
            leaf = [(r.tips[m], Node(m, 0, 1, []))]
            self.memo[t] = leaf
            return leaf
        cells = {}
        for _, u, v in ((t,) if len(t) == 3 else splits(m)):
            left = self.visit(u)
            if not left:
                continue
            right = self.visit(v)
            left, right = self.candidates(m, left, right)
            for x, a in left:
                for y, b in right:
                    self.pay("products", 1)
                    mask, cost = r.f.join(x, y)
                    price = cost+a.cost+b.cost
                    old = cells.get(mask)
                    if old is None or old.cost > price:
                        cells[mask] = Node(m, price, a.count*b.count, [(a, b)])
                    elif old.cost == price:
                        old.count += a.count*b.count
                        old.edges.append((a, b))
        keep = []
        if cells:
            exterior, floor = self.outside(m)
            for x, c in cells.items():
                self.pay("checks", 1)
                bound = r.offset+c.cost+floor+r.f.join(x, exterior)[1]
                if bound <= self.cap:
                    if m == r.all:
                        c.cost = bound
                    keep.append((x, c))
                else:
                    self.rejected += 1
        self.states += len(keep)
        self.memo[t] = keep
        return keep

    def solve(self, domains):
        roots = [c for t in domains for x, c in self.visit(t)]
        check(roots, "no live witness")
        price = min(c.cost for c in roots)
        roots = [c for c in roots if c.cost == price]
        self.pay("verify", self.r.size)

        def first(c):
            return pair(*map(first, c.edges[0])) if c.edges else (c.mask,)
        champion = first(roots[0])
        check(self.r.price(champion) == price, "bad chart return")
        return roots, price, champion


def trace(roots):
    ids, lines = {}, []

    def store(c):
        if c not in ids:
            edges = [(store(a), store(b)) for a, b in c.edges]
            ids[c] = len(lines)+1
            lines.append((ids[c], c.mask, c.count, ",".join(f"{i}/{j}" for i, j in edges) or "-"))
        return ids[c]
    heads = [store(r) for r in roots]
    return lines, ",".join(map(str, heads))


def expand(lines, heads, expected):
    """Independently unfold only the reachable DAG, including every tie."""
    check(expected > 0, "empty span")
    trees, referenced = {}, set()
    for j, mask, count, edges in lines:
        check(j == len(trees)+1 and count > 0, "missing or duplicated node")
        check(mask > 0 and mask & expected == mask, "node outside span")
        if edges == "-":
            check(mask.bit_count() == 1, "invalid named leaf")
            values = [(mask,)]
        else:
            values = []
            for edge in edges.split(","):
                a, b = map(int, edge.split("/"))
                check(a in trees and b in trees, "unknown or forward edge")
                x, y = trees[a][0][0], trees[b][0][0]
                check(not x & y and x | y == mask, "invalid named split")
                referenced.update((a, b))
                values.extend(pair(t, u) for t, u in product(trees[a], trees[b]))
        check(count == len(values) == len(set(values)) and all(t[0] == mask for t in values),
              "invalid production multiplicity")
        trees[j] = values
    roots = list(map(int, heads.split(",")))
    check(len(roots) == len(set(roots)) and set(roots) == trees.keys()-referenced and
          all(trees[j][0][0] == expected for j in roots), "incomplete or orphaned root")
    winners = [t for j in roots for t in trees[j]]
    check(len(set(winners)) == len(winners), "overlapping roots")
    return set(winners)


def run(w, data):
    w.mkdir()
    main = w.parent/"walk"
    baseline = {(a["region"], int(a["slot"])): a for a in rows(main/"turns.tsv")
                if a["policy"] == "bp" and int(a["slot"]) <= 6}
    report, dag, grades = [], [], []
    for r in regions(data):
        runs, audits = {}, {}
        # Compute each prefix once and charge each use separately.
        engine = Engine(r, False)
        recorder = Recorder(r)
        engine.boards = dict.fromkeys("PBG", recorder)
        for slot, op in enumerate("-PBGPBG"):
            if slot:
                recorder.operation = op
                _, now = engine.execute(op)
                receipt = baseline[r.name, slot]
                check((now.score, now.lower, now.known, engine.meter.total()) ==
                      tuple(int(receipt[k]) for k in ("score", "lower", "known", "spent")),
                      "prefix divergence")
            if slot not in (0, 1, 6):
                continue
            x = engine.read()
            prefix = engine.meter.total()
            for arm in (("start",) if slot == 0 else ("physical",) if slot == 1 else ("shared", "uncut")):
                pending, completed = [(r.all,)], []
                if arm == "shared":
                    pending = sorted(t for floor, neg, t in engine.proof.queue if floor <= x.score)
                    completed = sorted(t for t, p in recorder.done.items() if p == x.score)
                    check(sum(volume(t) for t in pending)+len(completed) == x.upper, "lost proof cover")
                active = pending+completed
                chart = Chart(r, x.score, MAXIMUM*r.quota-prefix)
                status, result = "refused", ("-", "-", "-", "-", "-", "-")
                try:
                    roots, price, tree = chart.solve(active)
                    lines, heads = trace(roots)
                    count = sum(c.count for c in roots)
                    status = "complete"
                    result = (price, count, len(lines), sum(v[3].count("/") for v in lines),
                              heads, encode(tree))
                    dag.extend((r.name, arm, *fields) for fields in lines)
                    audits[arm] = lines, heads, tree
                except Refusal:
                    pass
                total = prefix+chart.meter.total()
                report.append((r.name, arm, prefix, x.score, x.lower, x.known, len(pending), len(completed),
                               len(active), *(chart.meter[k] for k in COST.split()), total,
                               chart.states, chart.rejected, status, *result))
                runs[arm] = status, total, result
                print(r.name, arm, status, total, *result[:2], flush=True)

        # The oracle and symbolic audit are unavailable to each scheduling decision.
        truth = next(a for a in rows(main/"u30-oracle.tsv") if a["region"] == r.name)
        known = None
        for arm, (lines, heads, tree) in audits.items():
            price, count = runs[arm][2][:2]
            check((price, count) == (int(truth["best"]), int(truth["optima"])), "wrong exact count")
            family = expand(lines, heads, r.all)
            check(tree in family and r.full(tree) == price and len(family) == count and
                  all(r.price(t) == price for t in family), "incorrect physical family")
            check(known is None or known == family, "different optimal names")
            known = family
        for arm, (status, total, result) in runs.items():
            for limit in (6, 18, 54, MAXIMUM):
                grades.append((limit, arm, int(status == "complete" and total <= limit*r.quota)))
    table(w/"u30-suffix.tsv", HEAD, report)
    table(w/"dag.tsv", "region arm node mask count edges", dag)
    won = Counter((k, a) for k, a, v in grades if v)
    table(w/"u30-suffix-summary.tsv", "allowances arm certified",
          ((k, a, won[k, a]) for k in (6, 18, 54, MAXIMUM) for a in ARMS))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    args = p.parse_args()
    check(sha256((args.out.parent/"suffix.txt").read_bytes()).hexdigest() == LOCK, "changed study")
    run(args.out, args.data)
