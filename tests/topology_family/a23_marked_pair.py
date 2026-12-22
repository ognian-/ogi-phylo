"""A23 two-site W charts, with optional clipping of both score coordinates.

The two terminal masks and the exact joint excess follow one unordered
resolution. The mark polynomial is signed until a mandatory node is closed.
"""
from argparse import ArgumentParser
from collections import Counter
import ctypes
from functools import cache
from pathlib import Path
from resource import getrusage, RUSAGE_SELF
from time import perf_counter
from a21_marked import check, f, table
from a23_marked_input import menus, PAIR

def index(x,y):
    return 3*(x-1)+(y-1)


def stem_cost(q,stem):
    return int(not ((1+q//3)&stem[0])),int(not ((1+q%3)&stem[1]))


class Engine:
    """One chart workspace per process. Finish a menu before opening the next."""
    def __init__(self, library, budget, clipped, weights):
        self.budget,self.clipped,self.weights = budget,clipped,weights
        check(0<=budget<=5 and len(weights)==2 and all(1<=w<=8 for w in weights),'bad chart parameters')
        lib = ctypes.CDLL(str(library.resolve()))
        lib.init_chart.argtypes = [ctypes.c_uint]*4
        lib.init_chart.restype = None
        lib.metrics.argtypes = [ctypes.POINTER(ctypes.c_uint64)]
        lib.metrics.restype = None
        lib.chart.restype = ctypes.c_uint
        lib.chart.argtypes = [ctypes.c_uint64,ctypes.POINTER(ctypes.c_uint64)]
        lib.init_chart(budget,int(clipped),*weights)
        self.lib = lib
        self.temp = (ctypes.c_uint64*8192)()
        self.rows = 0
        self.peak = 0
        self.terms = 0
        self.unions = 0
        self.direct = 0
        self.saved = {}

    def metrics(self):
        self.lib.metrics(self.temp)
        return (*self.temp[:6],self.rows,self.terms,self.peak,self.unions,self.direct)

    def combine(self,x,y):
        a,b,e = x[0]+y[0],x[1]+y[1],x[2]+y[2]
        p,q = self.weights
        paid = e + p*max(0,a-2)+q*max(0,b-2)
        if paid>self.budget:
            return None
        return (min(2,a),min(2,b),paid) if self.clipped else (a,b,0)

    def answer(self,key):
        row = self.saved.get(key)
        if row is not None:
            return row
        wild = key>>48
        if wild and key!=(wild<<48):
            # A terminal ambiguous on both axes can be reinserted anywhere.
            direct = key&((1<<48)-1)
            k = sum((direct>>shift)&63 for shift in range(0,48,6))
            lifts = f(k+wild)//f(k)
            row = tuple((mask,cost,c*lifts) for mask,cost,c in self.answer(direct))
        else:
            length = self.lib.chart(key,self.temp)
            row = []
            for j in range(0,8*length,8):
                m,a,b,e,w,x,y,z = self.temp[j:j+8]
                row.append((m,(a,b,e),w+(x<<64)+(y<<128)+(z<<192)))
            row = tuple(row)
        self.saved[key] = row
        return row

    def add(self,value):
        self.rows += 1
        self.terms += len(value)
        self.peak = max(self.peak,len(value))
        return value


def local(engine,types,rules,shift,reverse=False):
    """Project optional clades on one set of labelled ports."""
    n = len(types)
    full = (1<<n)-1
    zero = (0,0,0)
    @cache
    def resolve(side):
        terms = Counter()
        for signature,paid,count in forest(side,True):
            for mask,cost,v in engine.answer(signature):
                engine.direct += 1
                fee = engine.combine(paid,cost)
                if fee is not None:
                    terms[mask,fee] += count*v
        if side==full:
            return tuple((m,c,z) for (m,c),z in sorted(terms.items()) if z)
        factor = (1<<(rules[side]*shift))-1 if rules[side] else -1
        return tuple((m,c,z*factor) for (m,c),z in terms.items() if z)

    @cache
    def forest(portset,proper=False):
        if not portset:
            return ((0,zero,1),)
        active = [s for s in rules if s&portset==s and (not proper or s!=portset)]
        covered = 0
        for s in active:
            covered |= s
        if covered!=portset:
            # Combine all isolated named terminals before multiplying.
            free = portset^covered
            labels = sum(1<<(6*t) for j,t in enumerate(types) if free>>j&1)
            return tuple((labels+x,e,v) for x,e,v in forest(covered))
        i = min((i for i in range(n) if portset>>i&1),
                key=lambda j:(sum((s>>j)&1 for s in active),-j if reverse else j))
        bit = 1<<i
        label = 1<<(6*types[i])
        total = {(sig+label,c):v for sig,c,v in forest(portset^bit)}
        for side in active:
            if side&bit:
                other = forest(portset^side)
                for root,paid,z in resolve(side):
                    unit = 1<<(6*root)
                    engine.unions += len(other)
                    for sig,c,v in other:
                        fee = engine.combine(c,paid)
                        if fee is not None:
                            k = sig+unit,fee
                            total[k] = total.get(k,0)+z*v
        return engine.add(tuple((s,c,t) for (s,c),t in total.items() if t))

    ans = resolve(full)
    check(all(z>0 for m,c,z in ans),'negative final coefficient')
    resolve.cache_clear()
    forest.cache_clear()
    return ans


def polynomial(engine,parts,edges,bans,pair,reverse=False):
    check(not set(edges)&set(bans),'edge and ban')
    n = max(parts).bit_length()
    check(max(parts)==(1<<n)-1 and len(pair)==n+1 and all(1<=x<=3 and 1<=y<=3 for x,y in pair),
          'bad pair projection')
    check(all(w>0 for w in edges.values()),'nonpositive mark weight')
    shift = f(n).bit_length()
    assigned = set()
    prior = None
    for vertex,slots in sorted(parts.items()):
        required = [s for s in slots if s in parts]
        check(required==([prior] if prior else []),'expected a mandatory chain')
        rules = {}
        for side in sorted(set(edges)|set(bans)):
            if side&vertex!=side or side==vertex or any(s&side==side for s in slots):
                continue
            mask = sum(1<<j for j,s in enumerate(slots) if side&s)
            check(sum(s for j,s in enumerate(slots) if mask>>j&1)==side, 'crossing requirement')
            check(mask.bit_count()>=2 and mask not in rules,'invalid local rule')
            assigned.add(side)
            rules[mask] = edges.get(side,0)
        types = [index(*pair[s.bit_length()-1]) if s not in parts else -1 for s in slots]
        if not prior:
            distribution = local(engine,types,rules,shift,reverse)
        else:
            q = types.index(-1)
            result = Counter()
            for u in sorted({m for m,x,v in distribution}):
                types[q] = u
                transfer = local(engine,types,rules,shift,reverse)
                for old,paid,count in distribution:
                    if old!=u:continue
                    engine.unions += len(transfer)
                    for m,c,z in transfer:
                        fee = engine.combine(paid,c)
                        if fee is not None:
                            result[m,fee] += count*z
            distribution = [(m,c,v) for (m,c),v in result.items()]
        prior = vertex
    check(assigned==set(edges)|set(bans),'missing edge')
    out = Counter()
    for m,c,z in distribution:
        fee = engine.combine(c,(*stem_cost(m,pair[-1]),0))
        if fee is None:
            continue
        w = 0
        while z:
            v = z&((1<<shift)-1)
            if v:
                out[w,*fee] += v
            w += 1
            z >>= shift
    return out


def run(library,source,output,boxes,budget,clipped,weights,reverse=False):
    output.mkdir(parents=True,exist_ok=True)
    stats=[]
    for b,c,parts,edges,bans,queries in menus(source):
        if b not in boxes:
            continue
        t = perf_counter()
        sites = PAIR[b][::-1] if reverse else PAIR[b]
        engine = Engine(library,budget,clipped,weights[::-1] if reverse else weights)
        pair = tuple(zip(*(queries[i] for i in sites),strict=True))
        val = polynomial(engine,parts,edges,bans,pair,reverse)
        if reverse:
            val = {(w,y,x,e):z for (w,x,y,e),z in val.items()}
        table(output/f'rows-{b}-{c}.tsv','marks x y excess mass',[(*k,v) for k,v in sorted(val.items())])
        stats.append((b,c,budget,int(clipped),*weights,len(val),*engine.metrics()))
        print('pair',b,c,'cells',len(val),'seconds',round(perf_counter()-t,3),'peak_kib',
              getrusage(RUSAGE_SELF).ru_maxrss,'metrics',engine.metrics(),flush=True)
    table(output/'work.tsv','box class budget clipped wx wy cells signatures states widest splits products '
          'retained forests terms peak joined resolved',stats)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('library',type=Path)
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--boxes',type=int,nargs='+',default=[209,159,133])
    p.add_argument('--budget',type=int,default=3)
    p.add_argument('--clip',action='store_true')
    p.add_argument('--reverse',action='store_true',help='swap axes and reverse tied anchor choices')
    p.add_argument('--weights',type=int,nargs=2,default=(1,1))
    a = p.parse_args()
    run(a.library,a.source,a.output,a.boxes,a.budget,a.clip,a.weights,a.reverse)
