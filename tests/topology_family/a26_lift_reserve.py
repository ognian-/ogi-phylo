"""Exploratory paired integer reserve on near-cap A26 signed addresses.

Reuse the A23 box identity at the same thresholds and node ceilings,
separating the seed model from the effect of deeper or imported cuts.
"""
from argparse import ArgumentParser
from collections import Counter
from fractions import Fraction
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import CAP,DEN,parse_terms
from a21_integral import Search,bounds,split_box,relief
from a23_forecast_circuits import equations,pack,replay
from a25_modes_base import BASE,writer
from a25_modes_prices import groups
from a26_modes import PRICE
from a26_lift import MENU
from a26_lift_chain import HEADER,TRIAL
from a26_modes_base import ADDRESS,current
from a26_cover_min import ancestors

BRANCH = "rank box piece path bank branch split through pivots numerator packing bonus circuits"
RESULT = ("rank box piece path bank gap_num gap_den budget lifts nodes depth pivots "
          "terminals residues paid strict")
BANKS = ("seed","local","expanded","deep")


def selected(run):
    records0 = {int(r["rank"]):r for r in records(run/"base.tsv",BASE.split())}
    for path,fields,keep in (("prices",PRICE,lambda r:r["arm"]=="union"),
                             ("chain-prices",TRIAL,lambda r:r["bound"]=="0")):
        for r in records(run/f"{path}.tsv",fields.split()):
            if keep(r):
                records0[int(r["rank"])] = r
    candidates = []
    for n,r in records0.items():
        gap = CAP-Fraction(int(r["numerator"]),int(r["denominator"]))
        if 0<=gap<=Fraction(1,8) and r["witness"]!="-":
            candidates.append((gap,n))
    return sorted(candidates)


def attempt(n,gap,s,bank,extra,stream,fit):
    b = s.b
    c = s.c
    head = (n,*s.k,bank)
    box = bounds(b,c)
    start = len(b.rows)
    active = sorted(s.active)
    rows = [(a,d+int(j in c.raised)) for j,(a,d) in enumerate(b.rows)]
    rows.extend(s.cuts[j] for j in active)
    rows.extend(extra)
    budget = 63 if gap<=Fraction(1,20) else 31
    model = Search(b,rows,box) if fit else None
    work = Counter()

    def visit(path,current):
        if work["nodes"]==budget:
            return False
        work["nodes"] += 1
        work["depth"] = max(work["depth"],len(path)-1)
        if fit:
            i,cut,moves,num,_,raw = model.choose(current,work["nodes"]==budget)
            dual = parse_terms(raw)
            bonus,proof = (0,"-")
            if num<=CAP*DEN:
                bonus,proof = pack(equations(b,rows,current,dual),CAP*DEN-num)
            if num+bonus>CAP*DEN:
                i,cut = 0,0
            stream.writerow((*head,path,i,cut,moves,num,raw,bonus,proof))
        else:
            t = next(stream)
            check(list(t.values())[:6]==list(map(str,(*head,path))),"wrong integer domain")
            i,cut,moves,num,bonus = (int(t[f]) for f in ("split","through","pivots","numerator","bonus"))
            dual,proof = parse_terms(t["packing"]),t["circuits"]
        # Reconstruct the affine price at every node. No row, residual or
        # circuit price from another child crosses a split.
        check(moves>=0 and num==relief(b,rows,current,dual),"wrong box price")
        for j in dual:
            if start<=j<start+len(active):
                s.license(start+active[j-start])
        if proof!="-":
            check(bonus==replay(equations(b,rows,current,dual),proof),"unproved residue")
            work["residues"] += 1
        else:
            check(not bonus,"orphan residue")
        work["pivots"] += moves
        if num+bonus>CAP*DEN or not i:
            check(not i and not cut,"unexpected split")
            work["terminals"] += 1
            work["paid"] += num<=CAP*DEN<num+bonus
            return num+bonus>CAP*DEN
        left,right = split_box(current,i,cut)
        return visit(path+"L",left) and visit(path+"R",right)

    closed = visit("0",box)
    return (*head,gap.numerator,gap.denominator,budget,len(extra),
            *(work[field] for field in ("nodes","depth","pivots","terminals","residues","paid")),int(closed))


def reserve(run,s,fit):
    menus = groups(run/"menu.tsv",MENU)
    chain = groups(run/"chain.tsv",HEADER)
    path = run/"reserve-prices.tsv"
    stream = writer(path,BRANCH) if fit else records(path,BRANCH.split())
    closed,results = set(),[]
    for gap,n in selected(run):
        s.setup(n)
        local = [t for t in menus[n] if int(t["donor"])==0]
        check(menus[n][:len(local)]==local,"nonlocal prefix")
        stages = [(1,menus[n])]+[(d,[t for t in chain[n] if int(t["wave"])==d]) for d in (2,3)]
        cuts,_ = ancestors(s,stages,n)
        models = [[],cuts[:len(local)],cuts[:len(menus[n])],cuts]
        for bank,extra in zip(BANKS,models,strict=True):
            result = attempt(n,gap,s,bank,extra,stream,fit)
            if result[-1]:
                closed.add(s.k)
            results.append(result)
            print(n,bank,result[9],result[-1],len(closed),flush=True)
    if not fit:
        check(next(stream,None) is None,"unused branch")
    table(run/"reserve-results.tsv",RESULT,results)
    table(run/"reserve-excluded.tsv",ADDRESS,sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    reserve(a.run,current(a.run,a.data),a.fit)
