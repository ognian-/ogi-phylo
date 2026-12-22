"""Branch on integer excesses where the projection relaxation is almost strict.

Every leaf records a box-constrained affine price. A signed domain is
excluded only after replay of both children of every split in its proof.
"""
from argparse import ArgumentParser
from collections import Counter
import csv
from fractions import Fraction
from math import floor
from pathlib import Path

from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, CAP, Conditions, DEN, parse_terms, terms
from a20_crossprice import Atlas
from a21_continue import WAVE, groups
from a21_reprice import FIELDS
from a21_support import inequality, prove

BUDGET = 127
PANEL = 16
STEP = "box piece path branch split through pivots numerator strict packing"


def bounds(b, c):
    # The target cap limits every term because all site excesses are nonnegative.
    return {i: (c.paid.get(i, 0), 0 if i in c.perfect else (CAP-b.base)//copies)
            for i, copies in b.copies.items()}


def price(b, rows, box, weights):
    """Minimum of the affine Lagrangian over a box, including negative reduced costs."""
    load = Counter()
    result = DEN*b.base
    for j, v in weights.items():
        check(0 <= j < len(rows) and v > 0, "foreign multiplier")
        body, rhs = rows[j]
        result += rhs*v
        for i, x in body:
            load[i] += x*v
    for i, (low, high) in box.items():
        cost = DEN*b.copies[i]-load[i]
        result += min(low*cost, high*cost)
    return result


def relief(b, rows, box, weights):
    """Independent form, subtracting lower floors before charging excess load."""
    result = DEN*(b.base+sum(b.copies[i]*low for i, (low, _) in box.items()))
    used = Counter()
    for j, multiplier in weights.items():
        check(0 <= j < len(rows) and multiplier > 0, "unpriced index")
        body, rhs = rows[j]
        for i, x in body:
            rhs -= x*box[i][0]
            used[i] += x*multiplier
        result += multiplier*rhs
    for i, total in used.items():
        result -= max(total-DEN*b.copies[i], 0)*(box[i][1]-box[i][0])
    return result


def split_box(box, i, cut):
    check(i in box and box[i][0] <= cut < box[i][1], "non-partitioning split")
    return ({**box, i: (box[i][0], cut)}, {**box, i: (cut+1, box[i][1])})


class Search:
    def __init__(self, b, rows, box):
        from a19_repack_fit import Fit
        self.b = b
        self.f = Fit(b, "trees", rows=rows)
        self.current = {}
        self.rows = rows
        self.update(box)

    def update(self, box):
        f = self.f
        for i, span in box.items():
            if self.current.get(i) != span:
                check(f.h.changeColBounds(f.cols[i], *span) == f.ok, "bound update failed")
        self.current = box

    def choose(self, box, last):
        self.update(box)
        f = self.f
        check(f.h.run() == f.ok, "solver error")
        moves = f.h.getInfo().simplex_iteration_count
        choices = []
        if f.h.getModelStatus() == f.optimal:
            solution = f.h.getSolution()
            w = {j: round(y*DEN) for j, y in enumerate(solution.row_dual) if round(y*DEN) > 0}
            if not last:
                for i, x in zip(f.sites, solution.col_value, strict=True):
                    cut = floor(x)
                    distance = min(x-cut, 1+cut-x)
                    if distance > 1e-7 and box[i][0] <= cut < box[i][1]:
                        choices.append((self.b.copies[i]*distance, i, cut))
        else:
            check(f.h.getModelStatus() == f.infeasible, "unexpected model status")
            # With nonnegative coefficients an infeasible box must fail at
            # its componentwise largest point. Give the failed row a large price.
            index = next(j for j, (body, rhs) in enumerate(self.rows)
                         if sum(box[i][1]*x for i, x in body) < rhs)
            w = {index: DEN*(CAP+1)}
        num = price(self.b, self.rows, box, w)
        strict = num > CAP*DEN
        i, cut = max(choices)[1:] if choices and not strict else (0, 0)
        return i, cut, moves, num, int(strict), terms(w)


def one(atlas, panel, key, specs, reader, writer):
    b = atlas.b
    c = Conditions(b, *panel[key][:2])
    c.strengthen()
    box = bounds(b, c)
    rows = [(body, rhs+int(j in c.raised)) for j, (body, rhs) in enumerate(b.rows)]
    rows.extend(inequality(atlas, s) for s in specs)
    search = Search(b, rows, box) if writer else None
    stats = Counter()
    checked = set()

    def visit(path, domain):
        if stats["nodes"] == BUDGET:
            return False
        stats["nodes"] += 1
        stats["depth"] = max(stats["depth"], len(path)-1)
        if writer:
            row = search.choose(domain, stats["nodes"] == BUDGET)
            writer.writerow((*key, path, *row))
            site, threshold, pivots, _, strict, _ = row
        else:
            r = next(reader)
            check(list(r.values())[:4] == list(map(str, (*key, path))), "missing branch")
            site, threshold, pivots = (int(r[field]) for field in ("split", "through", "pivots"))
            weights = parse_terms(r["packing"])
            num = relief(b, rows, domain, weights)
            for j in weights:
                if j >= len(b.rows) and j not in checked:
                    prove(atlas, c, specs[j-len(b.rows)])
                    checked.add(j)
            strict = num > CAP*DEN
            check(num == int(r["numerator"]) and int(strict) == int(r["strict"]) and pivots >= 0,
                  "bad conditional price")
        stats["pivots"] += pivots
        if strict or not site:
            check(not site and not threshold, "spurious terminal split")
            stats["strict"] += strict
            return bool(strict)
        left, right = split_box(domain, site, threshold)
        stats["above_zero"] += threshold > 0
        return visit(path+"L", left) and visit(path+"R", right)

    closed = visit("0", box)
    return (*key, *(stats[f] for f in ("nodes", "depth", "above_zero", "strict", "pivots")),
            int(closed), panel[key][2])


def run(root, data, fit, control=False, pairs=False):
    name = "integer-base" if control else "integer-pairs" if pairs else "integer"
    pin(root/"leaves-10.tsv", WAVE)
    panel = ledger(root, 10)
    catalog = groups(root)
    gap = {(int(r["box"]), int(r["piece"]), r["path"]):
           CAP-Fraction(int(r["numerator"]), int(r["denominator"]))
           for r in records(root/"stages.tsv", FIELDS.split()) if r["mode"] == "wide"}
    selected = sorted(catalog, key=lambda x: (gap[x], x))[:PANEL]
    atlas = Atlas(Bank(data))
    path = root/f"{name}-prices.tsv"
    reader = writer = None
    if fit:
        handle = path.open("w")
        writer = csv.writer(handle, delimiter="\t", lineterminator="\n")
        writer.writerow(STEP.split())
    else:
        reader = records(path, STEP.split())
    summary = []
    for k in selected:
        menu = [] if control else catalog[k]
        if pairs:
            menu = [s for s in menu if len(s[2]) == 1]
        row = one(atlas, panel, k, menu, reader, writer)
        print(*row[:-1], flush=True)
        summary.append(row)
    if fit:
        handle.close()
    else:
        check(next(reader, None) is None, "foreign integer step")
        table(root/f"d10-{name}.tsv", "box piece path nodes depth above_zero strict_leaves pivots closed mass",
              summary)
        table(root/f"{name}-excluded.tsv", "box piece path", (r[:3] for r in summary if r[-2]))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    arm = p.add_mutually_exclusive_group()
    arm.add_argument("--pairs", action="store_true")
    arm.add_argument("--control", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.fit, args.control, args.pairs)
