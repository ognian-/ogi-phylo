"""One-window follow-up. Screen one daughter against a relaxed sibling
and exterior before forming the product of two chart rows.
"""
from argparse import ArgumentParser
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import combine, leaves, soft
from u30_axis import NAME, window
from u30_run import rows
from u30_suffix import Chart, expand, trace
from u30_walk import Engine


class Screen(Chart):
    def __init__(self, r, cap, work):
        super().__init__(r, cap, work)
        self.lower = {b: (s, 0) for b, s in r.tips.items()}
        self.omitted = 0

    def floor(self, m):
        if m not in self.lower:
            self.pay("floor", m.bit_count()-1)
            self.lower[m] = soft(self.r.f, [self.r.tips[b] for b in leaves(m)])
        return self.lower[m]

    def select(self, options, other, above):
        self.pay("context", 1)
        profile, cost = combine(self.r.f, self.floor(other), above)
        self.pay("screen", len(options))
        return [(x, c) for x, c in options if
                c.cost+cost+self.r.offset+self.r.f.join(x, profile)[1] <= self.cap]

    def candidates(self, m, left, right):
        old = len(left)*len(right)
        if old <= len(left)+len(right)+2:
            return left, right
        above = self.outside(m)
        if len(left) <= len(right):
            left = self.select(left, right[0][1].mask, above)
            if len(left) > 1:
                right = self.select(right, left[0][1].mask, above)
        else:
            right = self.select(right, left[0][1].mask, above)
            if len(right) > 1:
                left = self.select(left, right[0][1].mask, above)
        self.omitted += old-len(left)*len(right)
        return left, right


def run(w, data):
    w.mkdir()
    r = window(data, w.parent/"walk")
    e = Engine(r, False)
    _, x = e.execute("P")
    prefix = e.meter.total()
    report, dag, names = [], [], None
    for cls in (Screen, Chart):
        chart = cls(r, x.score, 4096*r.quota-prefix)
        roots, price, tree = chart.solve([(r.all,)])
        lines, heads = trace(roots)
        dag.extend((cls.__name__, *row) for row in lines)
        family = expand(lines, heads, r.all)
        check(tree in family and all(r.full(t) == price for t in family), "wrong graft")
        check(names is None or names == family, "lost winner")
        names = family
        work = "outside floor context screen products checks verify"
        report.append((NAME, cls.__name__, prefix, *(chart.meter[k] for k in work.split()),
                       getattr(chart, "omitted", 0), prefix+chart.meter.total(),
                       chart.states, price, len(names), heads))
        print(*report[-1], flush=True)
    truth = next(t for t in rows(w.parent/"walk/u30-oracle.tsv") if t["region"] == NAME)
    check(int(truth["best"]) == price and int(truth["optima"]) == len(names), "mismatch")
    table(w/"u30-filter.tsv", "region arm prefix "+work+" omitted total states score count roots", report)
    table(w/"dag.tsv", "arm node mask count edges", dag)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("data", type=Path)
    a = p.parse_args()
    run(a.out, a.data)
