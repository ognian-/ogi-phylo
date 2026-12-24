"""Fixed S33 designs, including all rooted marker-tree shapes up to five bags."""
from itertools import product

from s32_separator_cases import Case, data, panels, relabel

COMPARISONS = ("crown-4","offset-4")
PORTS = [0,0,0,1,1,4,4,6,6,8,8]


def shapes(m):
    # Every rooted shape has a parent-before-child numbering.
    def key(parents,v=0):
        return tuple(sorted(key(parents,w) for w,p in enumerate(parents,1) if p==v))
    seen = set()
    for parents in product(*(range(i) for i in range(1,m))):
        t = key(parents)
        if t not in seen:
            seen.add(t)
            yield parents


def mixed(d):
    # Nonexchangeable roots. Each child has a further bag, with alternating
    # multiplicities, asymmetry in the tip counts and repeated sequences.
    parents = [0]*d+list(range(1,d+1))
    extras = [(i,"C") for i in range(1,d+1) if i%2]
    strength = [1]*d+[1+(i%3==0) for i in range(d)]
    return data(parents,strength,extras)


def fresh():
    for d in (4,8,16,32,64,128,256,512,1023):
        yield Case(f"crown-{d}",data([0]*d))
    for d in (4,8,16,64,256,1023):
        yield Case(f"offset-{d}",data([0]+[1]*(d-1)))
    for m in (8,16,32,64,128,256,512,1024):
        yield Case(f"binary-{m}",data([(i-1)//2 for i in range(1,m)]))
    yield Case("long-1024",data(list(range(1023))))
    for d in (4,8,12,16,24):
        yield Case(f"vary-{d}",mixed(d))
    yield Case("ports-8",data(PORTS))
    yield Case("remote",data([0],extras=((1,"A"),)))
    yield Case("wide-bag",data([],extras=[(0,c) for _ in range(127) for c in "AC"]))
    z,j,_=relabel(mixed(8),"S33/columns-rows-DNA")
    yield Case("changed",z,j)
    # A nonbinary invariant alongside an out-of-order binary signal.
    rows=data([0,1])
    yield Case("constant",tuple(x+"T"+c for x,c in zip(rows,"AAAAACG",strict=True)))


def cases():
    yield from panels()
    yield from fresh()


def encode(z):
    return str(z.signal)+"\n"+"\n".join(z.rows)+"\n"
