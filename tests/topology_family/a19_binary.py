"""Branch on physical clades suggested by fractional prices. Replay requires no optimizer."""
import argparse
from collections import Counter
from decimal import Decimal
from math import prod
from pathlib import Path

from a19_repack import ARCHIVES, check, crosses, masks, parse, records, table
from a19_repack_branch import CHILD, ledger, survivors
from a19_repack_rows import Bank, CAP, Conditions, terms
from a19_repack_check import verify
from joint import allowed


def independent(n, need, ban):
    """Build the immediate containment tree by first enclosing ancestor, then count locally."""
    root = (1 << n) - 1
    check(all(0 < x < root and x.bit_count() > 1 for x in need | ban), "mask out of range")
    if need & ban:
        return 0
    children = {x: [] for x in need | {root}}
    ancestry = [root] * n
    for m in sorted(need, key=int.bit_count, reverse=True):
        tip = (m & -m).bit_length() - 1
        parent = ancestry[tip]
        children[parent].append(m)
        bits = m
        while bits:
            i = (bits & -bits).bit_length() - 1
            if ancestry[i] != parent:
                return 0
            ancestry[i] = m
            bits &= bits-1
    for i, p in enumerate(ancestry):
        children[p].append(1 << i)
    restricted = {x: set() for x in children}
    for mask in ban:
        p = root
        while True:
            parts = children[p]
            inner = next((x for x in parts if mask & x == mask), None)
            if inner is None:
                exact = [i for i, x in enumerate(parts) if mask & x == x]
                if sum(parts[i] for i in exact) == mask:
                    restricted[p].add(sum(1 << i for i in exact))
                break
            p = inner
    return prod(allowed(len(parts), restricted[k]) for k, parts in children.items())


def recount(path):
    total = pieces = 0
    for row in records(path, CHILD.split()):
        calculated = independent(297, parse(row["required"]), parse(row["forbidden"]))
        check(calculated == int(row["mass"]) > 0, "independent count mismatch")
        total += calculated
        pieces += 1
    print(path.name, pieces, f"{Decimal(total):.12g}", flush=True)
    return total


COLUMNS = "box piece path verdict left additions numerator denominator strict pivots packing split"
LEAVES = "binary.tsv"


def available(bank, cond):
    return {i: next(iter(bank.proof.single[i][0])) for i, pat in bank.patterns.items()
            if len(pat) == 2 and i not in cond.paid and i not in cond.perfect}


def choose(bank, cond, point):
    # A perfect binary site forces the unique rooted split. Prefer a split
    # whose two branches have different consequences on the fractional face.
    binary = available(bank, cond)
    scores = []
    for i, m in binary.items():
        v = point[i]
        if 1e-7 < v < 1-1e-7:
            pressure = v + sum(max(0, 1-point[j]) for j, x in binary.items() if crosses(m, x))
            scores.append((min(pressure, 1-v), min(v, 1-v), -i, m))
    return max(scores)[-1] if scores else 0


class Branch:
    def __init__(self, bank, fit, out, budget):
        self.bank = bank
        self.fit = fit
        self.directory = out
        self.budget = budget
        self.calls = Counter()
        self.leaves = []
        self.visits = []
        if fit is None:
            self.input = records(out / "nodes.tsv", COLUMNS.split())

    def visit(self, addr, need, ban):
        self.calls["nodes"] += 1
        _, outcome, updated, left = self.bank.screen.close(need, ban, True)
        head = (*addr, outcome, left, masks(updated-need))
        stop = outcome in ("cross", "debit")
        if not stop:
            cond = Conditions(self.bank, updated, ban)
            cond.strengthen()
            self.calls["solves"] += 1
        if self.fit is None:
            row = next(self.input)
            check(list(row.values())[:6] == list(map(str, head)), "changed signed branch")
            if stop:
                check(list(row.values())[6:] == ["0", "0", "1", "0", "-", "-"], "spurious graph price")
            else:
                stop = verify(self.bank, cond, row, len(self.bank.rows))
            check(int(row["pivots"]) >= 0, "negative pivot count")
            self.calls["pivots"] += int(row["pivots"])
            pivot = int(row["split"], 16) if row["split"] != "-" else 0
            check(row["split"] == (f"{pivot:x}" if pivot else "-"), "noncanonical split")
            check(not (pivot and stop), "split a closed child")
        else:
            num = den = steps = pivot = 0
            w = {}
            if not stop:
                num, den, w = self.fit.fit(cond)
                steps = self.fit.moves
                self.calls["pivots"] += steps
                stop = num > CAP*den
                if not stop and self.used < self.budget:
                    pivot = choose(self.bank, cond, self.fit.point)
            self.visits.append((*head, num, den, int(stop), steps, terms(w), f"{pivot:x}" if pivot else "-"))
        if stop:
            self.calls["closed"] += 1
            return
        if pivot:
            check(self.used < self.budget and pivot in available(self.bank, cond).values(),
                  "unavailable split or exhausted parent budget")
            check(pivot not in updated | ban and 0 < pivot < (1 << self.bank.proof.n)-1 and
                  pivot.bit_count() > 1 and not any(crosses(pivot, x) for x in updated), "illegal split")
            self.used += 1
            self.calls["splits"] += 1
            self.visit((*addr[:2], addr[2]+"Y"), updated | {pivot}, ban)
            self.visit((*addr[:2], addr[2]+"N"), updated, ban | {pivot})
        else:
            mass, cells = self.bank.proof.size(updated, ban)
            check(independent(self.bank.proof.n, updated, ban) == mass, "residual count")
            if mass:
                self.leaves.append((*addr, mass, cells, masks(updated), masks(ban)))
            else:
                self.calls["empty"] += 1

    def evaluate(self, panel):
        for j, key in enumerate(sorted(panel, key=lambda x: (-panel[x][2], x)), 1):
            need, ban, _, _ = panel[key]
            self.used = 0
            self.visit(key, need, ban)
            if j % 10 == 0:
                print(j, self.calls, len(self.leaves), flush=True)
        if self.fit is None:
            check(next(self.input, None) is None, "trailing nodes")
            expected = [list(map(str, x)) for x in self.leaves]
            check([list(r.values()) for r in records(self.directory / LEAVES, CHILD.split())] == expected, "changed leaves")
        else:
            table(self.directory / "nodes.tsv", COLUMNS, self.visits)
            table(self.directory / LEAVES, CHILD, self.leaves)
        mass = sum(v[3] for v in self.leaves)
        peak = max((v[4] for v in self.leaves), default=0)
        incoming = sum(v[2] for v in panel.values())
        check(mass <= incoming and self.calls["nodes"] == len(panel)+2*self.calls["splits"], "missing children")
        print(self.calls, len(self.leaves), mass/incoming, flush=True)
        if self.fit is None:
            table(self.directory / "d10-binary.tsv", "parents nodes solves pivots splits closed empty residual mass max_cells",
                  [(len(panel), *(self.calls[tag] for tag in "nodes solves pivots splits closed empty".split()),
                    len(self.leaves), mass, peak)])


