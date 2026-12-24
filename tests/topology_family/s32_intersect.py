"""Signed clade expansion for simultaneous convexity, including the UA.

The indicator of one skeleton requires its edge splits and forbids
a cherry of incident ports at any color. Multiply indicators by union
of required masks and discard incompatible conjunctions. No score above
the sum of floors is certified by this calculation.
"""
from collections import Counter
from functools import lru_cache
from itertools import combinations

from s32_cores import OneSite, canonical, refinements


class Limit(Exception):
    """The product was refused. Never interpret this as an empty family."""


def compatible(x,y):
    return (x&y) in (0,x,y)


def extend(terms,marks):
    for x in marks:
        if x not in terms:
            if not all(compatible(x,y) for y in terms):
                return None
            terms = terms|{x}
    return terms


def indicator(f):
    """Compile the pointwise zero/one function of one column."""
    full = f.ua-1
    terms = Counter()
    for edges,local,_ in f.programs:
        # A conditioned index has already filtered the skeleton choices.
        # Keep the additional physical cuts imposed within its colors.
        fixed = edges.union(*(v.marks for v in local))
        required = frozenset(m for m in fixed if m.bit_count()>1 and m!=full)
        banned = sorted({canonical(x|y,f.full,f.ua) for v in local
                         for x,y in combinations(v.ports,2)})
        # A nonempty port-only clade of size >=2 has a port cherry.
        for bits in range(1<<len(banned)):
            key = extend(required,(m for j,m in enumerate(banned) if bits>>j&1))
            if key is not None:
                terms[key] += (-1)**bits.bit_count()
    return {k:x for k,x in terms.items() if x}


@lru_cache(maxsize=16384)
def mass(n,terms):
    return refinements(n,terms)


class Intersection:
    """Exact counts at the sum of site floors, with a term-product limit."""
    def __init__(self,ua,tips,limit=1_000_000):
        self.n = n = len(tips)
        if n<2 or not ua or any(len(x)!=len(ua) or set(x)-set("ACGT") for x in [ua,*tips]):
            raise ValueError("invalid alignment")
        factors = {}
        self.score = 0
        for col in zip(ua,*tips,strict=True):
            partition = tuple(sorted(sum(1<<i for i,y in enumerate(col) if y==x) for x in set(col)))
            self.score += len(partition)-1
            if partition in factors or sum(m.bit_count()>1 for m in partition)<2:
                continue
            factors[partition] = indicator(OneSite(col[0],"".join(col[1:])))
        self.products = 0
        self.peak = 1
        self.terms = {frozenset():1}
        for key in sorted(factors,key=lambda k:(len(factors[k]),k)):
            factor = factors[key]
            self.products += len(factor)*len(self.terms)
            if self.products>limit:
                raise Limit("joint product budget")
            merged = Counter()
            for a,x in self.terms.items():
                for b,y in factor.items():
                    z = extend(a,b)
                    if z is not None:
                        merged[z] += x*y
            self.terms = {k:v for k,v in merged.items() if v}
            self.peak = max(self.peak,len(self.terms))
            if not self.terms:
                break
        self.count = self.support()

    def support(self,*marks):
        full = (1<<self.n)-1
        if any(not isinstance(x,int) or x<=0 or x>full for x in marks):
            raise ValueError("invalid clade")
        return sum(weight*mass(self.n,z) for term,weight in self.terms.items()
                   if (z:=extend(term,marks)) is not None)

    def rule(self,x,y):
        if not x or not y or x&y:
            raise ValueError("bad rule")
        return self.support(x,y,x|y)
