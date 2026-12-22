"""Frozen wave-nine parents and pre-split A19 relaxation points for A21."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, Conditions
from a20_separate import primal, verify_primal

A20 = "larch3-A20-B20.Y4qyDlQF"
N = 96
FIELDS = "box piece path witness pivots"


def predecessor(data):
    source = data / A20 / "proof"
    pin(source / "leaves-9.tsv", "da9e53ed091b616ba211087ea5bc10023291b181d21ed9533d0007984caef081")
    panel = ledger(source, 9)
    check(len(panel) == 1015, "incomplete A20 partition")
    return panel


def parents(panel):
    return sorted(panel, key=lambda x: (-panel[x][2], x))[:N]


def points(b, pool, out, generate):
    if generate:
        from a19_repack_fit import Fit
        f = Fit(b, "trees")
        result = []
    else:
        stream = records(out, FIELDS.split())
    for k in parents(pool):
        cond = Conditions(b, *pool[k][:2])
        cond.strengthen()
        if generate:
            f.fit(cond)
            w = primal(b, cond, f.point, f.rows)
            result.append((*k, w, f.moves))
        else:
            r = next(stream)
            check(list(r.values())[:3] == list(map(str, k)) and int(r["pivots"]) >= 0, "wrong address")
            w = r["witness"]
        verify_primal(b, cond, w)
    if generate:
        table(out, FIELDS, result)
    else:
        check(next(stream, None) is None, "foreign parent")


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    points(Bank(args.data), predecessor(args.data), args.work/"parents.tsv", args.fit)
