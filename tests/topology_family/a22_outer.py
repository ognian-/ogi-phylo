"""Simultaneous independent queue on untouched A21 roots outside the forecast cohort."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, table
from a19_repack_branch import Queue
from a19_repack_rows import Bank
from a21_inputs import parents
from a21_wave import FIELDS
from a22_inputs import predecessor


def selected(panel):
    rest = panel.keys()-set(parents(panel))
    ordered = sorted(rest, key=lambda x: (-panel[x][2], x))[:160]
    wide = sorted(rest, key=lambda x: (-panel[x][3], x))[:16]
    return {k: panel[k] for k in dict.fromkeys(ordered+wide)}


def run(root, data, fit):
    panel = selected(predecessor(data))
    bank = Bank(data)
    solver = None
    if fit:
        from a19_repack_fit import Fit
        solver = Fit(bank, "trees")
    out, summary = Queue(bank, root, solver, "outer").process(panel, None)
    if not fit:
        for a, b, m, _ in out.values():
            check(m == independent(bank.proof.n, a, b), "wrong outer count")
        table(root/"d10-outer.tsv", FIELDS, [summary])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.fit)
