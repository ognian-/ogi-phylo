"""Reprice the pooled offers on unsplit parents. Search exact integer boxes after LP."""
from argparse import ArgumentParser
from collections import Counter
import csv
from fractions import Fraction
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_rows import Bank, CAP, Conditions, DEN, parse_terms
from a20_coherence import literal
from a20_crossprice import Atlas
from a21_forecast import key, offer_status
from a21_forecast_after import prior
from a21_forecast_oracle import Domain, FIELDS, decode, row
from a21_integral import Search, bounds, split_box, relief
from a21_inputs import parents
from a23_forecast import load_control, orders
from a23_forecast_circuits import equations, pack, replay
from a23_forecast_grade import proposals
from a23_inputs import predecessor


STEPS = "rank box piece path branch split through pivots numerator packing bonus circuits"
SUMMARY = ("rank box piece path gap_num gap_den nodes depth pivots lifted binary ternary "
           "terminals by_circuit closed")


def unsplit(atlas,panel,run,fit):
    menu = orders(atlas,panel,run)
    pairs = load_control(run,"parent-pairs")
    path = run/"unsplit-prices.tsv"
    if not fit:
        source = records(path,FIELDS.split())
    result = {}
    for n,k in enumerate(parents(panel),1):
        parent = pairs[k]
        if parent["strict"]=="1":
            continue
        model = Domain(atlas,panel[k])
        model.pair_rows = decode(parent["clauses"])
        point = prior(model,parent)[1]
        legal = {q for q in proposals(n,menu)["union"] if offer_status(model,point,q)[0]=="shared"}
        head = (n,*k,"unsplit")
        receipt = model.solve(head,legal) if fit else next(source)
        model.verify(head,legal,receipt)
        result[k] = receipt
        if n%10==0:
            print("priced parents",n,flush=True)
    if fit:
        table(path,FIELDS,(tuple(r.values()) for r in result.values()))
    else:
        check(next(source,None) is None,"unused unsplit offer")
    return result


def gap(receipt):
    return CAP-Fraction(int(receipt["numerator"]),int(receipt["denominator"]))


def attempt(atlas,signs,r,writer,source,allow_circuits=True):
    b = atlas.b
    n,k = int(r["parent"]),key(r)
    head = (n,*k)
    c = Conditions(b,*signs[:2])
    c.strengthen()
    box = bounds(b,c)
    ids = decode(r["clauses"])
    rows = [(a,d+int(j in c.raised)) for j,(a,d) in enumerate(b.rows)]
    rows.extend(row(atlas,q) for q in ids)
    checked = set()
    budget = 63 if gap(r)<=Fraction(1,20) else 31
    stats = Counter()
    model = Search(b,rows,box) if writer else None

    def visit(path,current):
        if stats["nodes"]==budget:
            return False
        stats["nodes"] += 1
        stats["depth"] = max(stats["depth"],len(path)-1)
        if writer:
            i,cut,moves,num,_,raw = model.choose(current,stats["nodes"]==budget)
            weights = parse_terms(raw)
            bonus,proof = (0,"-")
            if allow_circuits and num<=CAP*DEN:
                terms = equations(b,rows,current,weights)
                bonus,proof = pack(terms,CAP*DEN-num)
            if num+bonus>CAP*DEN:
                i,cut = 0,0
            writer.writerow((*head,path,i,cut,moves,num,raw,bonus,proof))
        else:
            rec = next(source)
            check(list(rec.values())[:5]==list(map(str,(*head,path))),"orphaned branch")
            i,cut,moves,num,bonus = (int(rec[f]) for f in ("split","through","pivots","numerator","bonus"))
            weights = parse_terms(rec["packing"])
            proof = rec["circuits"]
        check(moves>=0 and num==relief(b,rows,current,weights),"invalid box price")
        for j in weights:
            if j<len(b.rows) or j in checked:
                continue
            q = ids[j-len(b.rows)]
            if len(q)==2:
                check(atlas.conflict(c,*q),"unlicensed binary price")
            else:
                check(len(q)==3,"foreign obstruction")
                literal(atlas,c,q)
            checked.add(j)
        if proof!="-":
            check(allow_circuits,"disallowed circuit")
            check(bonus==replay(equations(b,rows,current,weights),proof),"invalid additional credit")
            stats["lifted"] += 1
            for event in proof.split(";"):
                stats["binary" if event.startswith("2,") else "ternary"] += 1
        else:
            check(not bonus,"unsupported residue debit")
        stats["pivots"] += moves
        if num+bonus>CAP*DEN or not i:
            check(not i and not cut,"spurious split")
            stats["terminals"] += 1
            stats["by_circuit"] += num<=CAP*DEN<num+bonus
            return num+bonus>CAP*DEN
        left,right = split_box(current,i,cut)
        return visit(path+"L",left) and visit(path+"R",right)

    closed = visit("0",box)
    g = gap(r)
    return (*head,g.numerator,g.denominator,*(stats[f] for f in SUMMARY.split()[6:-1]),int(closed))


def run(work,data,fit,part):
    old = predecessor(data)
    problem = Atlas(Bank(data))
    if part=="primary":
        prices = unsplit(problem,old,work,fit)
    else:
        prices = load_control(work,"extra-"+part)
    candidates = [r for r in prices.values() if 0<=gap(r)<=Fraction(1,8)]
    candidates.sort(key=lambda r:(gap(r),int(r["parent"])))
    path = work/f"integer-{part}-steps.tsv"
    writer = source = None
    if fit:
        handle = path.open("w",buffering=1)
        writer = csv.writer(handle,delimiter="\t",lineterminator="\n")
        writer.writerow(STEPS.split())
    else:
        source = records(path,STEPS.split())
    results = []
    for pos,r in enumerate(candidates,1):
        result = attempt(problem,old[key(r)],r,writer,source)
        results.append(result)
        if pos%5==0 or pos==len(candidates):
            print("integer",part,pos,len(candidates),"closed",sum(x[-1] for x in results),
                  "by circuit terminals",sum(x[-2] for x in results),flush=True)
    if fit:
        handle.close()
    else:
        check(next(source,None) is None,"unconsumed integer proof")
    table(work/f"integer-{part}.tsv",SUMMARY,results)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work",type=Path)
    p.add_argument("part",choices=("primary","97","385"))
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    run(args.work,args.data,args.fit,args.part)
