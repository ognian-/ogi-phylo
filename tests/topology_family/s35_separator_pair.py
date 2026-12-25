"""Count any chosen subset of the three query splits.

Uses the inclusive-entry and moving-port inclusion-exclusion of S34.
Two demanded splits permit an arbitrary binary path between them.
No central-component reduction or pivot proof is used here.
"""
from collections import Counter
from functools import lru_cache, reduce
from itertools import product
from operator import or_

from optimal import check
from s33_separator_oracle import D
from s35_separator import Joint


@lru_cache(maxsize=256)
def allowed(needs,x,y):
    # The incident edge cannot cross any one of the demanded splits.
    return all(not (x&bit and y&bit and x&~bit and y&~bit) for bit in needs)


@lru_cache(maxsize=65536)
def junction(needs,arms):
    # Include the parent stem. For each requested split, group all
    # terminals on its inside unless the split lies inside a single unit.
    remaining = len(arms)
    answer = 1
    for bit in needs:
        if any(x&bit and x&~bit for x in arms):
            hits = [x for x in arms if x&bit]
            if len(hits)!=1 and sum(bool(x&~bit) for x in arms)!=1:
                return 0
            continue
        k = arms.count(bit)
        check(k>0,"lost demanded color")
        answer *= D[k]
        remaining -= k-1
    return answer*D[remaining-1]


class Pair(Joint):
    def support(self,a,b,required=7,*,present=(),absent=(),cap=500000):
        parts,present,absent = self.query(a,b,present,absent)
        if not 0<=required<=7:
            raise ValueError("invalid required query mask")
        needs = tuple(x for x in (1,2,4) if x&required)
        def resolve(branches,exterior):
            return junction(needs,tuple(sorted((*branches,exterior))))
        def around(x,y,border=0):
            return resolve(x,reduce(or_,y,border))*resolve(y,reduce(or_,x,border))
        def triple(x,y,z):
            a,b,c = (reduce(or_,q) for q in (x,y,z))
            return resolve(x,b|c)*resolve(y,a|c)*resolve(z,a|b)
        def fixed(x,y,z):
            return -triple(x,y,z) if z else around(x,y)
        def tag(mask):
            return sum(1<<j for j,x in enumerate(parts) if mask&x)

        side=[tag(m) for m in self.domains]
        other=[tag(self.universe^m) for m in self.domains]
        # H records the terminal labels passed out on both sides.
        # R records the two terminal labels passed into this subtree.
        H,R,inc={},{},{}
        visits=0
        for i in reversed(range(len(side))):
            display=self.edge[i] not in absent and allowed(needs,side[i],other[i])
            broken=i and self.marks[self.edge[i]]==1 and self.edge[i] not in present
            origin=[tuple(tag(t) for t in group) for group in self.own[i]]
            port=other[i]
            pairs=[]
            if broken:
                for left,right in product(range(1,port+1),repeat=2):
                    if left|right!=port:
                        continue
                    if allowed(needs,left,right|side[i]) and allowed(needs,right,left|side[i]):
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
                    if not z and allowed(needs,a0|l,b0|r):
                        term-=around(x,y,port)
                    R[i][l,r]+=weight*term
            check(0<=inc[i][2]<=min(inc[i][:2]) and all(x>=0 for x in R[i].values()),"invalid signed row")
        return inc[0][0],visits
