"""Prospective 31-node d10 comparison on every primary LP survivor."""
from argparse import ArgumentParser
from collections import Counter
import csv
from pathlib import Path
from time import process_time_ns
from a19_repack import ARCHIVES, check, pin, records, table
from a19_repack_rows import Bank, CAP, Conditions, DEN, parse_terms
from a20_coherence import literal
from a20_crossprice import Atlas
from a21_forecast import key
from a21_forecast_oracle import FIELDS, decode, row
from a21_integral import Search, bounds, split_box, relief
from a23_forecast_circuits import binary, ternary, equations, replay
from a24_forecast_lp import population, order


PROTOCOL = "4853afeaacbdc0068bcd861850b664ed15a0fd8d636f713f3deab74f9b2f7e5d"
ARMS = ("plain","binary","mixed")
STEPS = "rank box piece path arm branch split through pivots numerator packing bonus circuits"
RESULTS = ("rank box piece path arm budget nodes pivots depth binary ternary "
           "terminals by_circuit closed")
CPU = "rank arm search_ns packing_ns verify_ns"


def charge(terms,gap,mode):
    """Stop when even the best remaining capacities cannot bridge the gap."""
    left = [w for w,a,b in terms]
    total,proof = 0,[]
    fields = ((2,binary),(3,ternary))[:1 if mode=="binary" else 2]
    for k in range(6):
        order = sorted((j for j,v in enumerate(left) if v),key=lambda j:-left[j])
        candidates = []
        for modulus,find in fields:
            support = find(terms,order)
            if support:
                value = min(left[abs(i)-1] for i in support)
                candidates.append((value,-len(support),-modulus,support))
                if total+value>gap:
                    break
        if not candidates:
            break
        value,_,prime,support = max(candidates)
        for i in support:
            left[abs(i)-1] -= value
        total += value
        proof.append(",".join(map(str,(-prime,value,*support))))
        # Weight reductions and deletions cannot increase the maximum
        # bottleneck of any contradictory subsystem on either field.
        if total>gap or total+(5-k)*value<=gap:
            break
    return total,";".join(proof) or "-"


class Region:
    def __init__(self,atlas,n,k,c,ids):
        self.atlas,self.c,self.head = atlas,c,(n,*k)
        self.bank = b = atlas.b
        self.box = bounds(b,c)
        self.ids = ids
        self.rows = [(a,d+int(j in c.raised)) for j,(a,d) in enumerate(b.rows)]
        self.rows.extend(row(atlas,q) for q in ids)
        self.checked = set()

    def authorize(self,weights):
        for j in weights:
            if j<len(self.bank.rows) or j in self.checked:
                continue
            q = self.ids[j-len(self.bank.rows)]
            if len(q)==2:
                check(self.atlas.conflict(self.c,*q),"unlicensed binary price")
            else:
                check(len(q)==3,"foreign obstruction")
                literal(self.atlas,self.c,q)
            self.checked.add(j)

    def attempt(self,arm,budget,writer,source):
        b,head,rows = self.bank,(*self.head,arm),self.rows
        stats = Counter()
        start = process_time_ns()
        model = Search(b,rows,self.box) if writer else None
        stats["search"] += process_time_ns()-start

        def visit(path,current):
            if stats["nodes"]==budget:
                return False
            stats["nodes"] += 1
            stats["depth"] = max(stats["depth"],len(path)-1)
            if writer:
                start = process_time_ns()
                i,cut,moves,num,_,raw = model.choose(current,stats["nodes"]==budget)
                stats["search"] += process_time_ns()-start
                weights = parse_terms(raw)
                bonus,proof = 0,"-"
                if arm!="plain" and num<=CAP*DEN:
                    start = process_time_ns()
                    bonus,proof = charge(equations(b,rows,current,weights),CAP*DEN-num,arm)
                    stats["packing"] += process_time_ns()-start
                if num+bonus>CAP*DEN:
                    i,cut = 0,0
                writer.writerow((*head,path,i,cut,moves,num,raw,bonus,proof))
            else:
                rec = next(source)
                check(list(rec.values())[:6]==list(map(str,(*head,path))),"orphaned branch")
                i,cut,moves,num,bonus = (int(rec[f]) for f in ("split","through","pivots","numerator","bonus"))
                weights = parse_terms(rec["packing"])
                proof = rec["circuits"]
            start = process_time_ns()
            check(moves>=0 and num==relief(b,rows,current,weights),"invalid box price")
            self.authorize(weights)
            if proof!="-":
                events = proof.split(";")
                check(arm!="plain" and len(events)<=6 and num<=CAP*DEN,"disallowed circuit")
                check(bonus==replay(equations(b,rows,current,weights),proof),"invalid additional credit")
                for event in events:
                    check(arm!="binary" or event.startswith("2,"),"ternary term on binary control")
                    stats["binary" if event.startswith("2,") else "ternary"] += 1
            else:
                check(not bonus,"unsupported residue debit")
            stats["verify"] += process_time_ns()-start
            stats["pivots"] += moves
            if num+bonus>CAP*DEN or not i:
                check(not i and not cut,"spurious split")
                stats["terminals"] += 1
                stats["by_circuit"] += num<=CAP*DEN<num+bonus
                return num+bonus>CAP*DEN
            left,right = split_box(current,i,cut)
            return visit(path+"L",left) and visit(path+"R",right)

        closed = visit("0",self.box)
        result = (*head,budget,*(stats[f] for f in RESULTS.split()[6:-1]),int(closed))
        timing = (head[0],arm,*(stats[f] for f in ("search","packing","verify")))
        return result,timing


def stream(path,fit):
    if fit:
        handle = path.open("w",buffering=1)
        writer = csv.writer(handle,delimiter="\t",lineterminator="\n")
        writer.writerow(STEPS.split())
        return writer,None
    return None,records(path,STEPS.split())


def compare(run,data,lo,fit):
    pin(Path(__file__).with_name("a24_forecast_protocol.txt"),PROTOCOL)
    panel = population(data)
    sequence = order(panel)
    atlas = Atlas(Bank(data))
    last = {key(r):r for r in records(run/f"lp-{lo}-prices.tsv",FIELDS.split())}
    check(last.keys()==set(sequence[lo-1:lo+47]),"missing primary LP")
    writer,source = stream(run/f"steps-{lo}.tsv",fit)
    results,work = [],[]
    for k,r in last.items():
        n = int(r["parent"])
        check(sequence[n-1]==k,"wrong effective address")
        if r["strict"]=="1":
            continue
        c = Conditions(atlas.b,*panel[k][0][:2])
        c.strengthen()
        region = Region(atlas,n,k,c,decode(r["clauses"]))
        for offset in range(3):
            arm = ARMS[(n+offset)%3]
            result,timing = region.attempt(arm,31,writer,source)
            results.append(result)
            work.append(timing)
        print("integer",n,*(r[-1] for r in results[-3:]),flush=True)
    if fit:
        table(run/f"cpu-{lo}.tsv",CPU,work)
    else:
        check(next(source,None) is None,"unused trial")
    table(run/f"search-{lo}.tsv",RESULTS,results)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("lo",type=int,choices=(1,49))
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    compare(args.run,args.data,args.lo,args.fit)
