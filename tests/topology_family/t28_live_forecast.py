"""Frozen T28 forecasts. The input stops at the two probes and the proposed purchase."""
from collections import Counter, defaultdict
from functools import lru_cache
from math import sqrt
from pathlib import Path

import numpy as np

from a15_founder import Experiment, check
from t26_response_core import conditional, units
from t27_response_frame import OLD
from t27_response_hazard import history


@lru_cache(maxsize=1)
def hazards(root):
    # Old T26 data only. Loading must not alter a live experiment's work ledger.
    e = Experiment(root)
    series, _ = history(e, root / OLD)
    seen, missed = Counter(), Counter()
    for source, losses in series:
        seen.update(m for m, _ in source)
        missed.update(m for m, _ in losses[1])
    check(len(series)==20 and seen.total()==20*(e.n-1), 'hazard training')
    rate = missed.total()/seen.total()
    return {m:(missed[m]+rate)/(n+1) for m,n in seen.items()}, rate


def chart(e, menu, bill):
    price, n, _, arcs = conditional(e, menu, (), bill, True)
    inner = Counter({(m,v.profile):1 for m,v in e.tips.items()})
    edges = defaultdict(list)
    for m,z,a,x,b,y in reversed(arcs):
        inner[m,z] += inner[a,x]*inner[b,y]
        edges[m,z].append((a,x,b,y))
    roots = [r for r in inner if r[0]==e.full]
    check(sum(inner[v] for v in roots)==n, 'wrong volume')
    outer = Counter({r:1 for r in roots})
    usage = Counter()
    for m,z,a,x,b,y in arcs:
        # Count each named topology once for the given split.
        usage[m,(a,b)] += outer[m,z]*inner[a,x]*inner[b,y]
        outer[a,x] += outer[m,z]*inner[b,y]
        outer[b,y] += outer[m,z]*inner[a,x]
    check(usage.total()==n*(e.n-1), 'wrong split total')
    bill['mask_products'] += 5*len(arcs)
    bill['scans'] += 3*len(arcs)
    return price,n,usage,inner,edges,roots,arcs


def boundary(e, menu, current, bill):
    """Count directed rotations out of the winning trees with exact exterior charges."""
    _,n,_,inner,edges,roots,arcs = current
    outside = defaultdict(Counter)
    for root in roots:
        outside[root][e.fitch.leaves[0]] = 1
    join = e.fitch.join
    hist = Counter()
    states = paths = 0

    def cost(u,v,w,d):
        x,a = join(u,v)
        y,b = join(w,d)
        return a+b+join(x,y)[1]

    for m,z,a,x,b,y in arcs:
        for i,p,j,q in ((a,x,b,y),(b,y,a,x)):
            if (i,p) not in edges:
                continue
            for d,ways in outside[m,z].items():
                above = ways*inner[j,q]
                outside[i,p][join(q,d)[0]] += above
                states += 1
                for l,u,r,v in edges[i,p]:
                    mass = above*inner[l,u]*inner[r,v]
                    old = cost(u,v,q,d)
                    for w,t,y1,y2 in ((l,r,u,v),(r,l,v,u)):
                        # Same two productions define this neighbour in every realization.
                        first = (w|j,tuple(sorted((w,j))))
                        second = (m,tuple(sorted((w|j,t))))
                        missing = int(first not in menu)+int(second not in menu)
                        delta = cost(y1,q,y2,d)-old
                        check(missing or delta>=0, 'unseen improving production in grammar')
                        hist[missing,delta] += mass
                        paths += 1
    check(hist.total()==2*(e.n-2)*n, 'incomplete edge census')
    bill['joins'] += states+9*(paths//2)
    bill['mask_products'] += states+paths
    bill['scans'] += 2*paths+len(arcs)
    return hist,states


def projection(features, risks, value):
    """Predict the score-sensitive quantity along the leading risk-adjusted modes."""
    n = len(risks)
    support = sorted({q for f in features for q in f})
    if n==1 or not support:
        return value, 0
    x = np.array([[f.get(q,0.) for q in support] for f in features], dtype=float)
    x -= x.mean(axis=0)
    y = np.array(value,dtype=float)
    a = np.array(risks)-np.mean(risks)
    b = y.mean()
    direct = np.full(n,b)
    if a@a>1.e-22:
        x -= np.outer(a,(a@x)/(a@a))
        direct += a*((a@y)/(a@a))
    gram = x@x.T
    # Keep whole degenerate eigenspaces at the cutoff. The shrinkage denominator
    # is relative to the leading eigenvalue, so it is invariant to feature scale.
    w,v = np.linalg.eigh(gram)
    work = (n*n+6*n)*len(support)+10*n**3+6*n*n
    if w[-1]<1.e-22:
        return direct, work
    use = (w>=w[-min(n,3)]-1.e-10*w[-1]) & (w>1.e-10*w[-1])
    u = v[:,use]
    return direct+u@((w[use]/(w[use]+.1*w[-1]))*(u.T@(y-direct))), work


def share(total, n, j):
    return total//n+int(j<total%n)


def predict(e, menu, bank, purchases, root, group):
    """Prefer small omission risk and more beneficial exterior-priced rotations.

    No branch-dependent donors, future rules, labels or fitted T28 outcomes enter.
    """
    if not purchases:
        return {}
    rate, prior = hazards(Path(root))
    fixed = Counter()
    p,b,k,*_ = chart(e,menu,fixed)
    items = sorted(purchases)
    rows,features,risks,values = {},[],[],[]
    for name in items:
        bought = purchases[name]
        check(not menu&bought and bought<=bank, 'foreign purchase')
        active = menu|bought
        inside, risk, outside = Counter(), Counter(), Counter()
        current = chart(e,active,inside)
        q,n,v = current[:3]
        check(q<=p and (q<p or n>=b), 'price drift')
        # A uniformly drawn source exposes each split with probability v[r]/n.
        # D=(b*v-n*k)/n^2 is the extra-share derivative for this split.
        coords = {}
        if p==q:
            for r in sorted(v):
                d = b*v[r]-n*k[r]
                if d:
                    coords[r] = (d/(n*n))*sqrt(rate.get(r[0],prior)*v[r]/n)
        risk['scans'] += len(v)
        risk['mask_products'] += 2*len(v)+5*len(coords)
        features.append(coords)
        risks.append(sqrt(sum(x*x for x in coords.values())))
        hist,states = boundary(e,active,current,outside)
        mass = Counter()
        for (missing,delta),count in sorted(hist.items()):
            if missing:
                mass[delta] += count
        improving = sum(count for h,count in mass.items() if h<0)
        # One strict rotation is worth more than a full tree of neutral rotations.
        values.append(((2*e.n)*improving+mass[0]+mass[1]/16)/n)
        rows[name] = dict(improving=improving,neutral=mass[0],near=mass[1],contexts=states,
                          parent_work=units(e,inside)+units(e,risk),
                          exterior_work=units(e,inside)+units(e,outside),
                          work=units(e,inside)+units(e,risk)+units(e,outside))
    scores,work = projection(features,risks,values)
    for j,key in enumerate(items):
        row = rows[key]
        row['parent_work'] += share(units(e,fixed),len(items),j)
        row['work'] += share(units(e,fixed)+work,len(items),j)
        row['spectral_work'] = row['work']
        for field,x in zip(('parent','exterior','spectral'),(-risks[j],values[j],scores[j])):
            row[field] = float(format(x,'.11g'))
    return rows
