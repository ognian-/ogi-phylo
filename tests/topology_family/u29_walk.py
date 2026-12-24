"""Metered, deterministic classical search over one fixed exterior.

Only the action implementation sees character data. The scheduler sees
receipts and estimates. Named trees are immutable. Proof holes represent
disjoint domains and never become grammar members before materialization.
"""
import copy
from collections import Counter
from dataclasses import dataclass
import heapq
from itertools import islice, product

from u29_region import (ALL, N, nn, pair, productions, project, replace,
                        soft, splits, unresolved, volume, leaves, combine)
from optimal import check

QUOTA = 1024
ACTIONS = "PBG"
INF = 10**9


@dataclass(frozen=True)
class Reading:
    score: int
    lower: int
    strict: int
    upper: int
    known: int

    def order(self):
        return (-self.score, self.lower, -self.upper, self.known)

    def gain(self, after):
        # Scheduling proxy only. Score, LB, turnover and ties stay separate
        # in every receipt. Integer bit lengths avoid floating-point ties.
        return (256*(self.score-after.score) + 32*(after.lower-self.lower) +
                4*(self.upper.bit_length()-after.upper.bit_length()) +
                (after.known.bit_length()-self.known.bit_length() if self.score == after.score else 0))


class Board:
    """Concrete, named witnesses at the incumbent only."""
    def __init__(self, r):
        self.score = r.score
        self.trees = {r.start}
        self.best = r.start

    def admit(self, t, price):
        if price < self.score:
            self.trees = set()
            self.score, self.best = price, t
        if price == self.score:
            self.trees.add(t)
            self.best = min(self.best, t)


class Proof:
    def __init__(self, r):
        self.queue = [(r.lower, -volume((ALL,)), (ALL,))]
        self.mass = Counter({r.lower: -self.queue[0][1]})
        self.done = Counter()
        self.version = 0

    def expand(self, walk, b, bill):
        # Commit a whole partition, or leave its parent intact.
        while self.queue and self.queue[0][0] <= b.score:
            floor, negative, t = self.queue[0]
            options = unresolved(t)
            split = max(options, key=lambda x: (x.bit_count(), x))
            choices = splits(split)
            if bill.total() + N*len(choices) > QUOTA:
                break
            heapq.heappop(self.queue)
            self.mass[floor] += negative
            total = 0
            for sub in choices:
                domain = replace(t, sub)
                lb = walk.relax(domain)
                check(lb >= floor, "nonmonotone relaxation")
                bill["proof"] += N
                size = volume(domain)
                total += size
                if size == 1:
                    self.done[lb] += 1
                    b.admit(domain, lb)
                else:
                    heapq.heappush(self.queue, (lb, -size, domain))
                    self.mass[lb] += size
            check(total == -negative, "partition volume lost")
            self.version += 1
        check(self.mass.total()+self.done.total() == volume((ALL,)), "unbalanced domains")

    def read(self, cap):
        lower = min(min(self.done, default=INF), self.queue[0][0] if self.queue else INF)
        strict = sum(n for k, n in self.mass.items() if k < cap)
        check(min(self.done, default=INF) >= cap >= lower, "false certificate")
        return lower, strict, strict+self.mass[cap]+self.done[cap]


class Chart:
    """Exact minimum/count chart for the committed grammar.

    A pending update snapshots the offered rules and its physical donor.
    Repricing pays for all competing transitions including equal prices.
    Until a whole new chart passes verification, the old one remains live.
    """
    def __init__(self, r):
        self.active = frozenset(productions(r.start))
        self.pool = set(self.active)
        self.score, self.count, self.donor = r.score, 1, r.start
        self.version = 0
        self.cursor = 0
        self.task = None
        self.joins = 0

    def start(self, w, board):
        # Also give the isolated grammar a stream of concrete proposals.
        # Probe one NNI fan and an independent two-edge continuation per edge.
        ring = list(nn(board.best))
        seed = self.version
        for j, t in enumerate(ring):
            self.pool.update(productions(t))
            turn = (j+seed) % len(ring)
            u = next(islice(nn(t), turn, None))
            self.pool.update(productions(u))
        # A first work credit for every proposed rule is paid when priced.
        self.pending = frozenset(self.pool)
        self.task = sorted(self.pending)
        self.chart = {i: {m: (0, 1, (i,))} for i, m in w.r.tips.items()}
        self.cursor = self.pos = 0
        self.pairs = None

    def step(self, w, b, bill):
        if self.task is None:
            self.start(w, b)
        while self.cursor < len(self.task):
            v, x, y = self.task[self.cursor]
            if self.pairs is None:
                self.pairs = tuple(product(self.chart[x].items(), self.chart[y].items()))
                self.pos = 0
            cells = self.chart.setdefault(v, {})
            while self.pos < len(self.pairs):
                if bill.total() == QUOTA:
                    return
                (i, (a, c, t)), (j, (d, e, u)) = self.pairs[self.pos]
                self.pos += 1
                bill["chart"] += 1
                self.joins += 1
                m, z = w.r.f.join(i, j)
                cost = a+d+z
                old, count, rep = cells.get(m, (INF, 0, None))
                if cost < old:
                    cells[m] = cost, c*e, pair(t, u)
                elif cost == old:
                    # Count every tied production. Rotate the returning witness.
                    cells[m] = cost, count+c*e, pair(t, u) if self.version % 2 else rep
            self.cursor += 1
            self.pairs = None
        if self.cursor == len(self.task):
            self.roots = list(self.chart[ALL].items())
            self.pos, self.answer = 0, (INF, 0, None)
            self.cursor += 1
        while self.pos < len(self.roots):
            if bill.total() == QUOTA:
                return
            m, (cost, n, tree) = self.roots[self.pos]
            bill["chart"] += 1
            self.pos += 1
            price = cost + w.r.offset + w.r.f.join(m, w.r.above)[1]
            old, k, rep = self.answer
            if price < old:
                self.answer = price, n, tree
            elif price == old:
                self.answer = old, n+k, tree if self.version % 2 else rep
        if bill.total()+N > QUOTA:
            return
        score, count, donor = self.answer
        bill["verify"] += N
        check(w.r.price(donor) == score and all(k in self.pending for k in productions(donor)),
              "invalid return")
        check(self.active <= self.pending and (score < self.score or
              (score == self.score and count >= self.count)), "lost production or winner")
        self.score, self.count, self.donor = self.answer
        self.active, self.version, self.task = self.pending, self.version+1, None
        b.admit(self.donor, self.score)

    def contains(self, t):
        return all(k in self.active for k in productions(t))


