"""Refine unresolved d10 cells by disjoint first-present branches, checking every trial."""
import argparse
from collections import Counter
import csv
from pathlib import Path

from a19_repack import ARCHIVES, check, crosses, count, masks, parse, records, table
from a19_repack_rows import Bank, CAP, Conditions, terms, parse_terms, domains
from a19_repack_check import verify


TRIAL = ("box piece path question present absent pressure left additions numerator denominator "
         "strict pivots packing")
CHILD = "box piece path mass max_cells required forbidden"


def survivors(bank, run):
    data = domains(bank, run)
    return {(i, j, "0"): data[i, j] for r in records(run / "closed.tsv")
            if r["first_price"] == "-" for i, j in [(int(r["box"]), int(r["piece"]))]}


def ledger(run, wave):
    return {(int(r["box"]), int(r["piece"]), r["path"]):
            (parse(r["required"]), parse(r["forbidden"]), int(r["mass"]), int(r["max_cells"]))
            for r in records(run / f"leaves-{wave}.tsv", CHILD.split())}


class Queue:
    def __init__(self, bank, run, fit, wave):
        self.bank = bank
        self.fit = fit
        self.targets = sorted({x for s in bank.copies for g in bank.proof.single[s] for x in g})
        self.calls = Counter()
        self.pivots = self.marginals = 0
        self.run = run
        self.wave = wave
        path = run / f"trials-{wave}.tsv"
        if fit is not None:
            self.out = path.open("w", newline="")
            self.writer = csv.writer(self.out, delimiter="\t", lineterminator="\n")
            self.writer.writerow(TRIAL.split())
        else:
            self.log = records(path, TRIAL.split())

    def strengthen(self, cond, weights=None):
        """A child search may add domain-specific rows before pricing and replay."""
        cond.strengthen(weights)

    def trial(self, key, initial, test, yes, no):
        bank = self.bank
        need, ban = initial
        n, out, updated, left = bank.screen.close(need | yes, ban | no, True)
        head = (*key, test, masks(yes), masks(no), out, left, masks(updated-need-yes))
        self.calls[test] += 1
        strict = out in ("debit", "cross")
        if not strict:
            cond = Conditions(bank, updated, ban | no)
        if self.fit is not None:
            if strict:
                self.writer.writerow((*head, 0, 0, 1, 0, "-"))
            else:
                self.strengthen(cond)
                num, den, weights = self.fit.fit(cond)
                strict = num > CAP*den
                self.writer.writerow((*head, num, den, int(strict), self.fit.moves, terms(weights)))
                self.pivots += self.fit.moves
        else:
            row = next(self.log)
            check(list(row.values())[:len(head)] == list(map(str, head)), "wrong post-split domain or pressure")
            if strict:
                check(list(row.values())[-5:] == ["0", "0", "1", "0", "-"], "spurious graph price")
            else:
                self.strengthen(cond, parse_terms(row["packing"]))
                strict = verify(bank, cond, row, len(bank.rows))
                self.pivots += int(row["pivots"])
        self.calls["strict"] += strict
        return strict, updated

    def refine(self, key, source):
        p = self.bank.proof
        need, ban, mass, peak = source
        order = []
        for x in self.targets:
            if x in ban or x in need or any(crosses(x, t) for t in need):
                continue
            marginal = count(p.n, need | {x}, ban)
            self.marginals += 1
            if 0 < marginal < mass:
                order.append((marginal, x))
        order = [x for _, x in sorted(order)]

        def omit(test, candidates):
            return self.trial(key, (need, ban), test, set(), set(candidates))[0]

        if not order or not omit("full", order):
            return {key: source}
        lo, hi = 0, len(order)
        while hi-lo > 1:
            mid = (lo+hi)//2
            if omit("prefix", order[:mid]):
                hi = mid
            else:
                lo = mid
        # The current all-absent case has a strict receipt at every step.
        # Failure never authorizes deleting a literal. Divide expensive
        # ranges first to leave a cheap, possibly nonminimal disjunction.
        active = set(order[:hi])

        def trim(a, b):
            if a >= b:
                return
            candidate = active.difference(order[a:b])
            if omit("trim", candidate):
                active.difference_update(order[a:b])
            elif b-a > 1:
                mid = (a+b)//2
                trim(mid, b)
                trim(a, mid)

        trim(0, hi-1)
        leaves = {}
        skip = frozenset()
        for index, x in enumerate(t for t in order if t in active):
            child = (*key[:2], f"{key[2]}.{index}")
            # Empty events are exhaustive omissions at zero cost.
            if count(p.n, need | {x}, ban | skip):
                strict, updated = self.trial(key, (need, ban), "first", {x}, skip)
                if not strict:
                    m, c = p.size(updated, ban | skip)
                    if m:
                        leaves[child] = (updated, ban | skip, m, c)
            skip |= {x}
        check(sum(v[2] for v in leaves.values()) <= mass, "larger refinement")
        return leaves

    def process(self, panel, limit):
        ordered = sorted(panel, key=lambda x: (-panel[x][2], x))
        if limit:
            ordered = ordered[:limit]
        updated = dict(panel)
        for i, key in enumerate(ordered, 1):
            replacement = self.refine(key, updated.pop(key))
            check(not updated.keys() & replacement.keys(), "address collision")
            updated.update(replacement)
            if i % 20 == 0:
                print(self.wave, i, self.calls, len(updated), flush=True)
        path = self.run / f"leaves-{self.wave}.tsv"
        if self.fit is not None:
            self.out.close()
            table(path, CHILD, ((*k, m, c, masks(need), masks(ban))
                               for k, (need, ban, m, c) in sorted(updated.items())))
        else:
            check(next(self.log, None) is None, "foreign test")
            check(sum(1 for _ in records(path)) == len(updated) and ledger(self.run, self.wave) == updated,
                  "incomplete or changed refinement")
        total = sum(v[2] for v in updated.values())
        previous = sum(v[2] for v in panel.values())
        peak = max((v[3] for v in updated.values()), default=0)
        stat = (self.wave, len(panel), len(ordered), self.marginals,
                *(self.calls[t] for t in ("full", "prefix", "trim", "first", "strict")), self.pivots,
                len(updated), f"{total/previous:.12g}" if previous else "-", peak, total)
        print(*stat[:-1], flush=True)
        return updated, stat


def driver(bank, root, fit, waves):
    panel = survivors(bank, root)
    check(len(panel) == 56, "changed bank panel")
    report = []
    for i, limit in enumerate(waves, 1):
        # Wave three was a follow-up after the initial two waves. Start
        # it with a fresh proposal basis to match that experiment.
        if i == 3 and fit is not None:
            fit = type(fit)(bank, "trees")
        panel, row = Queue(bank, root, fit, i).process(panel, limit)
        report.append(row)
    if fit is None:
        table(root / "d10-repack-branches.tsv", "wave incoming visits marginals full prefix trim first strict "
              "pivots outgoing fraction_prev max_cells mass", report)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--data", type=Path, default=ARCHIVES)
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--waves", nargs="+", type=int, default=[0])
    args = parser.parse_args()
    bank = Bank(args.data)
    if args.verify:
        solver = None
    else:
        from a19_repack_fit import Fit
        solver = Fit(bank, "trees")
    driver(bank, args.run, solver, args.waves)
