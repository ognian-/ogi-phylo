"""Intersect a signed group with one pending integer box and condition its dual."""
from collections import Counter

from a19_repack import check
from a31_grid import compatible
from a32_boxes import closure, licences, restrict, combine


def profile(model,box,u,v,events,soft):
    """All sites share the same required clades and the branch's mark decisions."""
    p,_,_,_,bank = model
    while True:
        req = closure(u,v,events)
        if req is None:
            return None
        bounds = list(box)
        more = set(req)
        scores = soft.evaluate(req)
        for j,i in enumerate(bank.copies):
            options = [o for o in bank.proof.single[i] if not o&v and compatible(req,o)]
            lo,hi = box[j]
            lo = max(lo,scores[j]-bank.proof.floor[i],int(not options))
            if any(o<=req for o in options):
                hi = 0
            if lo>hi:
                return None
            if not hi:
                more.update(frozenset.intersection(*options))
            bounds[j] = lo,hi
        if more==req:
            break
        u = frozenset(more)
    for x,j in p.bits.items():
        lo,hi = box[j]
        if x in req:
            lo = 1
        if x in v or not compatible(req,[x]):
            hi = 0
        if lo>hi:
            return None
        bounds[j] = lo,hi
    return req,bounds


def conditioned(p,bounds,weights):
    # Fixed positive and negative fees are charged exactly. Relax only
    # negative fees on free marks, which can increase the weighted sum.
    cost = Counter()
    h = 0
    for j,w in weights.items():
        check(0<=j<len(p.rows) and 0<w<=10**18,'bad paid dual')
        body,rhs = p.rows[j]
        h += w*rhs
        for i,k in body:
            cost[i] += w*k
    free = {j:x for x,j in p.bits.items() if bounds[j]==(0,1)}
    for j,(lo,hi) in enumerate(bounds):
        if j not in free:
            h -= max(cost[j]*lo,cost[j]*hi)
    return h,{x:cost[j] for j,x in free.items() if cost[j]>0}


def intersect(model,box,item,weights,soft):
    p = model[0]
    u,v,events = licences(model,box)
    if item is not None:
        u,v = u|item.need,v|item.ban
    narrowed = profile(model,box,u,v,events,soft)
    if narrowed is None:
        return None
    req,bounds = narrowed
    branch = conditioned(p,bounds,weights)
    tests = [branch]
    if item is not None:
        tests.append(restrict(item.price,req,v))
        tests.append(combine(*tests))
    return req,v,tests,bounds
