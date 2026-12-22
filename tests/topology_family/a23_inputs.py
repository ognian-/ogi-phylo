"""Wave thirteen parents for the A23 prospective study."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, CAP, Conditions, terms
from a19_repack_check import verify
from a20_separate import primal, verify_primal
from a21_inputs import FIELDS, parents

A22 = "larch3-A22-B22.UlN4aieW"


def predecessor(data):
    source = data / A22 / "proof"
    pin(source / "leaves-13.tsv", "5e65e55aa5c915cf78eabed4b1b1c95e9e92b70797d6307a3c26d127fe6bb44a")
    panel = ledger(source, 13)
    check(len(panel) == 2323, "incomplete A22 partition")
    return panel


CLOSED = "box piece path numerator denominator strict packing"
INPUTS = "a18e1157fa84966e3e57ebfbb7a1eaf3792805e61c6238f81332877d9b20659c"


def points(b, pool, out, generate):
    extra = out.with_name("parent-strict.tsv")
    if generate:
        from a19_repack_fit import Fit
        f = Fit(b, "trees")
        result, priced = [], []
    else:
        pin(out, INPUTS)
        stream = records(out, FIELDS.split())
        strict = records(extra, CLOSED.split())
    for k in parents(pool):
        cond = Conditions(b, *pool[k][:2])
        cond.strengthen()
        if generate:
            num, den, weights = f.fit(cond)
            w = primal(b, cond, f.point, f.rows)
            if w == "-":
                check(num > CAP*den, "missing weak-side point")
                priced.append((*k, num, den, 1, terms(weights)))
            result.append((*k, w, f.moves))
        else:
            r = next(stream)
            check(list(r.values())[:3] == list(map(str, k)) and int(r["pivots"]) >= 0, "wrong address")
            w = r["witness"]
            if w == "-":
                receipt = next(strict)
                check(list(receipt.values())[:3] == list(map(str, k)) and
                      verify(b, cond, receipt, len(b.rows)), "unlicensed closure")
        if w != "-":
            verify_primal(b, cond, w)
    if generate:
        table(out, FIELDS, result)
        table(extra, CLOSED, priced)
    else:
        check(next(stream, None) is None and next(strict, None) is None, "foreign parent")


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work", type=Path)
    p.add_argument("--data", type=Path, default=ARCHIVES)
    p.add_argument("--fit", action="store_true")
    args = p.parse_args()
    points(Bank(args.data), predecessor(args.data), args.work/"parents.tsv", args.fit)
