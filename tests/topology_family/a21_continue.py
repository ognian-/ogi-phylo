"""A second disjoint split wave and an ablation of inherited support prices."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import Queue, ledger
from a19_repack_rows import Bank, Conditions, parse_terms
from a20_continue import STAT
from a20_crossprice import Atlas
from a21_reprice import ROW, FIELDS, order, read_spec
from a21_support import inequality, prove

WAVE = "3a81d837b7691a2ddee0a2b8335d8a79afa110aa32e0aacaa6368c8fc2499e81"
HORIZON = 96
REUSE = 16


def selected(panel):
    keys = sorted(panel, key=lambda x: (-panel[x][2], x))[:HORIZON]
    return {k: panel[k] for k in dict.fromkeys(keys+order(panel))}


def groups(root):
    # Keep a canonical support only once, on the same address where
    # a price search used it. No descendant unaries enter discovery.
    candidates = defaultdict(list)
    for r in records(root/"offers.tsv", ROW.split()):
        k = int(r["box"]), int(r["piece"]), r["path"]
        candidates[k].append(read_spec(r, k, len(candidates[k])))
    retain = {}
    for r in records(root/"stages.tsv", FIELDS.split()):
        k = int(r["box"]), int(r["piece"]), r["path"]
        if r["mode"] == "wide" and r["strict"] == "0":
            retain[k] = candidates[k]
    return retain


class Paired(Queue):
    def __init__(self, b, root, fit, name, catalog=None):
        super().__init__(b, root, fit, name)
        self.catalog = catalog
        self.atlas = Atlas(b) if catalog is not None else None
        self.receipts = []
        self.children = {}

    def strengthen(self, cond, weights=None):
        super().strengthen(cond, weights)
        if self.catalog is not None and weights is not None:
            for j in weights:
                if self.offset <= j < len(self.bank.rows) and j not in self.checked:
                    prove(self.atlas, self.parent, self.menu[j-self.offset])
                    self.checked.add(j)

    def refine(self, key, source):
        charges = sum(self.calls.values())-self.calls["strict"]
        work = self.pivots
        b = self.bank
        self.offset = len(b.rows)
        self.menu = []
        self.checked = set()
        if self.catalog is not None:
            self.parent = Conditions(b, *source[:2])
            self.menu = self.catalog[key]
            b.rows.extend(inequality(self.atlas, s) for s in self.menu)
            if self.outgoing:
                from a19_repack_fit import Fit
                self.fit = Fit(b, "trees", rows=list(b.rows))
        try:
            result = super().refine(key, source)
        finally:
            del b.rows[self.offset:]
        self.children[key] = result
        tests = sum(self.calls.values())-self.calls["strict"]-charges
        self.receipts.append((*key, len(self.menu), len(self.checked), tests, self.pivots-work,
                              len(result), source[2], sum(v[2] for v in result.values())))
        if not self.outgoing:
            for a, z, m, _ in result.values():
                check(source[0] <= a and source[1] <= z and
                      independent(b.proof.n, a, z) == m, "wrong partition")
        return result

    def execute(self, panel):
        self.outgoing = self.fit is not None
        _, stat = self.process(panel, None)
        if not self.outgoing:
            table(self.run/f"d10-{self.wave}.tsv", STAT, [stat])
            table(self.run/f"parts-{self.wave}.tsv",
                  "box piece path available paid tests pivots children prior mass", self.receipts)


def run(root, data, mode, fit):
    pin(root/"leaves-10.tsv", WAVE)
    panel = ledger(root, 10)
    b = Bank(data)
    if mode == "direct":
        chosen, catalog = selected(panel), None
    else:
        catalog = groups(root)
        chosen = {k: panel[k] for k in order(panel) if k in catalog}
        chosen = {k: chosen[k] for k in list(chosen)[:REUSE]}
        check(chosen, "empty reuse control")
    solver = None
    if fit:
        from a19_repack_fit import Fit
        solver = Fit(b, "trees")
    Paired(b, root, solver, mode, catalog).execute(chosen)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("mode", choices=("direct", "reuse"))
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.mode, args.fit)