def meet(bank, directory, source, wave):
    # Both certified partitions live in the same fixed47 parent domains.
    # Their intersection is disjoint even if more than one price explains
    # a deletion. Every binary leaf carries the complete signed ancestry.
    panel = ledger(source, wave)
    bounds = Counter()
    products, opened = [], {}
    counts = Counter()
    for r in records(directory / LEAVES, CHILD.split()):
        key = int(r["box"]), int(r["piece"])
        need, ban = parse(r["required"]), parse(r["forbidden"])
        mass = 0
        for address, (required, forbidden, incoming, _) in panel.items():
            if address[:2] != key:
                continue
            counts["pairs"] += 1
            q, v = need | required, ban | forbidden
            if (q & v or any(crosses(x, y) for x in need-required for y in required-need)):
                continue
            counts["compatible"] += 1
            value, cells = bank.proof.size(q, v)
            check(independent(bank.proof.n, q, v) == value, "product count mismatch")
            mass += value
            bounds[address] += value
            if value:
                tag = (*key, r["path"] + "/" + address[2])
                check(tag not in opened, "product address collision")
                opened[tag] = q, v, value, cells
                products.append((*tag, value, cells, masks(q), masks(v)))
        check(mass <= int(r["mass"]), "intersection gained binary mass")
    check(all(bounds[addr] <= panel[addr][2] for addr in panel), "intersection gained branch mass")
    table(directory / "products.tsv", CHILD, products)
    new = sum(bounds.values())
    old = sum(v[2] for v in panel.values())
    table(directory / "d10-products.tsv", "wave pieces pairs compatible nonempty incoming mass max_cells",
          [(wave, len(panel), counts["pairs"], counts["compatible"], len(opened), old, new,
            max((v[3] for v in opened.values()), default=0))])
    print("meet", counts, len(opened), new/old, flush=True)
    return opened



def mutations(bank, out, panel, budget):
    """Challenge the first decision of the published 56-parent run."""
    first = next(records(out / "nodes.tsv", COLUMNS.split()))
    addr = int(first["box"]), int(first["piece"]), first["path"]
    need, ban = panel[addr][:2]
    tests = [({"path": "moved"}, budget), ({"numerator": "0"}, budget),
             ({"split": "1"}, budget), ({"pivots": "-1"}, budget), ({}, 0)]
    for edit, limit in tests:
        trial = Branch(bank, None, out, limit)
        trial.input = iter([first | edit])
        trial.used = 0
        try:
            trial.visit(addr, need, ban)
        except AssertionError:
            continue
        raise AssertionError(f"mutation accepted {edit} at budget {limit}")
    print("Rejected", len(tests), "binary replay mutations")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prices", type=Path)
    parser.add_argument("out", type=Path, nargs="?")
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--wave", type=int, default=0)
    parser.add_argument("--budget", type=int, default=16)
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--meet", type=Path)
    parser.add_argument("--recount", action="store_true")
    args = parser.parse_args()
    check(0 <= args.budget <= 180, "invalid split budget")
    if args.recount:
        recount(args.prices / f"leaves-{args.wave}.tsv")
        return
    bank = Bank(args.data)
    if args.meet:
        panel = meet(bank, args.meet, args.prices, args.wave)
        if args.out is None:
            return
    else:
        panel = ledger(args.prices, args.wave) if args.wave else survivors(bank, args.prices)
    if args.verify:
        opt = None
        if not args.wave and not args.meet:
            mutations(bank, args.out, panel, args.budget)
    else:
        from a19_repack_fit import Fit
        opt = Fit(bank, "trees")
        args.out.mkdir()
    Branch(bank, opt, args.out, args.budget).evaluate(panel)



if __name__ == "__main__":
    main()
