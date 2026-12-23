"""Search for rank-one Chvatal-Gomory cuts on a signed integral site ledger.

Indices 0..m-1 address the inherited price matrix, then all history slots,
then unary floors by site. Proposals are checked by ordinary integer sums,
independently of modular elimination and scoring.
"""
from collections import Counter
from dataclasses import dataclass
from random import Random
from a19_repack import check
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a23_forecast_circuits import add, bits


@dataclass(frozen=True)
class Face:
    body: tuple
    rhs: int
    slack: int
    price: int


def value(row,witness):
    body,rhs = row
    return sum(a*witness.get(i,0) for i,a in body)-UNIT*rhs


class Ledger:
    def __init__(self,s,r):
        self.s = s
        self.offset = len(s.b.rows)+len(s.cuts)
        self.point = parse_terms(r["witness"])
        self.scale = int(r["denominator"])
        paid = s.c.paid
        weights = parse_terms(r["packing"])
        left = {i:self.scale*v for i,v in s.b.copies.items() if i not in s.c.perfect}
        self.faces = {}
        for j in [*range(len(s.b.rows)),*(len(s.b.rows)+i for i in sorted(s.active))]:
            if j<len(s.b.rows):
                body,b = s.b.rows[j]
                b += int(j in s.c.raised)
            else:
                body,b = s.cuts[j-len(s.b.rows)]
            if not b:
                continue
            body = tuple((i,a) for i,a in body if i in left)
            w = weights.get(j,0)
            if w:
                for i,a in body:
                    left[i] -= a*w
            if b<=sum(paid.get(i,0)*a for i,a in body):
                continue
            slack = value((body,b),self.point)
            if slack<UNIT:
                self.faces[j] = Face(body,b,slack,w)
        for i,w in left.items():
            lo = paid.get(i,0)
            self.faces[self.offset+i] = Face(((i,1),),lo,self.point.get(i,0)-lo*UNIT,w)
        check(all(min(f.slack,f.price)>=0 for f in self.faces.values()),"infeasible source")

    def prove(self,proof,authorize=True):
        p,*mult = proof
        check(p in (2,3) and mult and len({j for j,t in mult})==len(mult),"invalid lift support")
        body = Counter()
        rhs = 0
        for j,t in mult:
            check(0<t<p and j in self.faces,"invalid lift term")
            if authorize and j<self.offset:
                self.s.license(j)
            face = self.faces[j]
            for i,a in face.body:
                body[i] += t*a
            rhs += t*face.rhs
        check(rhs%p and all(v%p==0 for v in body.values()),"invalid integer rounding")
        return tuple(sorted((i,a//p) for i,a in body.items())),(rhs+p-1)//p

    def gain(self,proof):
        # Exchange t units of each premise for p copies of the new cut.
        # Unary prices are the unused column capacities of this receipt.
        p,*mult = proof
        residue = sum(t*self.faces[j].rhs for j,t in mult)%p
        return (p-residue)*min(self.faces[j].price//t for j,t in mult)

    def search(self,rank):
        # Do not let a cost-free coordinate absorb a pivot. Complete each
        # residue there by adding a NONNEGATIVE multiple of its unary floor.
        paid = self.s.c.paid
        zero = {j-self.offset for j,f in self.faces.items() if j>=self.offset and not f.slack}
        kept = {}
        for j,f in self.faces.items():
            if f.slack>=UNIT or j-self.offset in zero:
                continue
            key = f.body,f.rhs
            if key not in kept or f.price>self.faces[kept[key]].price:
                kept[key] = j
        order = sorted(kept.values(),key=lambda j:(-self.faces[j].price,self.faces[j].slack,j))
        priorities = [order,sorted(order,key=lambda j:(self.faces[j].slack,len(self.faces[j].body),j))]
        rng = Random(251800+rank)
        for _ in range(1):
            priorities.append(sorted(order,key=lambda j:self.faces[j].slack+rng.randrange(UNIT//8)))
        out = {}
        for p in (2,3):
            rows = {}
            for j in order:
                f = self.faces[j]
                b = f.rhs-sum(a*paid.get(i,0) for i,a in f.body if i in zero)
                x,y = int(b%p==1),int(b%p==2)
                for i,a in f.body:
                    if i not in zero:
                        if a%p==1:
                            x |= 1<<i
                        elif a%p==2:
                            y |= 1<<i
                rows[j] = x,y
            candidates = set()
            for priority in priorities:
                candidates.update(eliminate(p,rows,priority))
            for support in sorted(candidates):
                if sum(t*self.faces[j].slack for j,t in support)>=(p-1)*UNIT:
                    continue
                residue = Counter()
                for j,t in support:
                    for i,a in self.faces[j].body:
                        if i in zero:
                            residue[i] += t*a
                proof = (p,*support,*((self.offset+i,-v%p) for i,v in sorted(residue.items()) if v%p))
                cut = self.prove(proof,False)
                if value(cut,self.point)>=0:
                    continue
                best = out.get(cut)
                if not best or (self.gain(proof),-len(proof))>(self.gain(best),-len(best)):
                    out[cut] = proof
        return out


def eliminate(p,rows,order):
    """All inconsistent fundamental circuits of a pivot order, both F3 scalings."""
    basis = {}
    for k,j in enumerate(order):
        a,b = rows[j]
        x,y = 1<<k,0
        while (a|b)>1 and (x|y).bit_count()<=12:
            i = (a|b).bit_length()
            if b.bit_length()==i:
                a,b,x,y = b,a,y,x
            if i not in basis:
                basis[i] = a,b,x,y
                break
            l,m,u,v = basis[i]
            if p==2:
                a ^= l
                x ^= u
            else:
                a,b = add(a,b,m,l)
                x,y = add(x,y,v,u)
        if (a|b)==1 and (x|y).bit_count()<=12:
            q = tuple(sorted((order[t],1 if x>>t&1 else 2) for t in bits(x|y)))
            yield q
            if p==3:
                yield tuple((j,p-w) for j,w in q)
