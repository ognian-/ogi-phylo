"""Generate candidate nonnegative prices. All numerical output is rechecked as integers."""
from collections import Counter
import math
import os

from a19_repack import ARCHIVES, check, table
from a19_repack_rows import Bank, Conditions, DEN, CAP, LEVELS, PairProofs, domains, pack, terms

os.environ["OPENBLAS_NUM_THREADS"] = os.environ["OMP_NUM_THREADS"] = "1"


class Fit:
    """A fixed model per menu. Reusing the simplex basis never authorizes a price."""
    def __init__(self, bank, level, rows=None):
        # Only the optional generator needs a numerical solver.
        from scipy.optimize._highspy._core import _Highs, HighsModelStatus, HighsStatus
        self.bank = bank
        self.optimal = HighsModelStatus.kOptimal
        self.infeasible = HighsModelStatus.kInfeasible
        self.ok = HighsStatus.kOk
        self.h = h = _Highs()
        self.cols = {i: k for k, i in enumerate(bank.copies)}
        self.sites = list(self.cols)
        self.base = bank.rows[:bank.limit[level]] if rows is None else rows
        self.size = len(self.base)
        self.rows = []
        self.moves = None
        self.pivots = 0
        self.calls = 0
        self.raised = set()
        self.lo, self.hi = {}, set()
        for flag, value in (("output_flag", False), ("threads", 1), ("parallel", "off"),
                            ("solver", "simplex"), ("presolve", "off")):
            check(h.setOptionValue(flag, value) == self.ok, flag)
        n = len(self.cols)
        check(h.addCols(n, list(bank.copies.values()), [0]*n, [math.inf]*n, 0, [], [], []) == self.ok, "LP columns")
        self.add(self.base)

    def add(self, rows):
        start, ind, val, rhs = [], [], [], []
        for a, b in rows:
            start.append(len(ind))
            rhs.append(b)
            for i, c in a:
                ind.append(self.cols[i])
                val.append(c)
        check(self.h.addRows(len(rows), rhs, [math.inf]*len(rows), len(ind), start, ind, val) == self.ok, "LP rows")
        self.rows.extend(rows)

    def fit(self, conditions):
        h = self.h
        old = self.raised
        new = {i for i in conditions.raised if i < self.size}
        for j in sorted(old ^ new):
            check(h.changeRowBounds(j, self.rows[j][1]+int(j in new), math.inf) == self.ok, "row bound")
        self.raised = new
        for i in sorted(self.lo.keys() | self.hi | conditions.perfect | conditions.paid.keys()):
            v = conditions.paid.get(i, 0)
            if self.lo.get(i, 0) != v or (i in self.hi) != (i in conditions.perfect):
                ub = 0 if i in conditions.perfect else math.inf
                check(h.changeColBounds(self.cols[i], v, ub) == self.ok, "variable bound")
        self.lo, self.hi = conditions.paid, conditions.perfect
        check(h.run() == self.ok, "LP feasibility")
        self.calls += 1
        self.moves = h.getInfo().simplex_iteration_count
        self.pivots += self.moves
        if h.getModelStatus() == self.optimal:
            values = h.getSolution()
            self.point = dict(zip(self.cols, values.col_value))
            weights = {j: round(y*DEN) for j, y in enumerate(values.row_dual)
                       if round(y*DEN) > 0 and (j >= self.size or self.rows[j][1] > 0 or j in new)}
            if len(self.rows) > self.size:
                check(self.size == len(self.bank.rows), "cuts require a full dictionary")
        else:
            check(h.getModelStatus() == self.infeasible, "pricing failure")
            j = next(j for j, (a, b) in enumerate(self.rows)
                     if b+int(j in new) > 0 and all(i in self.hi for i, c in a if c > 0))
            weights = {j: (CAP+1)*DEN}
        numerator, denominator = pack(self.bank, conditions, weights, self.rows[self.size:])
        return numerator, denominator, weights


def baseline(bank, root, limit=None):
    data = domains(bank, root)
    bank.export(root)
    fits = {level: Fit(bank, level) for level in LEVELS}
    pools = [PairProofs(bank, method) for method in ("minimum", "deletion")]
    usage, prices, calls, selected = [], [], Counter(), {}
    attempts = Counter()
    for step, key in enumerate(sorted(data, key=lambda x: (-data[x][2], x)), 1):
        need, ban, mass, cells = data[key]
        cond = Conditions(bank, need, ban)
        cond.strengthen()
        for q in cond.pairs:
            usage.append((*key, *q, *(pool.prove(q, need, ban) for pool in pools)))
        for level, fit in fits.items():
            # The first 64 heaviest domains receive every arm. For the
            # remainder only the unresolved cases need a larger LP.
            if step > 64 and key in selected:
                continue
            num, den, weights = fit.fit(cond)
            closed = num > CAP*den
            prices.append((*key, level, num, den, int(closed), fit.moves, terms(weights)))
            attempts[level] += 1
            if closed and key not in selected:
                calls[level] += 1
                selected[key] = mass
        if step % 100 == 0 or step in (1, 16, 64):
            print(step, attempts, calls, sum(selected.values())/sum(r[2] for r in data.values()), flush=True)
        if limit and step == limit:
            break
    table(root / "pair-use.tsv", "box piece i j minimum deletion", usage)
    table(root / "prices.tsv", "box piece level numerator denominator strict pivots packing", prices)
    table(root / "d10-repack-cores.tsv", "method proofs reuse probes inspected_options recursion_or_deletion "
          "literals widest", (pool.export(root) for pool in pools))
    print("solves", attempts, "first strict", calls, "fraction closed", sum(selected.values())/sum(r[2] for r in data.values()),
          "pivots", {level: fit.pivots for level, fit in fits.items()}, flush=True)


if __name__ == "__main__":
    import argparse
    from pathlib import Path
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("run", type=Path)
    args.add_argument("--data", type=Path, default=ARCHIVES)
    a = args.parse_args()
    baseline(Bank(a.data), a.run)
