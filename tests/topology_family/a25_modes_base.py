"""Freeze the A24 signed population and re-price historical conflicts at 628."""
from argparse import ArgumentParser
import csv
from pathlib import Path
from a19_repack import check, pin, records, table
from a19_repack_check import verify
from a19_repack_rows import Bank, Conditions, parse_terms
from functools import lru_cache
from a20_crossprice import Atlas
from a20_separate import primal, verify_primal
from a21_forecast_oracle import FIELDS, decode, encode, row
from a23_priority import load
from a24_forecast_bank import Warm, Screen, library, PRICES
from a24_forecast_lp import order

A24 = "larch3-A24-B24.zSsgzIxi"
WIDTH = 96
POPULATION = 8*WIDTH
BASE = PRICES+" witness"

def panel(data):
    root = data/A24/"proof"
    pin(root/"leaves-16.tsv","7a6c13cc8b935a77dbd7e5d726aa08985296e38aef0bebcf6fb375ad0ac1dffe")
    pin(root/"origins-16.tsv","90db643568be2ee9b9d7d145f7db08a47c33e3ae1fb6999700c3f64cf36a84a0")
    pin(root/"filters.tsv","1d7f766bcf876e977bc5cdd5543d3d64f215d369819e5a150cb8ca9820dea63f")
    return load(root,16)


def writer(path,fields):
    out = csv.writer(path.open("w",buffering=1),delimiter="\t",lineterminator="\n")
    out.writerow(fields.split())
    return out


class Signed:
    def __init__(self,data):
        self.panel = panel(data)
        self.keys = order(self.panel)
        self.b = Bank(data)
        self.atlas = Atlas(self.b)
        history = set(library(self.b,data))
        for start in [1,49]:
            for r in records(data/A24/"forecast"/f"lp-{start}-prices.tsv",FIELDS.split()):
                qs = decode(r["clauses"])
                for j in parse_terms(r["packing"]):
                    if j>=len(self.b.rows):
                        history.add(qs[j-len(self.b.rows)])
        self.bank = sorted(history)
        check(all(len(q) in (2,3) and tuple(sorted(set(q)))==q for q in self.bank),"bad historical conflict")
        self.cuts = [row(self.atlas,q) for q in self.bank]
        self.screen = Screen(self.atlas,self.bank)

    def setup(self,n):
        self.k = self.keys[n-1]
        self.c = Conditions(self.b,*self.panel[self.k][0][:2])
        self.c.strengthen()
        self.active = self.screen.legal(self.c)
        self.inspected = set()
        return n,*self.k,len(self.active)

    @lru_cache(32768)
    def valid(self,groups):
        # Full option join, independent of the disjoint-hub screen. Repeated
        # option lists are identical across many addresses with different signs.
        def witness(level,bad):
            if level==len(groups):
                return True
            return any(witness(level+1,bad|self.atlas.kills(x)) for x in groups[level] if not x&bad)
        return all(groups) and not witness(0,0)

    def license(self,j):
        i = j-len(self.b.rows)
        if i<0 or i in self.inspected:
            return
        check(i in self.active,"inactive transfer")
        q = self.bank[i]
        live = [tuple(x for x in self.atlas.groups[k] if not x&self.c.drop) for k in q]
        check(self.valid(tuple(sorted(live,key=len))),"unproved conflict")
        self.inspected.add(i)

    def audit(self,r):
        for j in parse_terms(r["packing"]):
            self.license(j)
        strict = verify(self.b,self.c,r,len(self.b.rows),self.cuts)
        if r["witness"]!="-":
            verify_primal(self.b,self.c,r["witness"],[self.cuts[i] for i in sorted(self.active)])
        return strict


def clamp(c,point):
    return {i:max(c.paid.get(i,0),x) for i,x in point.items()}


def acquire(run,data,fit):
    s = Signed(data)
    table(run/"history.tsv","id clause",((j,encode([q])) for j,q in enumerate(s.bank)))
    path = run/"base.tsv"
    if fit:
        model = Warm(s.b,s.cuts)
        emit = writer(path,BASE)
    else:
        source = records(path,BASE.split())
    closed = []
    print("history",len(s.bank),flush=True)
    for n in range(1,POPULATION+1):
        addr = s.setup(n)
        if fit:
            result = model.solve(s.c,s.active)
            witness = "-" if result[3] else primal(s.b,s.c,clamp(s.c,model.model.point),model.model.rows)
            line = (*addr,*result,witness)
            emit.writerow(line)
            r = dict(zip(BASE.split(),line,strict=True))
        else:
            r = next(source)
            check(list(r.values())[:5]==list(map(str,addr)),"wrong address")
        if s.audit(r):
            closed.append(s.k)
        if n%100==0 or n in (1,WIDTH,POPULATION):
            print("base",n,"strict",len(closed),flush=True)
    if not fit:
        check(next(source,None) is None,"unused price")
    table(run/"base-excluded.tsv","box piece path",sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    acquire(args.run,args.data,args.fit)
