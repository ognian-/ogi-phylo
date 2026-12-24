"""Obtain and replay a lower price for the clades of any d10 tree costing at most 628."""
from collections import Counter
import math
from a19_repack import check,crosses
from a19_repack_rows import Bank,Conditions,CAP,DEN
from a24_volume import Factors
from a27_partition import moment


class Price:
    def __init__(self,bank,signs):
        need,ban = signs
        proof = bank.proof
        cond = Conditions(bank,need,ban)
        cond.strengthen()
        self.f = f = Factors(proof.n,need,frozenset())
        budget = CAP-bank.base
        cols = {i:j for j,i in enumerate(bank.copies)}
        bounds = self.bounds = [(cond.paid.get(i,0),0 if i in cond.perfect else budget//c)
                                for i,c in bank.copies.items()]
        rows = self.rows = []
        for j,(a,b) in enumerate(bank.rows):
            rhs = b+int(j in cond.raised)
            if rhs>0:
                rows.append((tuple((cols[i],c) for i,c in a),rhs))
        rows.append((tuple((cols[i],-c) for i,c in bank.copies.items()),-budget))
        self.soft = len(rows)-1
        self.bits = bits = {}
        obj = self.objective = [0]*len(cols)
        def variable(cost):
            j = len(bounds)
            bounds.append((0,1))
            obj.append(cost)
            return j

        for i in cols:
            if i in cond.paid or i in cond.perfect:
                continue
            # A zero excess character must display one whole projected
            # alternative, including all its marks. Duplicate options can
            # use the same physical clade indicator.
            grants = []
            for g in proof.single[i]:
                if g&ban or any(crosses(x,y) for x in g for y in need):
                    continue
                grant = variable(0)
                grants.append((grant,1))
                for x in sorted(g-need):
                    if x not in bits:
                        top = f.display(x)
                        check(0<top<f.total,'invalid free marginal')
                        bits[x] = variable(max(1,(f.total//top).bit_length()-1))
                    rows.append((((bits[x],1),(grant,-1)),0))
            check(grants,'no projection')
            rows.append((((cols[i],1),*grants),1))
        seen = []
        for x,j in bits.items():
            for y in seen:
                if crosses(x,y):
                    rows.append((((bits[y],-1),(j,-1)),-1))
            seen.append(x)

    def propose(self):
        from scipy.optimize._highspy._core import _Highs, HighsModelStatus, HighsStatus
        h = _Highs()
        ok = HighsStatus.kOk
        for flag,value in (('output_flag',False),('threads',1),('parallel','off'),('solver','simplex')):
            check(h.setOptionValue(flag,value)==ok,flag)
        # A paid slack on the score cap lets us recover a finite dual even
        # when this model already excludes the address. It is never required
        # in the integer certificate, where the target cap is imposed exactly.
        n = len(self.bounds)
        check(h.addCols(n+1,self.objective+[65536],[a for a,b in self.bounds]+[0],
                        [b for a,b in self.bounds]+[math.inf],0,[],[],[])==ok,'columns')
        start,ind,val,rhs = [],[],[],[]
        for j,(row,b) in enumerate(self.rows):
            start.append(len(ind))
            rhs.append(b)
            for i,c in row:
                ind.append(i)
                val.append(c)
            if j==self.soft:
                ind.append(n)
                val.append(1)
        check(h.addRows(len(start),rhs,[math.inf]*len(start),len(ind),start,ind,val)==ok,'rows')
        check(h.run()==ok and h.getModelStatus()==HighsModelStatus.kOptimal,'no proposal')
        return {j:round(y*DEN) for j,y in enumerate(h.getSolution().row_dual) if round(y*DEN)>0},h.getInfo().simplex_iteration_count

    def prove(self,prices):
        cost = Counter()
        floor = 0
        for j,p in prices.items():
            check(0<=j<len(self.rows) and 0<p<=10**18,'bad multiplier')
            row,b = self.rows[j]
            floor += p*b
            for i,v in row:
                cost[i] += p*v
        marks = set(self.bits.values())
        for i,(lo,hi) in enumerate(self.bounds):
            if i not in marks:
                floor -= max(cost[i]*lo,cost[i]*hi)
        return floor,{x:cost[i] for x,i in self.bits.items() if cost[i]>0}


def price_at(f,cert,scale):
    floor,load = cert
    den = 8*DEN
    # Round to nearest bit and explicitly debit every downward error.
    prices = {x:min(512,(v*scale+den//2)//den) for x,v in load.items()}
    lower = scale*floor-sum(max(0,scale*v-den*prices[x]) for x,v in load.items())
    threshold = max(0,-(-lower//den))
    prices = {x:v for x,v in prices.items() if v}
    if threshold>sum(prices.values()):
        return len(prices),threshold,0,0
    z = moment(f,prices)
    return len(prices),threshold,z,z>>threshold
