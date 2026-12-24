"""Reproducible optional-separator inputs. All compilers see rows, not the generating tree."""
from dataclasses import dataclass
from random import Random

from optimal import check
from s31_census_path import path


@dataclass(frozen=True)
class Case:
    name: str
    rows: tuple
    signal: int = 0
    q: int = 0
    strength: int = 0
    native: bool = True
    growth: bool = False


def data(parents, copies=1, extras=(), distinct=False):
    """One A and C per bag, plus arbitrary extra named observations."""
    leaves = [(v,c) for v in range(len(parents)+1) for c in "CA"]+list(extras)
    if type(copies)==int:
        copies = [copies]*len(parents)
    check(all(0<=p<i for i,p in enumerate(parents,1)),"invalid shape")
    def label(v,c):
        group = set()
        while v>0:
            group.add(v)
            v = parents[v-1]
        return c+"".join(("C" if i in group else "A")*r for i,r in enumerate(copies,1))
    rows = (label(-1,"A"),*(label(v,c) for v,c in leaves))
    if not distinct:
        return rows
    extra = {}
    seen = set()
    for i,x in enumerate(rows):
        if x in seen:
            extra[i] = len(extra)
        seen.add(x)
    return tuple(x+"".join("C" if i==j else "A" for j in extra) for i,x in enumerate(rows))


def relabel(rows, seed):
    rng = Random(seed)
    tips = list(range(1,len(rows)))
    rng.shuffle(tips)
    order = list(range(len(rows[0])))
    rng.shuffle(order)
    maps = ["".join(rng.sample("ACGT",4)) for i in order]
    def change(row):
        return "".join(p["ACGT".index(row[j])] for j,p in zip(order,maps,strict=True))
    return tuple(change(rows[i]) for i in (0,*tips)),order.index(0),tips


def branch(m,period):
    """A comb with a strong bridge between successive weak teeth groups."""
    parents,weights = [],[]
    center = 0
    while len(parents)<m-1:
        parents.append(center)
        weights.append(1)
        if len(parents)==m-1:
            break
        parents.append(center)
        weights.append(2 if (center//2+1)%period==0 else 1)
        center = len(parents)
    return data(parents,weights,distinct=True)


def panels():
    for q in (*range(1,10),12,16,20,30):
        yield Case(f"path-{q}",path(q,1),q=q,strength=1,native=q<=7,growth=q>=8)
    for q in (2,7,30,62):
        yield Case(f"strong-{q}",path(q,2),q=q,strength=2,native=q<=7,growth=q>=30)
    for name,p in (("twin",(0,)), ("chain",(0,1)), ("three",(0,0)),
                   ("star",(0,0,0)), ("fork",(0,1,1)), ("paired",(0,1,2)),
                   ("two-hubs",(0,1,1,3,3)), ("balanced",(0,0,1,1,2,2))):
        yield Case(name,data(p))
    yield Case("mixed",data((0,1,1),(1,2,1),distinct=True))
    yield Case("branch-copy",data((0,1,1),extras=((2,"C"),),distinct=True))
    yield Case("repeat",data((0,1),extras=((2,"C"),(0,"A"))))
    yield Case("asymmetric", data((0,),extras=((0,"C"),(1,"C"),(1,"C"),(1,"A"))))
    yield Case("singleton", data((),extras=((0,"A"),(0,"A"),(0,"C"),(0,"C"))))
    for name,p in (("permuted",(0,1,1)), ("internal",(0,0,0))):
        rows,signal,_ = relabel(data(p,distinct=True),"S32/"+name)
        yield Case(name,rows,signal)
    for m in (6,8,10):
        parents = [0,0,0]+[j-3 for j in range(4,m)]
        yield Case(f"radial-{m}",data(parents,distinct=True),native=True,growth=True)
    for m in (8,10,16,32,64):
        yield Case(f"comb-{m}",branch(m,3),native=m==8,growth=True)
