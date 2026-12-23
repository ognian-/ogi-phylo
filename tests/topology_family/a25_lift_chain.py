"""Post-study follow-up. Re-separate integer cuts on surviving near-cap LPs.

Each wave may depend on all earlier rounds at precisely this signed address.
New cuts are append-only and checked before any subsequent wave reads them.
"""
from argparse import ArgumentParser
from fractions import Fraction
from itertools import groupby
from pathlib import Path
from a19_repack import check, records, table
from a19_repack_rows import terms,parse_terms
from a25_lift import Ledger, value
from a25_modes_base import Signed,writer
from a25_modes import MENU
from a25_modes_prices import PRICES,EFFECTS,groups,Model,audit

LIMIT = 24
STEPS = 4
LIFTS = "rank wave id rhs body modulus multipliers depth violation"
RECEIPT = "rank wave box piece path new pivots numerator denominator strict packing witness"
RESULT = "rank wave box piece path old new recursive max_depth positive paid_depth pivots strict numerator denominator"


def starts(run):
    pool = {int(r["rank"]):int(r["case"]) for r in records(run/"effects.tsv",EFFECTS.split()) if r["method"]=="pool"}
    prices = {int(r["rank"]):r for r in records(run/"prices.tsv",PRICES.split())
              if pool[int(r["rank"])]==int(r["case"]) and r["witness"]!="-" and r["strict"]=="0"}
    return sorted(prices.items(),key=lambda x:(-Fraction(int(x[1]["numerator"]),int(x[1]["denominator"])),x[0]))[:LIMIT]


class Extended:
    def __init__(self,s,first):
        self.b,self.c,self.k = s.b,s.c,s.k
        self.s = s
        self.cuts = s.cuts+first
        self.active = s.active|set(range(len(s.cuts),len(self.cuts)))
        self.first = len(s.cuts)+len(s.b.rows)
        self.depth = [1]*len(first)

    def license(self,j):
        if j<self.first:
            self.s.license(j)
        else:
            check(j-self.first<len(self.depth),"forward cut reference")

    def height(self,proof):
        return 1+max((self.depth[j-self.first] for j,t in proof[1:]
                      if self.first<=j<self.first+len(self.depth)),default=0)

    def extend(self,new,depths):
        self.active.update(range(len(self.cuts),len(self.cuts)+len(new)))
        self.cuts.extend(new)
        self.depth.extend(depths)


def extract(group,ledger,model,emit=None):
    new,depths = [],[]
    for i,(cut,proof) in enumerate(group):
        check(ledger.prove(proof)==cut and value(cut,ledger.point)<0,"invalid derived cut")
        depth = model.height(proof)
        new.append(cut)
        depths.append(depth)
        if emit:
            emit(i,cut[1],terms(dict(cut[0])),proof[0],terms(dict(proof[1:])),depth,-value(cut,ledger.point))
    check(new==sorted(set(new)),"duplicate or unsorted cut")
    return new,depths


def chained(run,data,fit,signed=None):
    # The first wave is independently licensed by a25_modes_prices. This is
    # an extension of that audit, and is replayed only after it succeeds.
    s = signed or Signed(data)
    menus = groups(run/"menu.tsv",MENU)
    if fit:
        cuts = writer(run/"chain.tsv",LIFTS)
        prices = writer(run/"chain-prices.tsv",RECEIPT)
    else:
        seq = groupby(records(run/"chain.tsv",LIFTS.split()),key=lambda r:(int(r["rank"]),int(r["wave"])))
        prices = records(run/"chain-prices.tsv",RECEIPT.split())
    closed,history = [],[]
    for n,r in starts(run):
        s.setup(n)
        first = [(tuple(parse_terms(t["body"]).items()),int(t["rhs"])) for t in menus[n]]
        ids = tuple(range(len(first)))
        check(r["ids"]==",".join(map(str,ids)) and not audit(s,first,ids,r)[0],"not a pool survivor")
        model = Extended(s,first)
        for wave in range(1,STEPS+1):
            ledger = Ledger(model,r)
            if fit:
                proposals = ledger.search(n+wave*1000)
                ranked = sorted(proposals.items())
                def emit(*row):
                    cuts.writerow((n,wave,*row))
                new,depths = extract(ranked,ledger,model,emit)
                if not new:
                    cuts.writerow((n,wave,"-",0,"-",0,"-",0,0))
            else:
                key,assigned = next(seq)
                check(key==(n,wave),"misaddressed wave")
                items = list(assigned)
                ranked = [((tuple(parse_terms(t["body"]).items()),int(t["rhs"])),
                           (int(t["modulus"]),*parse_terms(t["multipliers"]).items())) for t in items if t["id"]!="-"]
                checked = []
                new,depths = extract(ranked,ledger,model,lambda *row:checked.append([str(n),str(wave),*map(str,row)]))
                if not new:
                    checked.append([str(n),str(wave),"-","0","-","0","-","0","0"])
                check(checked==[list(t.values()) for t in items],"changed derived receipt")
            if not new:
                break
            header = (n,wave,*s.k,len(new))
            ids = tuple(range(len(new)))
            if fit:
                line = (*header,*Model(model,new).solve(ids))
                prices.writerow(line)
                r = dict(zip(RECEIPT.split(),line,strict=True))
            else:
                r = next(prices)
                check(list(r.values())[:6]==list(map(str,header)),"wrong wave fit")
            strict,used = audit(model,new,ids,r)
            history.append((n,wave,*s.k,len(model.depth),len(new),sum(h>1 for h in depths),max(depths),
                            len(used),max((depths[j] for j in used),default=0),r["pivots"],r["strict"],r["numerator"],r["denominator"]))
            print(n,wave,len(new),len(used),strict,flush=True)
            if strict:
                closed.append(s.k)
                break
            if r["witness"]=="-":
                break
            model.extend(new,depths)
    if not fit:
        check(next(seq,None) is None and next(prices,None) is None,"unused wave receipt")
    table(run/"chain-excluded.tsv","box piece path",sorted(closed))
    table(run/"chain-results.tsv",RESULT,history)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    chained(args.run,args.data,args.fit)
