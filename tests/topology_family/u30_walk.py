"""Variable-width P/B/G walk. Use the same atomic semantics as U29.

State belongs to a single trajectory. Observation and estimation can
only see completed transactions and the payment cursor.
"""
from collections import Counter
from fractions import Fraction
import heapq
from itertools import product

from optimal import check
from u29_region import nn, pair, productions, project, replace, splits, unresolved, volume
from u29_walk import Chart, INF, Proof, Reading, Walk


class Frontier(Proof):
    def __init__(self, r):
        self.all = r.all
        self.queue = [(r.lower, -volume((self.all,)), (self.all,))]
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
            if bill.total() + walk.r.size*len(choices) > walk.r.quota:
                break
            heapq.heappop(self.queue)
            self.mass[floor] += negative
            total = 0
            for sub in choices:
                domain = replace(t, sub)
                lb = walk.relax(domain)
                check(lb >= floor, "nonmonotone relaxation")
                bill["proof"] += walk.r.size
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
        check(self.mass.total()+self.done.total() == volume((self.all,)), "unbalanced domains")


class Menu(Chart):
    """The rule snapshot cannot spend proposals arriving during a fill."""

    def step(self, w, b, bill):
        if self.task is None:
            self.start(w, b)
        while self.cursor < len(self.task):
            v, x, y = self.task[self.cursor]
            if self.pairs is None:
                self.pairs = product(self.chart[x].items(), self.chart[y].items())
                self.pos = 0
            cells = self.chart.setdefault(v, {})
            while self.pos < len(self.chart[x])*len(self.chart[y]):
                if bill.total() == w.r.quota:
                    return
                (i, (a, c, t)), (j, (d, e, u)) = next(self.pairs)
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
            self.roots = list(self.chart[w.r.all].items())
            self.pos, self.answer = 0, (INF, 0, None)
            self.cursor += 1
        while self.pos < len(self.roots):
            if bill.total() == w.r.quota:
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
        if bill.total()+w.r.size > w.r.quota:
            return
        score, count, donor = self.answer
        bill["verify"] += w.r.size
        check(w.r.price(donor) == score and all(k in self.pending for k in productions(donor)),
              "invalid return")
        check(self.active <= self.pending and (score < self.score or
              (score == self.score and count >= self.count)), "lost production or winner")
        self.score, self.count, self.donor = self.answer
        self.active, self.version, self.task = self.pending, self.version+1, None
        b.admit(self.donor, self.score)


class Engine(Walk):
    def __init__(self, region, isolated):
        super().__init__(region, isolated)
        self.proof, self.chart = Frontier(region), Menu(region)
        self.active = None
        self.added = []
        self.rules = {}
        self.outside = set()
        self.explicit = set()
        self.count_price = None

    def fork(self):
        raise TypeError("linear paid trajectory, replay to branch")

    def read(self):
        # New witnesses pay for an intersection check only on insertion.
        # With monotonically increasing grammar support only outside trees
        # can move across the boundary at a later installation.
        price = min(b.score for b in self.boards.values())
        if self.count_price != price:
            self.added.clear()
            self.rules.clear()
            self.explicit.clear()
            self.outside.clear()
            self.count_price = price
        for b in self.boards.values():
            if b.score == price:
                for t in b.trees - self.explicit:
                    self.explicit.add(t)
                    self.added.append(t)
                    self.rules[t] = frozenset(productions(t))
                    if not self.rules[t] <= self.chart.active:
                        self.outside.add(t)
        if self.chart.active is not self.active:
            self.active = self.chart.active
            self.outside = {t for t in self.outside if not self.rules[t] <= self.active}
        lower, strict, upper = self.proof.read(price)
        union = (self.chart.count+len(self.outside) if self.chart.score == price
                 else len(self.explicit))
        check(1 <= len(self.explicit) <= union <= upper, "invalid named count")
        return Reading(price, lower, strict, upper, union)

    def physical(self, b, bill):
        # Probe both kinds of returning donor before exhausting local fans.
        guided = []
        if not self.isolated:
            if self.chart.version and self.grammar_donor:
                guided.append(("grammar", self.chart.donor))
            for _, _, domain in heapq.nsmallest(6 if self.proof_donor else 0, self.proof.queue):
                guided.append(("proof", project(b.best, domain)))
        seeds = [("local", b.best), *guided]
        while bill.total()+self.r.size <= self.r.quota:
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
            bill["physical"] += self.r.size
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
        return self.r.quota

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
        check(bill.total() <= self.r.quota, "action overdraft")
        self.clock += 1
        self.meter.update(bill)
        self.visits[k] += 1
        after = self.read()
        check(after.score <= before.score and after.lower >= before.lower and after.upper <= before.upper,
              "nonmonotone proof")
        gain = before.gain(after)
        self.history[k] = (Fraction(gain, max(1, bill.total())), self.clock)
        return bill, after
