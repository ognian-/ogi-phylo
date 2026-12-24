"""Carry unresolved d10 boxes across returns from physical site separation.

The two arms accept the same monotonically growing bank. No reused dual
ever needs a coefficient on an appended row. The terminal is an integer
allocation, never an incumbent. The only waiver is a complete partition.
"""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
import tempfile

from a19_repack_rows import terms, parse_terms, CAP, DEN
from a20_separate import UNIT, verify_primal
from a27_modes_base import current
from a27_soft import strengthen
from a28_cut_branch import Memory, stream
from a28_cut_display import Proposer, choice, prove, PROOF
from a28_cut_support import Support, CUT
from a28_tight import install, verify_rows
from campaign import table
from optimal import check
from u29_cycle import propose
from u29_exchange import A28, rows
from u29_hub import certificate
from u29_return import signed

A29 = "larch3-A29-B29.mhdFDpuN"
PANEL = ((502, 12), (1451, 4), (1211, 4))
NEXT = ((1241, 2), (1475, 2), (1155, 2), (163, 2), (891, 2))
NODES = 1023
RESULT = ("rank box piece path wave arm rows carried recheck invalid spent pivots "
          "splits closed total_closed open pending point complete")
QUARTET = "hub i j tight cases base bound terms rhs"


def physical(s, vector):
    return {i: vector.get(j, 0) for j, i in enumerate(s.b.copies)}


def tight(g, x):
    return tuple(sorted(j for j, opts in g.options.items() if 0 not in opts and
                        sum(x[i]*c for i, c in g.a.event(j)[0]) == g.a.event(j)[1]))


def separate(g, s, vector, pressure, rank, wave, history, steps, details):
    x = physical(s, vector)
    point = {i: v*UNIT for i, v in x.items() if v}
    verify_primal(s.b, s.c, terms(point), [s.cuts[j] for j in sorted(s.active)])
    new = []
    for row, tag in g.discover(point):
        if sum(x[i]*v for i, v in row[0]) < row[1]:
            item = (rank, wave, *tag)
            check(g.replay(dict(zip(CUT.split(), map(str, item), strict=True))) == row, "bad support")
            history.append(item)
            new.append(row)
    if new:
        return new
    ids = tight(g, x)
    if not ids:
        return []
    for hub, i, j in propose(g, ids, x, pressure):
        log = []
        z = certificate(g, x, ids, hub, i, j, log)
        check(z, "unconfirmed quartet")
        details.extend((rank, wave, *r) for r in log)
        steps.append((rank, wave, *z))
        new.append((tuple(parse_terms(z[-2]).items()), z[-1]))
    return new


def bridge(g, s, old, src):
    """Relicense the 48 existing inequalities on the very same parent."""
    bank = [g.replay(r) for r in rows(old/"bridge/cuts.tsv") if int(r["rank"]) == 502]
    check(len(bank) == 30, "bridge mismatch")
    initial = next(r["vector"] for r in rows(old/"bridge/points.tsv")
                   if r["rank"] == "502" and r["wave"] == "2")
    points = [initial, rows(src/"hub/point.tsv")[0]["vector"]]
    points.extend(r["vector"] for r in rows(src/"cycle/points.tsv"))
    for wave, point in enumerate(points[:-1]):
        x = physical(s, parse_terms(point))
        for r in rows(src/"cycle/support.tsv"):
            if int(r["wave"]) == wave:
                bank.append(g.replay(r))
        for r in rows(src/"hub/u29-hub.tsv" if not wave else src/"cycle/quartets.tsv"):
            if int(r.get("wave", 0)) != wave:
                continue
            ids = tuple(map(int, r["tight"].split(",")))
            check(set(ids) <= set(tight(g, x)), "old premises not tight")
            z = certificate(g, x, ids, *(int(r[k]) for k in ("hub", "i", "j")), [])
            check(z and tuple(map(str, z)) == tuple(r[k] for k in QUARTET.split()), "bridge quartet")
            bank.append((tuple(parse_terms(z[-2]).items()), z[-1]))
    check(len(set(bank)) == len(bank) == 48, "different starting price bank")
    return bank, points[-1]


