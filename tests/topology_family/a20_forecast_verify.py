"""Integer replay of held-out signed trials and restricted-menu counterfactuals."""
from fractions import Fraction
from math import ceil, lcm

from a19_repack import check, parse, records, table, tags
from a19_repack_rows import CAP, Conditions, terms, parse_terms
from a19_repack_check import verify
from a19_repack_fit import Fit


def feasible(bank, cond, point, den):
    check(den > 0 and point.keys() <= bank.copies.keys() and point.keys().isdisjoint(cond.perfect),
          "unknown or perfect site charged")
    check(all(point.get(i,0) >= lb*den for i,lb in cond.paid.items()), "unpaid site")
    check(all(sum(point.get(i,0)*c for i,c in a) >= den*(b+int(j in cond.raised))
              for j,(a,b) in enumerate(bank.rows)), "violated inequality")
    return bank.base*den+sum(bank.copies[i]*x for i,x in point.items())


def integral_point(bank, cond, raw):
    vals = {i:max(cond.paid.get(i,0),x) for i,x in raw.items() if i not in cond.perfect}
    for eps in (0,10000,10**7):
        if eps:
            rat = {i:Fraction(x).limit_denominator(eps) for i,x in vals.items()}
            den = lcm(*(x.denominator for x in rat.values()))
            point = {i:int(x*den) for i,x in rat.items()}
        else:
            den = 10**9
            point = {i:ceil(den*x-1e-4) for i,x in vals.items()}
        for j,(a,b) in enumerate(bank.rows):
            rem = den*(b+int(j in cond.raised))-sum(point.get(i,0)*c for i,c in a)
            if rem>0:
                point[next(i for i,c in a if i in point)] += rem
        point = {i:x for i,x in point.items() if x}
        num = feasible(bank,cond,point,den)
        if num <= CAP*den:
            return num,den,point
    raise AssertionError("ambiguous LP endpoint")


class Certify:
    def __init__(self, bank, run, label, refit):
        self.bank = bank
        self.path = run / f"ablate-{label}.tsv"
        self.fit = Fit(bank,"trees") if refit else None
        self.receipts = [] if refit else records(self.path)
        self.pairs = {j:q for q,j in bank.pair_id.items()}
        self.known = {j for j,q in self.pairs.items() if 335 in q}
        self.methods = {}

    def close(self):
        if self.fit:
            table(self.path,"trial retained kind numerator denominator strict pivots packing",self.receipts)
        else:
            check(next(self.receipts,None) is None,"unused restricted price")

    def decide(self, line, enabled, cond):
        if self.fit:
            num,den,w = self.fit.fit(cond)
            strict = int(num > CAP*den)
            if not strict:
                num,den,w = integral_point(self.bank,cond,self.fit.point)
            item = (line,tags(enabled),"dual" if strict else "primal",num,den,strict,self.fit.moves,terms(w))
            self.receipts.append(item)
            raw = dict(zip("trial retained kind numerator denominator strict pivots packing".split(),map(str,item)))
        else:
            raw = next(self.receipts)
        check((int(raw["trial"]),raw["retained"]) == (line,tags(enabled)),"changed LP or sign")
        if raw["kind"]=="dual":
            check(verify(self.bank,cond,raw,len(self.bank.rows)),"unproved restricted price")
            return True,int(raw["pivots"])
        num = feasible(self.bank,cond,parse_terms(raw["packing"]),int(raw["denominator"]))
        check(raw["kind"]=="primal" and raw["strict"]=="0" and
              num==int(raw["numerator"])<=CAP*int(raw["denominator"]),"wrong primal point")
        return False,int(raw["pivots"])

    def test(self, line, parent, row, forecasts, fresh):
        # A19 trial menus and the wave-eight ledger have independent complete
        # replay. Rebuild every possible loss here. Fresh probes require full replay.
        bank = self.bank
        cost = {name:(0,0) for name in forecasts}
        self.methods = cost
        need,ban = parent[:2]
        yes,no = parse(row["present"]),parse(row["absent"])
        strict = row["strict"]=="1"
        packing = parse_terms(row["packing"])
        part = {j:v for j,v in packing.items() if j in self.pairs}
        possible = (strict and part and
                    int(row["numerator"])-sum(part.values())<=CAP*int(row["denominator"]))
        if fresh or possible:
            _,out,updated,left = bank.screen.close(need|yes,ban|no,True)
            check(out==row["pressure"] and int(row["left"])==left and
                  updated-need-yes==parse(row["additions"]),"wrong trial")
            if out in ("cross","debit"):
                check(strict and not packing and not int(row["denominator"]),"spurious price")
            else:
                cond = Conditions(bank,updated,ban|no)
                cond.strengthen()
                check(verify(bank,cond,row,len(bank.rows))==strict,"wrong full result")
        if not possible:
            return part,set()
        # Price deletion at fixed scale reduces the bound by at most the deleted RHS.
        # Resolve every potential loss with a separate exact witness or strict dual.
        active = cond.raised & self.pairs.keys()
        plain = cond.raised - active
        memo, losses = {},set()
        for name,ids in forecasts.items():
            kept = frozenset(active & ids)
            if int(row["numerator"])-sum(v for j,v in part.items() if j not in kept)>CAP*int(row["denominator"]):
                continue
            if kept not in memo:
                cond.raised = plain | kept
                memo[kept] = self.decide(line,kept,cond)
            decision,pivots = memo[kept]
            cost[name] = (1,pivots)
            if not decision:
                losses.add(name)
        check(not losses or "none" in losses,"reversed exact order")
        return part, losses
