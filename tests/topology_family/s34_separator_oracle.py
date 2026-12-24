"""Signed colored separator count. No production intervals or child orbits.

Use an inclusion-exclusion over legal signal assignments. The two fixed
entry masses each include trees that permit both entry states. Every
transfer of an internal group subtracts one overcount. The last hidden
state has no distinguished color. Subtract adjacent pivot ties explicitly.
"""
from collections import Counter
from functools import lru_cache,reduce
from itertools import product
from math import prod
from operator import or_

from optimal import check
from s33_separator_oracle import anatomy,D,prepare


def pure(mask):
    return mask.bit_count()==1


@lru_cache(maxsize=16384)
def resolve(branches,exterior):
    # Regard all branch ends as terminals, including the exterior.
    # A mixed unit can occur only once, opposite a monochrome exterior.
    counts=Counter((*branches,exterior))
    if len(counts)==1:
        return D[len(branches)] if pure(exterior) else 0
    mixed=[x for x in counts if not pure(x)]
    if not mixed:
        return prod(D[k] for k in counts.values())
    if len(mixed)==1 and len(counts)==2 and counts[mixed[0]]==1:
        return D[len(branches)]
    return 0


def around(x,y,border=0):
    return resolve(x,reduce(or_,y,border))*resolve(y,reduce(or_,x,border))


def triple(x,y,z):
    a,b,c=(reduce(or_,q) for q in (x,y,z))
    return resolve(x,b|c)*resolve(y,a|c)*resolve(z,a|b)


def fixed(x,y,z):
    return -triple(x,y,z) if z else around(x,y)


class Signed:
    """Distinct marker membership signatures define the tree."""
    def __init__(self,rows,signal):
        self.rows=rows
        self.n=len(rows)-1
        self.universe=(1<<(self.n+1))-1
        prepare(self.n+1)
        edge,self.marks,self.below,sizes,self.score=anatomy(rows,signal)
        self.edge=edge
        self.domains=[(1<<self.n)-1,*edge[1:]]
        self.own=[]
        for i,mask in enumerate(self.domains):
            local=mask^sum(edge[j] for j in self.below[i])
            lists=[[],[]]
            while local:
                t=local&-local
                lists[rows[t.bit_length()][signal]!=rows[0][signal]].append(t)
                local^=t
            check(list(map(len,lists))==sizes[i],"different bags")
            self.own.append(lists)

    def calculate(self,a=0,b=0,*,present=(),absent=(),cap=500000):
        parts=tuple(x for x in (a,b,self.universe^a^b) if x)
        check(a>=0 and b>=0 and a|b < 1<<self.n and not a&b,"bad query")

        def tag(mask):
            return sum(1<<j for j,x in enumerate(parts) if mask&x)

        side=[tag(m) for m in self.domains]
        other=[tag(self.universe^m) for m in self.domains]
        # H records the terminal labels passed out on both sides.
        # R records the two terminal labels passed into this subtree.
        H,R,inc={},{},{}
        visits=0
        for i in reversed(range(len(side))):
            display=self.edge[i] not in absent and (pure(side[i]) or pure(other[i]))
            broken=i and self.marks[self.edge[i]]==1 and self.edge[i] not in present
            origin=[tuple(tag(t) for t in group) for group in self.own[i]]
            port=other[i]
            pairs=[]
            if broken:
                for left,right in product(range(1,port+1),repeat=2):
                    if left|right!=port:
                        continue
                    if (pure(left) or pure(right|side[i])) and (pure(right) or pure(left|side[i])):
                        pairs.append((left,right))
            H[i],R[i],inc[i]=Counter(),Counter(),[0,0,0]
            choices=[]
            for j in self.below[i]:
                options=[]
                for c,w in enumerate(inc[j]):
                    if w:
                        options.append((c,(side[j],),w))
                for key,w in H[j].items():
                    if w:
                        options.append((3,key,w))
                if any(R[j].values()):
                    options.append((4,(j,),1))
                choices.append(options)
            for pick in product(*choices):
                visits+=1
                if visits>cap:
                    raise ValueError("signed assignment limit")
                arms=[list(origin[0]),list(origin[1]),[],[],[]]
                weight=1
                for d,z,mass in pick:
                    weight*=mass
                    if d==3:
                        arms[0].append(z[0])
                        arms[1].append(z[1])
                    else:
                        arms[d].extend(z)
                x,y,z,_,jump=map(tuple,arms)
                if len(jump)>1 or (jump and z):
                    continue
                a0,b0=reduce(or_,x),reduce(or_,y)
                if jump:
                    j=jump[0]
                    def proceed(l,r):
                        return weight*R[j][reduce(or_,l),reduce(or_,r)]*around(l,r,side[j])
                    if display:
                        inc[i][0]+=proceed(x+(port,),y)
                        inc[i][1]+=proceed(x,y+(port,))
                    for l,r in pairs:
                        R[i][l,r]+=proceed(x+(l,),y+(r,))
                    continue
                if display:
                    inc[i][0]+=weight*fixed(x+(port,),y,z)
                    inc[i][1]+=weight*fixed(x,y+(port,),z)
                    inc[i][2]+=weight*triple(x,y,z+(port,))
                if broken and not z:
                    H[i][a0,b0]+=weight*around(x,y,port)
                for l,r in pairs:
                    term=fixed(x+(l,),y+(r,),z)
                    if not z and (pure(a0|l) or pure(b0|r)):
                        term-=around(x,y,port)
                    R[i][l,r]+=weight*term
            check(0<=inc[i][2]<=min(inc[i][:2]) and all(x>=0 for x in R[i].values()),"invalid signed row")
        return inc[0][0],visits
