"""Contract the final two factors by a weighted orthant prefix query."""
from collections import defaultdict
from functools import lru_cache

from a19_repack import check
from a28_tail import Overflow
from joint import resolutions


def join(ops,size,left,right,limit):
    if not left or not right:
        return 0
    degree = ops.degree
    d = len(limit)
    bill = ops.bill
    x,*rest = limit
    y,z = (rest+[0,0])[:2]
    base,sy,sz = (ops.strides+[degree,degree])[:3]
    assert base==1
    def point(k,v):
        c,h = divmod(k,degree)
        return h%sy,h%sz//sy,h//sz,c,v
    # Group one side by contraction degree. Each pass over the other side
    # accumulates the products for all exterior degrees simultaneously.
    def cost(p,q):
        return len(p)*len({k//degree for k in q})
    if cost(left,right)>cost(right,left):
        left,right = right,left
    small = defaultdict(list)
    for k,v in right.items():
        small[k//degree].append(point(k,v))
    if bill.scans+len(left)*len(small)+len(right)>bill.max_scans:
        raise Overflow('scans')
    bill.scans += len(left)*len(small)+len(right)
    bill.allocate(len(left)+len(right))
    queries = sorted((point(k,v) for k,v in left.items()),reverse=True)
    total = defaultdict(int)
    for shift,others in small.items():
        events = sorted(others)
        idx = value = 0
        if d==2:
            tree = [0]*(y+2)
            bill.allocate(len(tree))
        if d==3:
            sparse = {}
            stride = z+2
        for a,b,c,l,v in queries:
            if a>x or b>y or c>z:
                continue
            while idx<len(events) and events[idx][0]<=x-a:
                _,u,w,_,m = events[idx]
                idx += 1
                if d==1:
                    value += m
                else:
                    i = u+1
                    while i<=y+1:
                        if d==2:
                            tree[i] += m
                        else:
                            j = w+1
                            while j<=z+1:
                                k = i*stride+j
                                sparse[k] = sparse.get(k,0)+m
                                j += j&-j
                        i += i&-i
            if d!=1:
                i = y-b+1
                value = 0
                while i:
                    if d==2:
                        value += tree[i]
                    else:
                        j = z-c+1
                        while j:
                            value += sparse.get(i*stride+j,0)
                            j -= j&-j
                    i -= i&-i
            if value:
                if bill.products==bill.max_products:
                    raise Overflow('products')
                bill.products += 1
                total[l+shift] += value*v
        if d==3:
            bill.allocate(len(sparse))
    check(all(0<=j<size for j in total),'bad exterior contraction')
    return sum(resolutions(size-j)*v for j,v in total.items())


def terminal(ops,n,full,nodes,outside,poly,emit,minus):
    """Split large connected components before the final two-way join."""
    @lru_cache(None)
    def parts(bits):
        if not bits:
            return ()
        rec = nodes[bits][1]
        if len(rec)==2:
            return parts(rec[0])+parts(rec[1])
        return (bits,)

    @lru_cache(None)
    def paid(bits):
        if not bits:
            return 0
        r = nodes[bits][1]
        if len(r)==2:
            return paid(r[0])+paid(r[1])
        return int(not r[-1])+paid(r[0])

    def combine(items,leave):
        factors = list(items)
        if not factors:
            factors.append({0:1})
        while len(factors)>leave:
            factors.sort(key=len,reverse=True)
            factors.append(ops.multiply(factors.pop(),factors.pop()))
        while len(factors)<leave:
            factors.append({0:1})
        return factors

    def finish(size,roots,each,limit):
        ops.bill.allocate(1)
        if min(limit)<0 or any(not p for p in each):
            return 0
        if not roots or max(map(paid,roots))<=12:
            factors = [poly(m) for m in roots]+list(each)
            first,second = combine(factors,2)
            return join(ops,size,first,second,limit)
        focus = max(roots,key=paid)
        rest = tuple(r for r in roots if r!=focus)
        skip,kids,away,k,s,t,w,ban = nodes[focus][1]
        ans = finish(size,rest+parts(skip),each,minus(limit,s))
        remain = minus(limit,t)
        if min(remain)<0:
            return ans
        resolved = size-k+1
        tail = rest+parts(away)
        # When most marks lie inside x, exchange the role of the two regions.
        if paid(kids)>max(12,sum(map(paid,tail))):
            combined, = combine([poly(m) for m in tail],1)
            known = defaultdict(int)
            for i,v in combined.items():
                d,h = divmod(i,ops.degree)
                check(d<resolved,'bad outside degree')
                known[h] += v*resolutions(resolved-d)
            known = ops.trim(known)
            tail = parts(kids)
            resolved = k
        else:
            known = emit(k,kids)
        if not ban:
            shift = ops.pack(w)
            if shift is not None:
                terms = defaultdict(int,known)
                ops.shift(terms,known,0,shift,-1)
                known = ops.trim(terms)
        val = finish(resolved,tail,each+(known,),remain)
        return ans-val if ban else ans+val

    try:
        return finish(n,parts(full),tuple(outside),ops.limit)
    finally:
        parts.cache_clear()
        paid.cache_clear()
