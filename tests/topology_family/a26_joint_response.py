"""Lossless response coefficients by finite differences of small signed charts."""
from collections import Counter
from functools import cache

from a24_d2_verify import packed
from a26_joint_profile import RADIX,SWAPS,check


def split(base,shifted):
    """Split an integer histogram on its leading axis by a 0/1 response."""
    result = Counter()
    for key in sorted({q[1:]for q in base}):
        hit = 0
        for c in range(RADIX):
            fail = shifted[c,*key]-hit
            hit = base[c,*key]-fail
            check(min(fail,hit)>=0,'negative response coefficient')
            if fail:
                result[c,0,*key] = fail
            if hit:
                result[c,1,*key] = hit
        check(not hit,'credit overflow')
    a,b = Counter(),Counter()
    for (c,x,*q),v in result.items():
        a[c,*q] += v
        b[c+x,*q] += v
    check(a==base and b==shifted,'wrong reconstruction')
    return result


def joint(raw):
    """For the first pair carry X in the high digit, shift only Y.

    For a second pair R,S use shifts S, zero, R and R+S. Resolve
    the S label once without R and once with the R shift.
    A final split by R recovers all 16 cells on the same resolution.
    """
    check(len(raw) in (2,8),'incomplete response family')
    pair = [split(a,b) for a,b in zip(raw[::2],raw[1::2])]
    if len(pair)==1:
        return Counter({(c,x,y,0,0,i,j,t):v for (c,y,x,i,j,t),v in pair[0].items()})
    unshifted = split(pair[1],pair[0])
    shifted = split(pair[2],pair[3])
    both = split(unshifted,shifted)
    return Counter({(c,x,y,r,s,i,j,t):v for (c,r,s,y,x,i,j,t),v in both.items()})


def project(counts,mode):
    """Compute one scalar credit for a given treatment of each exchange."""
    values = Counter()
    for (c,x,y,r,s,i,j,t),v in counts.items():
        flags = ((x,y),(r,s))
        credit = c
        for how,(u,w) in zip(mode,flags):
            credit += {'X':u,'Y':w,'A':u*w,'0':0}[how]
        values[credit,i,j,t] += v
    return values


def shift(pair,axes,h):
    return Counter({q:v for q,v in pair.items() if price(axes,q[-3:])<=h})


def price(axes,terms):
    if axes=='124':
        a,b,d = terms
        return max(0,a-2)+max(0,b-2)+4*max(0,d-2)
    return terms[-1]


@cache
def load(out,b,axes,h,depth,prefix=""):
    def read(active):
        raw = packed(out/f'{prefix}{b}-{axes}-{h}-{active}.json')
        check(all(len(q)==5 and 0<=q[0]<RADIX and q[1] in (0,1)
                  and min(q[2:])>=0 and price(axes,q[-3:])<=h for q in raw), 'invalid price')
        return raw
    check(depth in (0,1,2) and depth<=len(SWAPS[b]),'bad response depth')
    raw = [read(i) for i in range((1,2,8)[depth])]
    if depth==0:
        check(all(not x for c,x,i,j,t in raw[0]),'unexpected flag')
        return joint([raw[0],raw[0]])
    counts = joint(raw)
    if depth==2:
        first = load(out,b,axes,h,1,prefix)
        reduced = Counter()
        for (c,x,y,r,s,i,j,t),v in counts.items():
            reduced[c+s,x,y,0,0,i,j,t] += v
        check(reduced==first,'wrong first response projection')
    return counts
