"""Generate leave-box-out historical locks without opening the test trial logs."""
import argparse
from pathlib import Path
from a19_preserve import coarsen
from a19_repack import ARCHIVES, records, check, parse
from a19_repack_rows import Bank, domains
from a19_repack_branch import CHILD, ledger
from a20_forecast import A19, forecast


def panels(bank, run, a19):
    rep = a19 / "repacking"
    data = domains(bank, rep)
    first = {(i,j,"0"): data[i,j] for row in records(rep / "closed.tsv")
             if row["first_price"] == "-" for i,j in [(int(row["box"]),int(row["piece"]))]}
    check(len(first) == 56, "stalled set")
    yield 1, 1, rep, 56, first
    yield 2, 2, rep, 64, ledger(rep, 1)
    yield 3, 3, rep, 24, ledger(rep, 2)
    yield 4, "direct", a19 / "follow", 16, ledger(rep, 3)
    product = {(int(r["box"]), int(r["piece"]), r["path"]):
               (parse(r["required"]), parse(r["forbidden"]), int(r["mass"]), int(r["max_cells"]))
               for r in records(a19 / "intersection/binary.tsv", CHILD.split())}
    yield 4, "product", a19 / "follow", 16, product
    yield 5, 5, a19 / "preserve", 48, coarsen(run, a19 / "follow")
    for k in (6,7,8):
        yield k, k, a19 / "preserve" if k != 8 else run.parent / "proof", 96 if k == 8 else 48, ledger(a19 / "preserve", k-1)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--refit",action="store_true")
    args = p.parse_args()
    a19 = args.data / A19
    bank = Bank(args.data)
    for k,label,_,limit,panel in panels(bank,args.out,a19):
        if k == 8:
            continue
        forecast(bank,args.out,a19,label,panel,limit,args.refit)
        print("locked",label,limit,flush=True)
