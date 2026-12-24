"""A27 integer search on the d10 signed panel. Replay prices on the uncompressed rows."""
from argparse import ArgumentParser
from collections import Counter
from fractions import Fraction
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import CAP,DEN,parse_terms,terms
from a21_integral import Search,bounds,split_box,relief
from a23_forecast_circuits import equations,pack,replay
from a25_modes_base import BASE,writer
from a26_lift_reserve import BRANCH,RESULT
from a27_modes_base import current


def compact(b,rows,box):
    """Collapse equal bodies modulo fixed zero columns. Preserve original IDs."""
    kept = {}
    for j,(body,rhs) in enumerate(rows):
        if rhs<=sum(a*box[i][0] for i,a in body):
            continue
        key = tuple((i,a) for i,a in body if box[i][1])
        if key not in kept or kept[key][0]<rhs:
            kept[key] = (rhs,j)
    live = [(key,rhs) for key,(rhs,j) in kept.items()]
    return Search(b,live,box),[j for rhs,j in kept.values()]


def attempt(n,gap,s,bank,extra,budget,stream,fit,choose=None,capture=None):
    b = s.b
    c = s.c
    head = (n,*s.k,bank)
    box = bounds(b,c)
    start = len(b.rows)
    active = sorted(s.active)
    rows = [(a,d+int(j in c.raised)) for j,(a,d) in enumerate(b.rows)]
    rows.extend(s.cuts[j] for j in active)
    rows.extend(extra)
    if fit:
        model,origin = compact(b,rows,box)
    work = Counter()

    def visit(path,current):
        if work["nodes"]==budget:
            return False
        work["nodes"] += 1
        work["depth"] = max(work["depth"],len(path)-1)
        if fit:
            i,cut,moves,num,_,raw = model.choose(current,work["nodes"]==budget)
            if i and choose is not None:
                i,cut = choose(model,current)
            dual = {origin[j]:w for j,w in parse_terms(raw).items()}
            bonus,proof = (0,"-")
            if num<=CAP*DEN:
                bonus,proof = pack(equations(b,rows,current,dual),CAP*DEN-num)
            if num+bonus>CAP*DEN:
                i,cut = 0,0
            if capture is not None and not i and num+bonus<=CAP*DEN and work["nodes"]<budget:
                values = model.f.h.getSolution().col_value
                capture.update({k:round(x) for k,x in zip(model.f.sites,values,strict=True) if round(x)})
            stream.writerow((*head,path,i,cut,moves,num,terms(dual),bonus,proof))
        else:
            t = next(stream)
            check(list(t.values())[:6]==list(map(str,(*head,path))),"wrong integer domain")
            i,cut,moves,num,bonus = (int(t[f]) for f in ("split","through","pivots","numerator","bonus"))
            dual,proof = parse_terms(t["packing"]),t["circuits"]
        check(moves>=0 and num==relief(b,rows,current,dual),"wrong box price")
        for j in dual:
            if j<start:
                check(rows[j][1]>0,"disabled row")
            elif j<start+len(active):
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


def baseline(run,s):
    for r in records(run/"base.tsv",BASE.split()):
        n = int(r["rank"])
        gap = CAP-Fraction(int(r["numerator"]),int(r["denominator"]))
        if r["witness"]=="-" or gap<0:
            continue
        if n in s.small:
            yield (0,gap,n,255)
        elif gap<=Fraction(1,8) or n<=12:
            yield (1,gap,n,63 if gap<=Fraction(1,20) else 31)


def seed(run,s,fit):
    path = run/"seed-prices.tsv"
    stream = writer(path,BRANCH) if fit else records(path,BRANCH.split())
    results = []
    for _,gap,n,budget in sorted(baseline(run,s)):
        s.setup(n)
        result = attempt(n,gap,s,"seed",[],budget,stream,fit)
        print(n,*s.k,result[9],result[-1],flush=True)
        results.append(result)
    if not fit:
        check(next(stream,None) is None,"unused seed branch")
    table(run/"seed-results.tsv",RESULT,results)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    seed(a.run,current(a.run,a.data),a.fit)
