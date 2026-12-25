"""Simultaneous split counts for two adjacent rules.

Use the S34 signed port recurrence. Only local unresolved junctions
need the hierarchy on the four labels. A separate positive existence
test enumerates shared marker displays, port colors and pivots.
"""
from collections import Counter
from functools import lru_cache,reduce
from itertools import product
from math import prod
from operator import or_
from optimal import check
from s33_separator_oracle import D
from s35_separator_pair import Pair,allowed


@lru_cache(maxsize=131072)
def junction(needs,arms):
    """Refine the incident arms as an unrooted tree. Orient at the last arm."""
    whole = (1<<len(arms))-1
    full = whole>>1
    required = {full}
    for q in needs:
        if any(x&q and x&~q for x in arms):
            # One side must fit in a single arm. Resolve the demand
            # inside that arm, leaving the incident vertex unrestricted.
            if sum(bool(x&q)for x in arms)!=1 and sum(bool(x&~q)for x in arms)!=1:
                return 0
            continue
        mask = sum(1<<j for j,x in enumerate(arms)if x&q)
        if mask&~full:
            mask ^= whole
        if not mask or mask&~full:
            return 0
        if mask.bit_count()>1:
            required.add(mask)
    live = {1<<j for j in range(len(arms)-1)}
    answer = 1
    for m in sorted(required):
        children = {x for x in live if x&m==x}
        if sum(children)!=m:
            return 0
        answer *= D[len(children)]
        live.difference_update(children)
        live.add(m)
    return answer


class Adjacent(Pair):
    def together(self,a,b,c,*,present=(),absent=(),cap=500000,needs=(1,2,3,4,8)):
        _,present,absent = self.query(a,b,present,absent)
        if c<=0 or c&(a|b) or c>=self.ua:
            raise ValueError('bad third group')
        parts = a,b,c,self.universe^(a|b|c)
        check(set(needs)<={1,2,3,4,8},'incompatible query')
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

    def witnesses(self,present=(),absent=(),limit=500000):
        """Generate constraints for each simultaneous assignment. No counting by sum."""
        self.query(1,2,present,absent)
        choices = []
        for e in self.edge[1:]:
            allow = []
            if e not in present and self.marks[e]==1:
                allow.append(-1)
            if e not in absent:
                allow.extend([0,1])
            choices.append(allow)
        steps = 0
        for labels in product(*choices):
            pieces = {}
            root = [0]*self.m
            for i,port in enumerate((-1,*labels)):
                if i:
                    root[i] = i if port>=0 else root[self.parent[i]]
                pieces.setdefault(root[i],[]).append(i)
            for pivots in product(*pieces.values()):
                steps += 1
                if steps>limit:
                    raise ValueError('assignment limit')
                required = {self.tips}
                def split(x):
                    x ^= self.universe if x&self.ua else 0
                    if x.bit_count()>1:
                        required.add(x)
                for (j,members),p in zip(pieces.items(),pivots,strict=True):
                    colors = [sum(self.fixed[i][c] for i in members) for c in (0,1)]
                    for i in members:
                        for k in self.below[i]:
                            if labels[k-1]>=0:
                                colors[labels[k-1]] |= self.edge[k]
                    if j:
                        split(self.edge[j])
                        colors[labels[j-1]] |= self.universe^self.edge[j]
                    check(sum(colors)==self.universe and not colors[0]&colors[1],'bad assignment')
                    split(colors[0])
                    for i in members:
                        if i==j:
                            continue
                        away = self.edge[i] ^ (self.universe if self.subtree[i]>>p&1 else 0)
                        for x in colors:
                            split(x&away)
                yield labels,pivots,tuple(sorted(required))


def accessible(constraints,clade):
    return all(not (x&clade and x&~clade and clade&~x) for x in constraints)


def resolve(n,need):
    """Count all binary refinements of a compatible named hierarchy."""
    by_size = sorted({(1<<n)-1,*need})
    live = {1<<i for i in range(n)}
    total = 1
    for m in by_size:
        kids = {x for x in live if x&m==x}
        if sum(kids)!=m:
            return 0
        total *= D[len(kids)]
        live.difference_update(kids)
        live.add(m)
    return total
