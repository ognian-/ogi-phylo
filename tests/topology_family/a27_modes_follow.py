"""Exploratory integer retries at six wave 19 addresses selected after the A27 moment study."""
from argparse import ArgumentParser
from fractions import Fraction
from pathlib import Path
from shutil import copyfile
from a19_repack import check,table,records,pin
from a19_repack_rows import CAP
from a25_modes_base import BASE,writer
from a26_lift_reserve import BRANCH,RESULT
from a27_modes_base import current,acquire,ADDRESS
from a27_lift_reprice import Prior
from a27_lift_reserve import attempt

PANEL = (264,1528,862,1739,1970,768)
A27 = "larch3-A27-B27.vrbzyRru"
SEED = "0edd6df30e07190597dfac0d7a8c6581fa9cc7d7ee5a03b2219b4dfe443973ec"


def prepare(run,data):
    if (run/"seed-prices.tsv").is_file():
        pin(run/"seed-prices.tsv",SEED)
    else:
        copyfile(data/A27/"modes"/"seed-prices.tsv",run/"seed-prices.tsv")
        pin(run/"seed-prices.tsv",SEED)
    s = current(run,data)
    check(not set(PANEL).intersection(s.targets),"repeated address")
    s.targets = PANEL
    return s


def branch(run,s,fit):
    prior = Prior(run)
    path = run/"branch-prices.tsv"
    stream = writer(path,BRANCH) if fit else records(path,BRANCH.split())
    results,summary,closed = [],[],[]
    for r in records(run/"base.tsv",BASE.split()):
        n = int(r["rank"])
        s.setup(n)
        gap = CAP-Fraction(int(r["numerator"]),int(r["denominator"]))
        strict = s.audit(r)
        method = "base" if strict else "-"
        nodes = 0
        pivots = int(r["pivots"])
        for bank,budget,choice in (("prior",255,prior),("direct",127,None)):
            if strict:
                break
            result = attempt(n,gap,s,bank,[],budget,stream,fit,choice)
            results.append(result)
            nodes += result[9]
            pivots += result[11]
            strict = bool(result[-1])
            if strict:
                method = bank
            print(n,*s.k,float(gap),bank,result[9],result[-1],flush=True)
        if strict:
            closed.append(s.k)
        summary.append((n,*s.k,f"{float(gap):.10g}",method,nodes,pivots,int(strict)))
        print("final",*summary[-1],flush=True)
    if not fit:
        check(next(stream,None) is None,"unused branch")
    table(run/"branch-results.tsv",RESULT,results)
    table(run/"d10-modes-follow.tsv","rank box piece path gap method nodes pivots strict",summary)
    table(run/"direct-excluded.tsv",ADDRESS,sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    state = prepare(a.run,a.data)
    acquire(a.run,state,a.fit)
    branch(a.run,state,a.fit)
    from a27_lift_follow import controls,diagnose
    from a27_lift_trigger import execute
    from a27_lift_union import follow
    controls()
    diagnose(a.run,state,a.fit)
    execute(a.run,state,a.fit)
    follow(a.run,state,a.fit)
    closed = []
    for phase in ("direct","trigger","union"):
        for t in records(a.run/f"{phase}-excluded.tsv",ADDRESS.split()):
            closed.append((int(t["box"]),int(t["piece"]),t["path"]))
    check(len(set(closed))==len(closed),"overlapping closures")
    table(a.run/"excluded.tsv",ADDRESS,sorted(closed))
