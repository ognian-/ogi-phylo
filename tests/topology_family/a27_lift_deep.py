"""Paired integer retries after re-separation. No candidate can license itself."""
from argparse import ArgumentParser
from fractions import Fraction
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import CAP
from a25_modes_base import BASE,writer
from a25_modes_prices import groups
from a26_modes import PRICE
from a26_lift import MENU
from a26_lift_chain import HEADER,TRIAL
from a26_lift_reserve import BRANCH,RESULT
from a26_cover_min import ancestors
from a27_modes_base import current
from a27_lift_chain import WAVES
from a27_lift_reprice import Prior
from a27_lift_reserve import attempt


def select(run,s):
    values = {int(r["rank"]):r for r in records(run/"base.tsv",BASE.split())}
    for path,fields in (("prices",PRICE),("chain-prices",TRIAL)):
        for r in records(run/f"{path}.tsv",fields.split()):
            if path=="chain-prices" or r["arm"]=="union":
                values[int(r["rank"])] = r
    closed = {int(r["rank"]) for file in ("seed","small")
              for r in records(run/f"{file}-results.tsv",RESULT.split()) if int(r["strict"])}
    for n,r in sorted(values.items()):
        gap = CAP-Fraction(int(r["numerator"]),int(r["denominator"]))
        if gap<0 or r["witness"]=="-" or n in closed:
            continue
        if n<=12 or n==62 or gap<=Fraction(1,8):
            yield n,gap,127 if n<=12 or n==62 or gap<=Fraction(1,20) else 63


def deep(run,s,fit):
    prior = Prior(run)
    menus = groups(run/"menu.tsv",MENU)
    chain = groups(run/"chain.tsv",HEADER)
    path = run/"deep-prices.tsv"
    stream = writer(path,BRANCH) if fit else records(path,BRANCH.split())
    results = []
    for n,gap,budget in select(run,s):
        s.setup(n)
        stages = [(1,menus[n])]+[(d,[t for t in chain[n] if int(t["wave"])==d])
                                 for d in range(2,WAVES+1)]
        cuts,_ = ancestors(s,stages,n)
        for bank,choice in (("deep",None),("prior",prior)):
            result = attempt(n,gap,s,bank,cuts,budget,stream,fit,choice)
            results.append(result)
            print(n,bank,len(cuts),float(gap),result[9],result[-1],flush=True)
    if not fit:
        check(next(stream,None) is None,"unused deep branch")
    table(run/"deep-results.tsv",RESULT,results)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    deep(a.run,current(a.run,a.data),a.fit)