class Cover:
    def __init__(self, p):
        self.stack = [("0", p.bounds)]
        self.terminal = None
        self.closed = self.splits = 0

    def valid(self, p, vector):
        return all(sum(vector.get(j, 0)*a for j, a in row) >= low for row, low in p.rows)

    def visit(self, s, p, prior, rank, wave, arm, nrows, fit, prices, points, limit):
        site = dict(enumerate(s.b.copies))
        cost = [s.b.copies.get(site.get(j), 0) for j in range(len(p.bounds))]
        marks = set(p.bits.values())
        carry = self.closed
        recheck = int(self.terminal is not None)
        if recheck and not self.valid(p, self.terminal):
            self.terminal = None
        invalid = recheck*int(self.terminal is None)
        spent = pivots = splits = closed = 0
        if fit and self.terminal is None:
            solver = Proposer(p, cost)
        while self.stack and spent < limit and self.terminal is None:
            branch, box = self.stack.pop()
            head = (wave, arm, rank, *s.k, branch)
            if fit:
                x, it, dual = solver.solve(box)
                value = prove(s.b.base, cost, p.rows, box, dual)
                j, k = (-1, 0) if value > CAP*DEN else choice(x, box, site, prior, marks)
                prices.writerow((*head, j, k, it, value, terms(dual)))
            else:
                r = next(prices)
                check(tuple(r.values())[:7] == tuple(map(str, head)), "foreign price")
                j, k, it, value = (int(r[t]) for t in ("variable", "cut", "pivots", "price"))
                check(value == prove(s.b.base, cost, p.rows, box, parse_terms(r["dual"])), "bad dual")
            check(it >= 0, "negative pivots")
            spent += 1
            pivots += it
            if value > CAP*DEN:
                check((j, k) == (-1, 0), "unnecessary split")
                closed += 1
            elif j < 0:
                check((j, k) == (-1, 0), "noncanonical terminal")
                if fit:
                    raw = terms({t: round(v) for t, v in enumerate(x) if round(v)})
                    points.writerow((*head, raw))
                else:
                    r = next(points)
                    check(tuple(r.values())[:7] == tuple(map(str, head)), "misplaced terminal")
                    raw = r["vector"]
                v = parse_terms(raw)
                check(all(0 <= t < len(box) for t in v) and
                      all(a <= v.get(t, 0) <= b for t, (a, b) in enumerate(box)), "point outside box")
                check(self.valid(p, v) and s.b.base+sum(cost[t]*v[t] for t in v) <= CAP, "infeasible point")
                self.terminal = v
                self.stack.append((branch, box))
            else:
                check(j < len(box) and box[j][0] <= k < box[j][1], "foreign split")
                lo, hi = box[j]
                left, right = box.copy(), box.copy()
                left[j], right[j] = (lo, k), (k+1, hi)
                self.stack.extend(((branch+"R", right), (branch+"L", left)))
                splits += 1
        self.closed += closed
        self.splits += splits
        check(len(self.stack)+self.closed == 1+self.splits, "incomplete partition")
        return (rank, *s.k, wave, arm, nrows, carry, recheck, invalid, spent, pivots, splits, closed,
                self.closed, len(self.stack), len(self.stack)-int(self.terminal is not None),
                int(self.terminal is not None), int(not self.stack))


def run(work, data, fit, more=False):
    work.mkdir(exist_ok=not fit)
    old, src = data/A28/"cuts", data/A29/"unified"
    prior = Memory(old/"first/memory.tsv", None)
    with tempfile.TemporaryDirectory() as temp:
        s = current(Path(temp), data)
    install(s.b)
    prices = stream(work/"prices.tsv", "wave arm "+PROOF, fit)
    points = stream(work/"points.tsv", "wave arm rank box piece path branch vector", fit)
    results, history, steps, details, offers = [], [], [], [], []
    for rank, limit in (NEXT if more else PANEL):
        s.setup(rank)
        g = Support(s)
        p, _ = verify_rows(s)
        strengthen(p, g.model, s.b, s.c.need)
        index = {i: j for j, i in enumerate(s.b.copies)}
        bank, pressure, prior_point = [], Counter(), None
        if rank == 502:
            bank, prior_point = bridge(g, s, old, src)
            for r in rows(src/"transfer/witnesses.tsv"):
                if int(r["rank"]) == rank and r["bank"] == "bridge-2":
                    pressure.update({j: max(0, v) for j, v in signed(r["residual"]).items()})
        installed = 0
        retained = Cover(p)
        for wave in range(limit+1):
            for body, rhs in bank[installed:]:
                p.rows.append((tuple((index[i], c) for i, c in body), rhs))
            installed = len(bank)
            arms = {"carry": retained, "cold": Cover(p)} if wave else {"seed": retained}
            for arm, frontier in arms.items():
                result = frontier.visit(s, p, prior, rank, wave, arm, installed, fit, prices, points,
                                        255 if more else NODES)
                print(*result, flush=True)
                results.append(result)
            if not wave and prior_point is not None:
                check(terms(retained.terminal) == prior_point, "failed to restore last U29 vector")
            if wave == limit or any(not f.stack for f in arms.values()):
                check(all(f.terminal is None for f in arms.values()) or wave == limit, "false exclusion")
                break
            tried = set()
            for arm, f in arms.items():
                if f.terminal is None:
                    continue
                q = terms(physical_nonzero(s, f.terminal))
                if q in tried:
                    continue
                tried.add(q)
                fresh = separate(g, s, f.terminal, pressure, rank, wave+1, history, steps, details)
                previous = len(bank)
                for row in fresh:
                    if row not in bank:
                        bank.append(row)
                offers.append((rank, wave, arm, q, len(fresh), len(bank)-previous))
            if len(bank) == installed:
                break
    if not fit:
        check(next(prices, None) is None and next(points, None) is None, "unused prices")
    for name, keys, records in (
            ("u30-leaders" if more else "u30-frontier", RESULT, results),
            ("support", CUT, history),
            ("quartets", "rank wave "+QUARTET, steps),
            ("cases", "rank wave hub i j option need a b center quartet", details),
            ("offers", "rank wave arm physical rows added", offers)):
        path = work/(name+".tsv")
        if fit:
            table(path, keys, records)
        else:
            check(rows(path) == [dict(zip(keys.split(), map(str, row), strict=True))
                                 for row in records], "changed "+name)


def physical_nonzero(s, vector):
    return {k: v for k, v in physical(s, vector).items() if v}


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("data", type=Path)
    p.add_argument("--fit", action="store_true")
    p.add_argument("--leaders", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.fit, args.leaders)
