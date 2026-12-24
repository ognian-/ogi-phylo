"""Grow a charged projection. One wide integer tests every remaining site."""
from collections import Counter
from functools import lru_cache
from itertools import combinations

from a19_repack import check
from a19_repack_rows import terms

# At any level the marginal change in cell count is in [0,n]. The paid
# cost at a single site is in [0,628]. The bias and twice that many values
# must fit in each lane, including the test for an exact tie.
WIDTH = 12
BIAS = 1024
GROW = 'rank wave seed cases row cells floor bound paid'
WORK = ('rank wave seeds joined first second final trials extras discovered retained '
        'columns hits evaluations')
LIMIT = 16


def pack(values):
    return sum(x << (WIDTH*i) for i,x in enumerate(values))


def charge(bank, sites):
    return len(set(bank.proof.values(sites)))-1-sum(bank.proof.floor[i] for i in sites)


def shrink(bank, x, sites):
    key = sorted(sites)
    while True:
        before = len(key)
        for i in key[::-1]:
            trial = [j for j in key if i!=j]
            if charge(bank, trial)>sum(x[j] for j in trial):
                key = trial
        if before==len(key):
            return tuple(key)


class Growth:
    def __init__(self, bank, candidates):
        self.b = bank
        self.list = candidates
        self.sites = tuple(bank.copies)
        self.masks = [bank.patterns[i] for i in self.sites]
        self.high = pack([BIAS]*len(self.sites))
        self.entire = (1 << (bank.proof.n+1))-1
        check(bank.proof.n+1<BIAS,'too many observations')
        self.index = {i:j for j,i in enumerate(self.sites)}
        self.ones = pack([1]*len(self.sites))
        # One bit per lane per possible state for every observation.
        self.tips = [tuple(pack(int(r<len(m) and bool(m[r]&(1<<i))) for m in self.masks)
                           for r in range(4)) for i in range(bank.proof.n+1)]
        check(all(len(m)<=4 for m in self.masks),'unsupported alphabet')
        self.fees = lru_cache(262144)(self._fees)

    def _fees(self, c):
        a = b = d = e = 0
        while c:
            t = c & -c
            w,x,y,z = self.tips[t.bit_length()-1]
            a |= w
            b |= x
            d |= y
            e |= z
            c -= t
        return a+b+d+e-self.ones

    def split(self, cells, i):
        return tuple(v for u in cells for a in self.b.patterns[i] if (v:=u&a))

    def test(self, x, n, wave):
        costs = {i:self.b.proof.floor[i]+x[i] for i in self.sites}
        check(0<=min(costs.values())<=max(costs.values())<BIAS,'foreign allocation')
        budget = self.high+pack(costs.values())
        seeds = [g for g,v in self.list if sum(x[i] for i in g)==v and all(x[i] for i in g)]
        zeros = [i for i in self.sites if not x[i]]
        positions = [WIDTH*self.index[i] for i in zeros]
        live = len(self.sites)-len(zeros)
        modes = Counter()
        actual = {}
        def visit(cells, start, label, core):
            v = budget-sum(map(self.fees,cells))
            modes['trials'] += len(self.sites)-len(start)
            flags = self.high & ~v
            while flags:
                pos = flags & -flags
                flags -= pos
                i = self.sites[(pos.bit_length()-1)//WIDTH]
                check(i not in start,'repeated split')
                g = tuple(sorted((*start,i)))
                if g not in actual:
                    actual[g] = label,core
                modes['hits'] += 1
            return v
        before = self.fees.cache_info().misses
        for g in seeds:
            c = (self.entire,)
            for i in g:
                c = self.split(c,i)
            check(len(c)==1+sum(costs[i] for i in g),'not a tight seed')
            v = visit(c,g,'one',g)
            # Add two distinct zero-excess sites, both tight with the seed.
            tight = [i for i,j in zip(zeros,positions,strict=True) if (v>>j)&4095==BIAS]
            modes['first'] += len(tight)
            for k,i in enumerate(tight):
                d = self.split(c,i)
                pay = visit(d,(*g,i),'two',g)
                for j in tight[k+1:]:
                    if (pay>>(WIDTH*self.index[j]))&4095!=BIAS:
                        continue
                    e = self.split(d,j)
                    visit(e,(*g,i,j),'three',g)
                    modes['second'] += 1
        modes['final'] = modes['second']*(live-3)
        # Reprise every direct pair of distinct tight triples, including
        # unions that are too large to join by spanning trees.
        for g,h in combinations(seeds,2):
            u = tuple(sorted(set(g)|set(h)))
            cells = (self.entire,)
            for i in u:
                cells = self.split(cells,i)
            modes['joined'] += 1
            if len(cells)>1+sum(costs[i] for i in u):
                modes['extras'] += 1
                actual.setdefault(u,('union',g))
        rows = {}
        for u,(label,seed) in sorted(actual.items(),key=lambda z:(len(z[0]),z[0])):
            if any(set(q)<=set(u) for q in rows):
                continue
            g = shrink(self.b,x,u)
            rhs = charge(self.b,g)
            paid = sum(x[i] for i in g)
            floor = sum(self.b.proof.floor[i] for i in g)
            check(paid<rhs,'unlicensed packed detection')
            rows[g] = (n,wave,','.join(map(str,seed)),label,terms(dict.fromkeys(g,1)),
                       rhs+floor+1,floor,rhs,paid)
            if len(rows)>=LIMIT:
                break
        stats = (n,wave,len(seeds),modes['joined'],modes['first'],modes['second'],
                 modes['final'],modes['trials'],modes['extras'],len(actual),len(rows),
                 len(self.sites),modes['hits'],self.fees.cache_info().misses-before)
        return stats,list(rows.values())
