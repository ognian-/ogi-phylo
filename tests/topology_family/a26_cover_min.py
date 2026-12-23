"""Post-study certificate size at strict addresses, conditional on the discovered library.

Priced rows have unit cost here. All their derivations still have to be
available, even when a premise has zero LP multiplier.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from pathlib import Path
import numpy as np

from a19_repack import check,table,records
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a23_forecast_circuits import bits
from a25_modes_base import BASE,writer
from a25_modes_prices import groups,Model,audit
from a26_cover import point
from a26_modes import PRICE,order,encode
from a26_lift import MENU
from a26_lift_chain import HEADER,TRIAL
from a26_modes_base import current

ATTEMPTS = 24
NODES = 20000
COVER = "rank box piece path step forbidden observed requested pivots numerator denominator strict packing witness"
RESULT = ("rank box piece path depth total columns calls states lower upper best other status")
DERIVATION = "rank id height operands"


class Limit(Exception):
    pass


def hit(signatures,full,blocked,work):
    """Minimum exact cover on current witnesses. Rebuild on every observation.

    Dominated incidence signatures can be discarded for this unit-price
    optimization. Never execute the quotient or infer equality on a new point.
    """
    distinct = {}
    for j,m in enumerate(signatures):
        if j!=blocked and m:
            distinct.setdefault(m,j)
    active = []
    for m in sorted(distinct,key=lambda q:(-q.bit_count(),q)):
        if not any((m&other)==m for other in active):
            active.append(m)
    alternatives = {i:[m for m in active if m>>i&1] for i in bits(full)}
    if not all(alternatives.values()):
        return None

    @lru_cache(None)
    def solve(todo):
        work["states"] += 1
        if solve.cache_info().misses>NODES:
            raise Limit
        if not todo:
            return ()
        group = min((alternatives[j] for j in bits(todo)),key=len)
        best = None
        for m in group:
            ids = tuple(sorted((distinct[m],*solve(todo&~m))))
            if best is None or (len(ids),ids)<(len(best),best):
                best = ids
            if len(best)==1:
                break
        return best
    try:
        return solve(full)
    finally:
        solve.cache_clear()


def ancestors(s,items,n):
    """Rebuild proofs by direct integer additions on the signed recipient.

    Independent of the discovery ledger, pivot masks and floor completion.
    Every proof term resolving to an offer must be licensed by its actual
    surviving options. Earlier levels can be used, current ones cannot.
    """
    full,levels = [],[]
    first = len(s.b.rows)+len(s.cuts)
    for wave,rows in items:
        tail = first+len(full)
        for t in rows:
            check(int(t["rank"])==n,"foreign source")
            p = int(t["modulus"])
            check(p in (2,3),"foreign field")
            lhs = Counter()
            rhs = 0
            depth = 1
            for j,w in parse_terms(t["multipliers"]).items():
                check(0<=j and 0<w<p,"bad coefficient")
                if j<len(s.b.rows):
                    body,b = s.b.rows[j]
                    b += int(j in s.c.raised)
                    check(b>0,"disabled base")
                elif j<first:
                    s.license(j)
                    body,b = s.cuts[j-len(s.b.rows)]
                elif j<tail:
                    body,b = full[j-first]
                    depth = max(depth,levels[j-first]+1)
                else:
                    i = j-tail
                    check(i in s.b.copies and i not in s.c.perfect,"invalid unary")
                    body,b = ((i,1),),s.c.paid.get(i,0)
                for i,a in body:
                    if i not in s.c.perfect:
                        lhs[i] += w*a
                rhs += w*b
            actual = parse_terms(t["body"])
            check(depth==int(t.get("depth",1))<=wave and rhs%p!=0,"bad level")
            check(lhs==Counter({i:p*c for i,c in actual.items()}) and
                  int(t["rhs"])==-(-rhs//p),"invalid cut")
            full.append((tuple(actual.items()),int(t["rhs"])))
            levels.append(depth)
    return full,levels


class Evidence:
    def __init__(self,s,cuts):
        self.s = s
        self.cuts = cuts
        self.strong = set()
        self.signatures = [0]*len(cuts)
        self.n = 0
        self.seen = set()
        self.a = np.zeros((len(cuts),len(s.b.copies)),dtype=np.int64)
        self.bounds = np.array([b*UNIT for a,b in cuts],dtype=np.int64)
        cols = {k:i for i,k in enumerate(s.b.copies)}
        for j,(body,rhs) in enumerate(cuts):
            check(UNIT*max(rhs,253*sum(v for _,v in body))<2**63,"PB overflow")
            for i,v in body:
                self.a[j,cols[i]] = v

    def add(self,r,ids):
        strict,used = audit(self.s,self.cuts,ids,r)
        if strict:
            check(used,"unnecessary menu")
            self.strong.add(tuple(sorted(used)))
        elif r["witness"]!="-":
            mask = self.bounds>self.a@point(self.s.b,r["witness"])
            key = mask.tobytes()
            if key not in self.seen:
                self.seen.add(key)
                for j in np.flatnonzero(mask):
                    self.signatures[j] |= 1<<self.n
                self.n += 1
        else:
            return False
        return True

    def best(self):
        return sorted(self.strong,key=lambda v:(len(v),v))


def minimize(run,s,fit):
    base = groups(run/"base.tsv",BASE)
    prices = groups(run/"prices.tsv",PRICE)
    menus = groups(run/"menu.tsv",MENU)
    chain = groups(run/"chain.tsv",HEADER)
    extras = groups(run/"chain-prices.tsv",TRIAL)
    path = run/"cover-prices.tsv"
    if fit:
        out = writer(path,COVER)
    else:
        source = records(path,COVER.split())
    summary = []
    # Audit every generated row independently, including unresolved cases.
    for n in sorted(base):
        k = s.setup(n)
        stages = [(1,menus[n])]
        for d in (2,3):
            stages.append((d,[t for t in chain[n] if int(t["wave"])==d]))
        cuts,levels = ancestors(s,stages,n)
        if not any(int(t["strict"]) for t in prices[n]+extras[n]):
            continue
        ev = Evidence(s,cuts)
        ev.add(base[n][0],())
        for t in prices[n]:
            ev.add(t,order(t["ids"]))
        for t in extras[n]:
            d,cap = int(t["wave"]),int(t["bound"])
            upto = sum(len(items) for stage,items in stages if stage<=d)
            allowed = tuple(i for i in range(upto) if not cap or levels[i]<=cap)
            ev.add(t,allowed)
        model = None
        lower = calls = 0
        work = Counter()
        status = "budget"
        try:
            while True:
                best = ev.best()
                upper = len(best[0])
                full = (1<<ev.n)-1
                candidate = hit(ev.signatures,full,-1,work)
                check(candidate and len(candidate)<=upper,"infeasible strict support")
                lower = len(candidate)
                blocked = -1
                if lower==upper:
                    if len(best)>1 and len(best[1])==upper:
                        status = "multiple"
                        break
                    # A different minimum omits at least one current ID.
                    for blocked in best[0]:
                        candidate = hit(ev.signatures,full,blocked,work)
                        if candidate and len(candidate)==lower:
                            break
                    else:
                        status = "unique"
                        break
                if calls>=ATTEMPTS:
                    break
                calls += 1
                key = (n,*s.k,calls,blocked,ev.n,encode(candidate))
                if fit:
                    if model is None:
                        model = Model(s,cuts)
                    line = (*key,*model.solve(candidate))
                    out.writerow(line)
                    r = dict(zip(COVER.split(),line,strict=True))
                else:
                    r = next(source)
                    check(list(r.values())[:8]==list(map(str,key)),"wrong candidate")
                if not ev.add(r,candidate):
                    status = "boundary"
                    break
        except Limit:
            status = "nodes"
        best = ev.best()
        second = best[1] if len(best)>1 and len(best[1])==len(best[0]) else ()
        summary.append((n,*s.k,max(levels),len(cuts),ev.n,calls,work["states"],lower,len(best[0]),
                        encode(best[0]),encode(second),status))
        print(n,calls,lower,len(best[0]),status,flush=True)
    if not fit:
        check(next(source,None) is None,"unused PB price")
    table(run/"d10-modes-minimum.tsv",RESULT,summary)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    minimize(a.run,current(a.run,a.data),a.fit)