class Walk:
    def __init__(self, region, isolated):
        self.r, self.isolated = region, isolated
        self.proof_donor = self.grammar_donor = True
        self.boards = {k: Board(region) for k in ACTIONS} if isolated else dict.fromkeys(ACTIONS, Board(region))
        self.proof, self.chart = Proof(region), Chart(region)
        self.seen = set()
        self.expanded = set()
        self.pending = []
        self.visits, self.meter, self.signals = Counter(), Counter(), Counter()
        self.memo = {}
        self.history = {}
        self.clock = 0

    def fork(self):
        # Immutable trees, rule and profile tuples. Copy each mutable owner
        # explicitly, including the resumable chart and every unpaid offer.
        w = copy.copy(self)
        w.boards = copy.deepcopy(self.boards)
        p = w.proof = copy.copy(self.proof)
        p.queue, p.mass, p.done = self.proof.queue.copy(), p.mass.copy(), self.proof.done.copy()
        c = w.chart = copy.copy(self.chart)
        c.pool = c.pool.copy()
        if c.task is not None:
            c.chart = {m: cells.copy() for m, cells in c.chart.items()}
        for name in ("seen", "expanded", "pending", "visits", "meter", "signals", "memo", "history"):
            setattr(w, name, getattr(self, name).copy())
        return w

    def relax(self, t):
        """Independent site relaxation. Cache hits pay the same as misses."""
        r = self.r

        def visit(k):
            if len(k) == 3:
                return combine(r.f, visit(k[1]), visit(k[2]))
            m = k[0]
            if m in r.tips:
                return r.tips[m], 0
            if m not in self.memo:
                self.memo[m] = soft(r.f, tuple(r.tips[i] for i in leaves(m)))
            return self.memo[m]
        return combine(r.f, visit(t), (r.above, r.offset))[1]

    def read(self):
        cap = min(b.score for b in self.boards.values())
        witnesses = set().union(*(b.trees for b in self.boards.values() if b.score == cap))
        lower, strict, upper = self.proof.read(cap)
        union = len(witnesses)
        if cap == self.chart.score:
            union += self.chart.count-sum(self.chart.contains(t) for t in witnesses)
        check(1 <= len(witnesses) <= union <= upper, "invalid named count")
        return Reading(cap, lower, strict, upper, union)

    def physical(self, b, bill):
        # Probe both kinds of returning donor before exhausting local fans.
        guided = []
        if not self.isolated:
            if self.chart.version and self.grammar_donor:
                guided.append(("grammar", self.chart.donor))
            for _, _, domain in heapq.nsmallest(6 if self.proof_donor else 0, self.proof.queue):
                guided.append(("proof", project(b.best, domain)))
        seeds = [("local", b.best), *guided]
        while bill.total()+N <= QUOTA:
            if not self.pending:
                while seeds and seeds[0][1] in self.expanded:
                    seeds.pop(0)
                if seeds:
                    origin, t = seeds.pop(0)
                else:
                    untried = b.trees - self.expanded
                    if not untried:
                        break
                    origin, t = "tie", min(untried)
                self.expanded.add(t)
                self.pending = [(origin, u) for u in (t, *nn(t))]
            origin, t = self.pending.pop()
            if t in self.seen:
                continue
            self.seen.add(t)
            bill["physical"] += N
            score = self.r.price(t)
            self.signals[origin] += 1
            self.signals[origin+"_gain"] += max(0, b.score-score)
            if not self.isolated:
                self.chart.pool.update(productions(t))
            b.admit(t, score)

    def estimate(self, k):
        if k == "B":
            if not self.proof.queue or self.proof.queue[0][0] > self.boards[k].score:
                return 0
        if k == "P" and self.isolated and not self.pending and self.boards[k].trees <= self.expanded:
            return 0
        return QUOTA

    def execute(self, k):
        before = self.read()
        b = self.boards[k]
        bill = Counter()
        if k == "P":
            self.physical(b, bill)
        elif k == "B":
            self.proof.expand(self, b, bill)
        else:
            check(k == "G", "unknown action")
            self.chart.step(self, b, bill)
        if not self.isolated:
            self.chart.pool.update(productions(b.best))
        check(bill.total() <= QUOTA, "action overdraft")
        self.clock += 1
        self.meter.update(bill)
        self.visits[k] += 1
        after = self.read()
        check(after.score <= before.score and after.lower >= before.lower and after.upper <= before.upper,
              "nonmonotone proof")
        gain = before.gain(after)
        self.history[k] = (gain*QUOTA//max(1, bill.total()), self.clock)
        return bill, after
