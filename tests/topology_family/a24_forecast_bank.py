"""Transfer previously purchased support conflicts, relicensing at the recipient."""
from argparse import ArgumentParser
import csv
from functools import lru_cache
import math
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_check import verify
from a19_repack_rows import Bank, CAP, Conditions, terms, parse_terms
from a20_coherence import literal
from a20_crossprice import Atlas
from a21_support import Supports
from a21_forecast_oracle import FIELDS, decode, encode, row
from a24_forecast_lp import population, order


PREVIOUS = ("control extra-385 extra-97 first menu parent-pairs siblings-first "
            "siblings-menu siblings unsplit")
PRICES = "rank box piece path active pivots numerator denominator strict packing"


def library(b,data):
    prior = data/"larch3-A23-B23.7YViPMG3"/"forecast"
    bank = set()
    for name in PREVIOUS.split():
        for r in records(prior/f"{name}-prices.tsv",FIELDS.split()):
            ids = decode(r["clauses"])
            for j in parse_terms(r["packing"]):
                if j>=len(b.rows):
                    q = ids[j-len(b.rows)]
                    check(len(q) in (2,3) and tuple(sorted(set(q)))==q,"invalid historical purchase")
                    bank.add(q)
    return sorted(bank)


class Screen:
    """Only import proper disjoint-hub triples and live pair conflicts."""
    def __init__(self,atlas,bank):
        self.support = Supports(atlas)
        self.bank = bank
        self.ids = sorted(set(i for q in bank for i in q))

    @lru_cache(maxsize=131072)
    def usable(self,*options):
        if not all(mask for j,mask in options):
            return False
        joint = self.support.support
        if len(options)==2:
            return not joint(*options)
        a,b,c = options
        ab,ac,bc = joint(a,b),joint(a,c),joint(b,c)
        if not (ab and ac and bc):
            return False
        return not (ab&ac and joint(b,a)&bc and joint(c,a)&joint(c,b))

    def legal(self,cond):
        live = {j:self.support.options(j,cond.drop) for j in self.ids}
        return {i for i,q in enumerate(self.bank) if self.usable(*(live[j] for j in q))}


class Warm:
    """Persist basis and sparsity. Never transfer authority from another signing."""
    def __init__(self,b,cuts):
        from a19_repack_fit import Fit
        self.model = Fit(b,"trees")
        self.model.add(cuts)
        self.cuts = cuts
        self.active = set(range(len(cuts)))

    def solve(self,c,active):
        model = self.model
        for i in sorted(self.active^active):
            j = i+model.size
            lower = self.cuts[i][1] if i in active else -math.inf
            check(model.h.changeRowBounds(j,lower,math.inf)==model.ok,"toggle failed")
            # Infeasibility fallback in Fit must also skip deactivated rows.
            model.rows[j] = self.cuts[i] if i in active else ((),0)
        self.active = active
        num,den,w = model.fit(c)
        return model.moves,num,den,int(num>den*CAP),terms(w)


def acquire(run,data,lo,hi,fit):
    panel = population(data)
    sequence = order(panel)
    atlas = Atlas(Bank(data))
    b = atlas.b
    bank = library(b,data)
    print("bank",len(bank),sum(len(q)==2 for q in bank),flush=True)
    table(run/f"library-{lo}.tsv","id clause",((j,encode([q])) for j,q in enumerate(bank)))
    cuts = [row(atlas,q) for q in bank]
    screen = Screen(atlas,bank)
    from a24_forecast_extra import additional
    additional(run,atlas,screen,panel,sequence,49 if lo==1 else 1,fit)
    path = run/f"bank-{lo}-prices.tsv"
    if fit:
        model = Warm(b,cuts)
        writer = csv.writer(path.open("w",buffering=1),delimiter="\t",lineterminator="\n")
        writer.writerow(PRICES.split())
    else:
        source = records(path,PRICES.split())
    closed = []
    for n in range(lo,hi+1):
        k = sequence[n-1]
        c = Conditions(b,*panel[k][0][:2])
        c.strengthen()
        active = screen.legal(c)
        address = (n,*k,len(active))
        if fit:
            result = (*address,*model.solve(c,active))
            r = dict(zip(PRICES.split(),result,strict=True))
            writer.writerow(result)
        else:
            r = next(source)
            check(list(r.values())[:5]==list(map(str,address)),"wrong bank address")
        for j in parse_terms(r["packing"]):
            if j<len(b.rows):
                continue
            idx = j-len(b.rows)
            check(idx in active,"unlicensed purchase")
            q = bank[idx]
            if len(q)==3:
                literal(atlas,c,q)
            else:
                check(atlas.conflict(c,*q),"foreign pair")
        if verify(b,c,r,len(b.rows),cuts):
            closed.append(k)
        if n==lo or (n-lo+1)%50==0 or n==hi:
            print("bank",n,"closed",len(closed),flush=True)
    if not fit:
        check(next(source,None) is None,"unused bank price")
    table(run/f"bank-{lo}-excluded.tsv","box piece path",sorted(closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("lo",type=int)
    p.add_argument("hi",type=int)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    acquire(args.run,args.data,args.lo,args.hi,args.fit)
