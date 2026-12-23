"""Nonnegative three-fee fan with exact incidence pointers for all boundary ties."""
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product
from math import gcd
from pathlib import Path
import sys

from a15_d2_report import table
from a24_joint_report import records
from a26_joint_profile import check, source
from a26_joint_report import PREV
from a26_joint_response import load, price

REF = 'larch3-strassen-xlii-xliii.QQbBzDMh/ties.tsv'
AXES = ((1,0,0),(0,1,0),(0,0,1))


def dot(v,w):
    return sum(a*b for a,b in zip(v,w))


def primitive(v):
    d = gcd(*v)
    return tuple(i//d for i in v) if d else (0,0,0)


def normals(vectors):
    for (x,y,z),(a,b,c) in combinations(sorted(vectors),2):
        v = primitive((y*c-z*b,z*a-x*c,x*b-y*a))
        if any(v):
            yield v
            yield tuple(-k for k in v)


def full_rank(rays):
    return any(dot(n,r) for n in normals(rays) for r in rays)


def winners(menu,w):
    low = min(dot(v,w) for v in menu)
    return frozenset(v for v in menu if dot(v,w)==low)


@cache
def fan(menu):
    cells = {}
    for v in menu:
        inequalities = [*AXES,*(tuple(a-b for a,b in zip(u,v)) for u in menu if u!=v)]
        rays = {r for r in normals(inequalities) if all(dot(r,n)>=0 for n in inequalities)}
        if full_rank(rays):
            facets = {n for n in normals(rays) if all(dot(r,n)>=0 for r in rays)}
            cells[v] = facets,{r:winners(menu,r) for r in rays}
    check(cells,'no exposed vertex')
    return cells


def faces(cells):
    # Every face of a pointed three-dimensional cone has an interior
    # sample here. Multiple cells can refer to the same face.
    yield (0,0,0)
    for facets,pointers in cells.values():
        for r in pointers:
            yield r
        for n in facets:
            yield primitive(tuple(map(sum,zip(*(r for r in pointers if dot(r,n)==0)))))
        yield primitive(tuple(map(sum,zip(*pointers))))


def query(menu,cells,w):
    check(len(w)==3 and min(w)>=0,'invalid fees')
    exposed = winners(cells,w)
    facets,pointers = cells[min(exposed)]
    check(all(dot(n,w)>=0 for n in facets),'outside cone')
    active = [n for n in facets if not dot(n,w)]
    # Nonnegative linear slack vanishes at w iff it vanishes on the
    # entire minimal face. At the origin every profile ties.
    tied = set(menu)
    for r,indices in pointers.items():
        if all(not dot(r,n) for n in active):
            tied.intersection_update(indices)
    return exposed,tied


def code(v):
    return ''.join(map(str,v))


def codes(items):
    return ','.join(map(code,sorted(items)))


def run(data,out):
    reference = {}
    for r in records(data/REF):
        reference[tuple(int(r[k])for k in ('credit','paid','a','b','d'))] = r
    check(len(reference)==36,'incomplete boundary control')
    menus = defaultdict(Counter)
    rates = defaultdict(set)
    for r in records(PREV/'d2-profiles.tsv'):
        v = tuple(int(r['excess'+s])for s in ('3','4','7'))
        menus[3,0,int(r['credit']),int(r['paid'])][v] += int(r['mass'])
    for r in records(PREV/'d2-tariffs.tsv'):
        c,p = int(r['credit']),int(r['paid'])
        w = tuple(int(r[k])for k in ('a','b','d'))
        rates[3,0,c,p].add(w)
        check(set(codes(winners(menus[3,0,c,p],w)).split(','))==set(r['vectors'].split(',')),
              'historical tie identity mismatch')
        ref = reference[c,p,*w]
        check(int(ref['price'])==int(r['simultaneous']) and int(ref['full_mass'])==int(r['tied_volume']),
              'historical fee mismatch')
    factor = source(data,107)[0]['factor']
    # Two positive events in total, so the first two costs sum to two.
    # Losing an entire pairing is visible only in the third coordinate.
    for ext,prefix in enumerate(('','a-')):
        raw = load(out,107,'124',1,2,prefix)
        for (c,x,y,r,s,i,j,t),v in raw.items():
            if c in (11,12) and x+y+r+s==2:
                p = price('124',(i,j,t))
                menus[107,ext,c,p][2-x-r,2-y-s,2-x*y-r*s] += v*factor
    profiles,queries,rays = [],[],[]
    for key,m in sorted(menus.items()):
        b,_,c,p = key
        cells = fan(tuple(sorted(m)))
        for v in sorted(m):
            profiles.append((*key,code(v),int(v in cells),m[v]))
        for v,(_,index) in sorted(cells.items()):
            for w,hits in sorted(index.items()):
                rays.append((*key,code(v),*w,codes(hits)))
        tests = set(faces(cells)) | rates[key]
        for w in sorted(tests | set(product(range(5),repeat=3))):
            exposed,tied = query(m,cells,w)
            check(tied==winners(m,w) and exposed<=tied,'wrong boundary tie')
            if w not in tests:
                continue
            cost = dot(min(tied),w)
            shown = sum(m[v]for v in exposed)
            full = sum(m[v]for v in tied)
            historic = w in rates[key]
            if historic:
                check((tied-exposed)<={(1,0,1)},'unexpected hidden profile')
                ref = reference.pop((c,p,*w))
                check([cost,len(tied),len(exposed),full,shown]==[int(ref[k])for k in
                      ('price','full_ties','fan_ties','full_mass','fan_mass')],'draft fan mismatch')
            if b==107 and c==11 and p==0 and w==(1,1,0):
                check(tied-exposed=={(1,1,2)} and full>2*shown,'missing physical half')
            queries.append((*key,*w,int(historic),cost,codes(exposed),codes(tied),shown,full))
    check(not reference and len(menus)==14,'missing menus or tariff checks')
    table(out/'d2-fan-profiles.tsv','box extended credit paid vector exposed mass',profiles)
    table(out/'d2-fan-rays.tsv','box extended credit paid owner a b d tied',rays)
    table(out/'d2-fan.tsv','box extended credit paid a b d A25 price exposed tied exposed_mass full_mass',queries)
    print('fan',len(menus),'menus',len(queries),'face and historical queries, 125 fee controls each')


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
