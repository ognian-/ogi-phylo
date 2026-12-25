"""Exact simultaneous counts for arbitrary compatible named split requirements.

Label terminals by membership in every requested clade. Preserve these
unions through each signed port. A crossing exposed split kills that
summand. S36's local refinement works for any laminar family of labels.
"""
from collections import Counter,defaultdict
from functools import lru_cache,reduce
from itertools import product,combinations
from operator import or_
from optimal import check
from s35_separator_pair import allowed
from s36_adjacent import Adjacent,junction,accessible


def labels(universe,demands):
    partition=defaultdict(int)
    for i in range(universe.bit_length()):
        leaf=1<<i
        profile=tuple(j for j,v in enumerate(demands)if leaf&v)
        partition[profile]|=leaf
    parts=tuple(partition.values())
    needs=tuple(sum(1<<j for j,t in enumerate(parts)if x&t) for x in demands)
    check(sum(parts)==universe and all(x==sum(t for j,t in enumerate(parts)if k>>j&1)
          for x,k in zip(demands,needs,strict=True)),'incorrect quotient')
    return parts,needs


def subsets(x):
    v=x
    while v:
        yield v
        v=(v-1)&x
    yield 0


@lru_cache(maxsize=16384)
def outside(needs,side,port):
    """Cover, with possible overlap, exactly the occupied exterior colors."""
    options=[]
    for a in subsets(port):
        if not a:
            break
        missing=port^a
        if not allowed(needs,a,missing|side):
            continue
        for dup in subsets(a):
            b=missing|dup
            if b and allowed(needs,a,b|side) and allowed(needs,b,a|side):
                options.append((a,b))
    return tuple(options)


class Hierarchy(Adjacent):
    def joint(self,clades,*,present=(),absent=(),cap=500000):
        _,present,absent=self.query(1,2,present,absent)
        demands=tuple(sorted(set(clades)))
        if any(not isinstance(x,int)or x<=0 or x>=self.ua for x in demands):
            raise ValueError('invalid named clade')
        if any((x&y) not in (0,x,y)for x,y in combinations(demands,2)):
            return 0,0
        parts,needs=labels(self.universe,demands)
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
        # At a broken port each of its two sides carries a set of labels.
        H,R,inc={},{},{}
        visits=0
        for i in reversed(range(len(side))):
            display=self.edge[i] not in absent and allowed(needs,side[i],other[i])
            broken=i and self.marks[self.edge[i]]==1 and self.edge[i] not in present
            origin=[tuple(tag(t) for t in group) for group in self.own[i]]
            port=other[i]
            pairs=outside(needs,side[i],port) if broken else ()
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
