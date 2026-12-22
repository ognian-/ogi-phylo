"""Price transfer between menus on the same d10 signed address.

Sparsify only the +1 debit on an omitted triple. All underlying event
floors and all site loads are retained. The converse shortcut interpolates
two complete feasible points with a single common rational coefficient.
"""
from fractions import Fraction
from itertools import combinations
from a19_repack import check
from a19_repack_rows import CAP, parse_terms
from a20_separate import UNIT
from a21_forecast_oracle import decode


def dual_support(start, result):
    ids = decode(result["clauses"])
    return {ids[j-start]:v for j,v in parse_terms(result["packing"]).items()
            if j>=start and len(ids[j-start])==3}


def margin(result):
    return int(result["numerator"])-CAP*int(result["denominator"])


def join(left, right, offers):
    """Return one exact mixture coefficient on the right, or None."""
    low,high = Fraction(0),Fraction(1)
    for q in offers:
        # Positive x means the left point needs another x/UNIT changes.
        x = left[q]
        y = right[q]
        if x>0 and y>0:
            return None
        if x>0:
            low = max(low,Fraction(x,x-y))
        if y>0:
            high = min(high,Fraction(-x,y-x))
        if low>high:
            return None
    return low


class Library:
    def __init__(self, domain, candidates):
        self.domain = domain
        self.candidates = candidates
        self.duals = {}
        self.points = {}

    def add(self, name, result):
        check(name not in self.duals and name not in self.points,"duplicate price")
        if result["strict"]=="1":
            charge = dual_support(len(self.domain.bank.rows),result)
            check(charge and margin(result)>0,"no necessary triple debit")
            self.duals[name] = (result,charge)
        else:
            gap = self.domain.gaps(parse_terms(result["witness"]))
            self.points[name] = {q:UNIT-sum(gap[j] for j in q) for q in self.candidates}

    def find(self, offers):
        for name,(_,charge) in self.duals.items():
            if charge.keys()<=offers:
                return "support",name,"-",Fraction(0)
        for name,x in self.points.items():
            if all(x[q]<=0 for q in offers):
                return "point",name,"-",Fraction(0)
        for name,(result,charge) in self.duals.items():
            if sum(v for q,v in charge.items() if q not in offers)<margin(result):
                return "floors",name,"-",Fraction(0)
        for i,j in combinations(self.points,2):
            weight = join(self.points[i],self.points[j],offers)
            if weight is not None:
                return "segment",i,j,weight
        return None

    def certify(self, offers, selected):
        """Check each recipient, including reused point convex combinations."""
        kind,a,b,weight = selected
        if a in self.duals:
            result,charge = self.duals[a]
            check(kind in ("solve","support","floors") and b=="-","wrong proof type")
            loss = sum(v for q,v in charge.items() if q not in offers)
            check((kind=="floors")==bool(loss) and margin(result)>loss,"insufficient margin")
            # Alternatively, one can replace each omitted triple by its three
            # individual event bounds in the packing: coefficients coincide and
            # the RHS falls by exactly one. This includes singleton z_i >= 0.
            used = frozenset(charge.keys() & offers)
            check(used,"strict from binary control alone")
            return True,used,loss,margin(result)-loss,int(result["denominator"])
        check(kind in ("solve","point","segment") and
              ((kind=="segment" and b in self.points and 0<weight<1) or
               (kind!="segment" and b=="-" and weight==0)),"bad point mix")
        x = self.points[a]
        y = x if b=="-" else self.points[b]
        u,v = weight.numerator,weight.denominator
        check(all((v-u)*x[q]+u*y[q]<=0 for q in offers),"unpaid recipient demand")
        return False,frozenset(),0,0,0
