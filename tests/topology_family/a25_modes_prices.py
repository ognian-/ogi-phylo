"""Reoptimize the frozen budgets. Check raw signed inequalities and integer receipts.

Each distinct subset is solved once. The fitter can eliminate fixed zeros,
translate by unary floors and drop redundant rows. The auditor sees the
original signed task, purchased clauses, integral cuts and raw dual indices.
"""
from argparse import ArgumentParser
from collections import defaultdict
from itertools import chain
from pathlib import Path
from types import SimpleNamespace
from a19_repack import check, records, table
from a19_repack_check import verify
from a19_repack_rows import parse_terms,terms
from a20_separate import UNIT, primal,verify_primal
from a24_forecast_bank import Warm
from a25_lift import Ledger, value
from a25_modes_base import BASE,WIDTH,Signed,writer
from a25_modes import MENU,ORDERS,orders,locks

PRICES = "rank box piece path case ids pivots numerator denominator strict packing witness"
EFFECTS = "rank case budget method count strict improved pivots positive mixed"


def groups(path,fields):
    out = defaultdict(list)
    for r in records(path,fields.split()):
        out[int(r["rank"])].append(r)
    return out


def audit_menu(ledger,rows):
    cuts = []
    for j,r in enumerate(rows):
        mult = parse_terms(r["multipliers"])
        proof = (int(r["modulus"]),*mult.items())
        cut = ledger.prove(proof)
        mixed = len({len(ledger.faces[k].body) for k in mult if k<ledger.offset})>1
        check(int(r["id"])==j and len(mult)==int(r["count"]) and int(r["mixed"])==mixed,"wrong support")
        check(cut==(tuple(parse_terms(r["body"]).items()),int(r["rhs"])) and
              -value(cut,ledger.point)==int(r["violation"])>0 and ledger.gain(proof)==int(r["exchange"]),
              "invalid or unviolated cut")
        cuts.append(cut)
    check(cuts==sorted(set(cuts)),"noncanonical menu")
    return cuts


class Model:
    def __init__(self,s,cuts):
        self.s = s
        self.cuts = cuts
        b,c = s.b,s.c
        def reduced(q):
            body,rhs = q
            return tuple((i,a) for i,a in body if i not in c.perfect),rhs-sum(c.paid.get(i,0)*a for i,a in body)
        kept = {}
        for j in [*range(len(b.rows)),*(len(b.rows)+i for i in sorted(s.active))]:
            if j<len(b.rows):
                body,rhs = b.rows[j]
                rhs += int(j in c.raised)
            else:
                body,rhs = s.cuts[j-len(b.rows)]
            u,v = reduced((body,rhs))
            if v>kept.get(u,(0,))[0]:
                kept[u] = v,j
        base = [(k,v) for k,(v,j) in kept.items()]
        self.origin = [j for v,j in kept.values()]+[len(b.rows)+len(s.cuts)+k for k in range(len(cuts))]
        fixed = b.base+sum(b.copies[i]*f for i,f in c.paid.items())
        self.c = SimpleNamespace(raised=set(),perfect=set(),paid={})
        model = SimpleNamespace(base=fixed,rows=base,limit={"trees":len(base)},
                                copies={i:a for i,a in b.copies.items() if i not in c.perfect})
        self.warm = Warm(model,[reduced(q) for q in cuts])

    def solve(self,ids):
        s = self.s
        moves,num,den,strict,text = self.warm.solve(self.c,set(ids))
        weights = terms({self.origin[j]:w for j,w in parse_terms(text).items()})
        witness = "-"
        if not strict:
            point = {i:max(x,0)+s.c.paid.get(i,0) for i,x in self.warm.model.point.items()}
            rows = chain(s.b.rows,(s.cuts[j] for j in sorted(s.active)),(self.cuts[j] for j in ids))
            witness = primal(s.b,s.c,point,rows)
        return moves,num,den,strict,weights,witness


def audit(s,cuts,ids,r):
    positive = []
    for j in parse_terms(r["packing"]):
        k = j-len(s.b.rows)-len(s.cuts)
        if k<0:
            s.license(j)
        else:
            check(k in ids,"used an unpurchased lift")
            positive.append(k)
    strict = verify(s.b,s.c,r,len(s.b.rows),s.cuts+cuts)
    if r["witness"]!="-":
        actual = [s.cuts[j] for j in sorted(s.active)]+[cuts[j] for j in ids]
        verify_primal(s.b,s.c,r["witness"],actual)
        check(not strict,"contradictory witnesses")
    return strict,positive


def acquire(run,data,fit,signed=None):
    check((run/"seal.sha256").read_text()==locks(run),"post-lock change")
    s = signed or Signed(data)
    menus = groups(run/"menu.tsv",MENU)
    plans = groups(run/"orders.tsv",ORDERS)
    path = run/"prices.tsv"
    if fit:
        out = writer(path,PRICES)
    else:
        source = records(path,PRICES.split())
    start = records(run/"base.tsv",BASE.split())
    closed = set()
    effects = []
    for n in range(1,WIDTH+1):
        r = next(start)
        check(list(r.values())[:5]==list(map(str,s.setup(n))),"unmatched rank")
        if s.audit(r) or r["witness"]=="-":
            continue
        ledger = Ledger(s,r)
        menu = menus.pop(n,[])
        cuts = audit_menu(ledger,menu)
        schedule = list(orders(n,menu))
        check([list(map(str,x)) for x in schedule]==[list(x.values()) for x in plans.pop(n,[])],"foreign order")
        if not cuts:
            continue
        if fit:
            model = Model(s,cuts)
        before = UNIT*s.b.base+sum(s.b.copies[i]*w for i,w in ledger.point.items())
        results = {}
        for _,budget,method,raw in schedule:
            ids = tuple(sorted(map(int,raw.split(","))))
            if ids not in results:
                case = len(results)
                key = (n,*s.k,case,",".join(map(str,ids)))
                if fit:
                    line = (*key,*model.solve(ids))
                    out.writerow(line)
                    post = dict(zip(PRICES.split(),line,strict=True))
                else:
                    post = next(source)
                    check(list(post.values())[:6]==list(map(str,key)),"wrong fit")
                strict,used = audit(s,cuts,ids,post)
                if strict:
                    closed.add(s.k)
                larger = int(post["numerator"])*UNIT>int(post["denominator"])*before
                mixed = sum(int(menu[k]["mixed"]) for k in used)
                results[ids] = case,int(strict),int(larger),int(post["pivots"]),len(used),mixed
            case,*effect = results[ids]
            effects.append((n,case,budget,method,len(ids),*effect))
        print(n,len(results),"strict",len(closed),flush=True)
    check(not menus and not plans,"unmatched proposal")
    if not fit:
        check(next(source,None) is None,"unused price")
    table(run/"effects.tsv",EFFECTS,effects)
    table(run/"lift-excluded.tsv","box piece path",sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    acquire(args.run,args.data,args.fit)
