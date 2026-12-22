"""Branch on A22 regions outside the forecast cohort. Chunks have independent LP bases."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, table
from a19_repack_branch import Queue
from a19_repack_rows import Bank
from a21_inputs import parents
from a21_wave import FIELDS
from a23_inputs import predecessor

CHUNKS = 3


def selected(panel, chunk):
    check(0 <= chunk < CHUNKS, "bad chunk")
    rest = panel.keys() - set(parents(panel))
    ordered = sorted(rest, key=lambda x: (-panel[x][2], x))[:384]
    widest = sorted(rest, key=lambda x: (-panel[x][3], x))[:64]
    return {k: panel[k] for k in list(dict.fromkeys(ordered+widest))[chunk::CHUNKS]}


def run(root, data, chunk, fit):
    panel = selected(predecessor(data), chunk)
    bank = Bank(data)
    solver = None
    if fit:
        from a19_repack_fit import Fit
        solver = Fit(bank, "trees")
    out, summary = Queue(bank, root, solver, f"outer{chunk}").process(panel, None)
    if not fit:
        for a, b, m, _ in out.values():
            check(m == independent(bank.proof.n, a, b), "wrong outer count")
        table(root/f"d10-outer{chunk}.tsv", FIELDS, [summary])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("chunk", type=int)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    run(args.work, args.data, args.chunk, args.fit)
