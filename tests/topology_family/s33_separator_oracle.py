"""Independent signed sum of feasible edges, transfer events and pivot ties.

No named-tree decisions or positive rank intervals from the C++ index are
used here.  The five coordinates are inclusive counts for fixed incoming 0,
fixed incoming 1, their intersection, a two-sided branch, and a branch
with a remote pivot below it. The two remote counts agree by definition.
"""
from collections import Counter
from itertools import chain
from math import comb

from optimal import check


def anatomy(rows, signal):
    # Recover the marker tree from columns and Hamming-one signatures.
    n = len(rows)-1
    marks = Counter()
    baseline = 0
    for j,col in enumerate(zip(*rows,strict=True)):
        if j==signal:
            check(len(set(col))==2,"not a binary signal")
            continue
        if sum(x>1 for x in Counter(col).values())<=1:
            baseline += len(set(col))-1
            continue
        check(len(set(col))==2,"nonbinary active site")
        marks[int("".join("1" if c!=col[0] else "0" for c in col[:0:-1]),2)] += 1
    names = sorted(marks)
    words = [0]*n
    for i,mask in enumerate(names):
        while mask:
            z = mask & -mask
            words[z.bit_length()-1] |= 1<<i
            mask -= z
    codes = sorted(set(words))
    check(len(codes)==len(marks)+1 and codes[0]==0,"unsupported tree")
    vertex = {x:i for i,x in enumerate(codes)}
    below = [[] for _ in codes]
    sizes = [[0,0] for _ in codes]
    edge = [0]
    for i,code in enumerate(codes[1:],1):
        # A smaller containing marker mask has a lower bit position.
        j = code & -code
        parent = vertex[code-j]
        below[parent].append(i)
        edge.append(names[j.bit_length()-1])
    check(len(set(edge))==len(codes),"crossing signatures")
    for word,row in zip(words,rows[1:],strict=True):
        sizes[vertex[word]][int(row[signal]!=rows[0][signal])]+=1
    check(all(chain.from_iterable(sizes)),"empty color")
    return edge,marks,below,sizes,baseline+sum(marks.values())+len(codes)


def structural(edge,marks,below):
    # Connected sets counted once at the vertex nearest the UA.
    rooted = [1]*len(edge)
    largest = [1]*len(edge)
    for i in reversed(range(len(edge))):
        for j in below[i]:
            if marks[edge[j]]==1:
                rooted[i] *= 1+rooted[j]
                largest[i] += largest[j]
    return (max(len(children)+int(i!=0) for i,children in enumerate(below)),
            max(largest),sum(rooted))


D = [0,1]
even = [1]


def prepare(n):
    while len(D)<=n+2:
        D.append((2*len(D)-3)*D[-1])
        even.append(2*len(even)*even[-1])


def leaf_fan(n,x,y,weights):
    """Prune the displayed cherry arms, insert each on any physical edge.

    A bare arm has exactly one tree with either incoming color. With a
    missing marker the only units it supplies are its two distinct tips.
    """
    hist = [0]*5
    support = [0]*5
    for h in range(n+1):
        f = n-h
        if not weights[3] and h or not weights[0] and f:
            continue
        a,b = x+h,y+h
        placements = D[a+b+f]//D[a+b]
        double = D[a]*D[b]*placements
        attachment = D[a]*D[b]*even[a+b+f-2]//even[a+b-2]
        remote = D[a+1]*D[b+1]*D[a+b+f+1]//D[a+b+1]-attachment
        for i,v in enumerate(((2*a-1)*double,(2*b-1)*double,double,attachment,remote)):
            hist[i] += comb(n,h)*v
            if f:
                support[i] += comb(n-1,h)*v
    return tuple(hist),tuple(support)


def pay(x,y,m,jump):
    """Site-independent signed coefficients for one choice of port statuses."""
    a,b = D[x],D[y]
    if jump:
        check(not m,"move away from pivot")
        return (D[x+1]*b,a*D[y+1],0,0,D[x+1]*D[y+1])
    sign = -D[m] if m else 1
    tie = 0 if m else a*b
    return (sign*D[x+1]*b,sign*a*D[y+1],D[m+1]*a*b,tie,
            sign*D[x+1]*D[y+1]-tie)


def terms(factors):
    # Assign feasible states, including the moving-port subtraction.
    polys = {(0,0,0,0,0):1}
    for factor in factors:
        nxt = Counter()
        for key,p in polys.items():
            for j,c in enumerate(factor):
                if not c or (j==4 and (key[4] or key[2])) or (j==2 and key[4]):
                    continue
                q = list(key)
                q[j]+=1
                nxt[tuple(q)] += p*c
        polys = nxt
    return polys


def subtotal(x,y,poly,extra=None):
    amounts = [0]*5
    for (a,b,m,h,jump),w in poly.items():
        if extra is not None:
            if extra==4 and (m or jump) or extra==2 and jump:
                continue
            a+=extra==0
            b+=extra==1
            m+=extra==2
            h+=extra==3
            jump+=extra==4
        for i,value in enumerate(pay(x+a+h,y+b+h,m,jump)):
            amounts[i]+=w*value
    return tuple(amounts)


def dot(a,b):
    return sum(x*y for x,y in zip(a,b,strict=True))


def signed(shape,present=(),absent=()):
    edge,marks,below,sizes,score = shape
    prepare(sum(map(sum,sizes)))
    value = {}
    fans = {}
    allowed = {}
    for i in reversed(range(len(edge))):
        x,y = sizes[i]
        factors = [value[j] for j in below[i]]
        if (len(factors)>=8 and len(set(factors))==1 and
                factors[0] in ((1,1,1,1,0),(1,1,1,0,0),(0,0,0,1,0)) and
                all(not below[j] and sizes[j]==[1,1] for j in below[i])):
            v,fans[i] = leaf_fan(len(factors),x,y,factors[0])
        else:
            v = subtotal(x,y,terms(factors))
        show = edge[i] not in absent
        hide = marks[edge[i]]==1 and edge[i] not in present
        allowed[i]=(show,show,show,hide,hide)
        value[i]=tuple(x if ok else 0 for x,ok in zip(v,allowed[i],strict=True))
        check(min(v)>=0 and min(v[:2])>=v[2],"signed negative")
    total = value[0][0]
    outside = {0:(1,0,0,0,0)}
    support = {}
    for i,ids in enumerate(below):
        if not ids and i not in outside:
            continue
        context = outside[i]
        check(dot(context,value[i])==total,"signed cover")
        context=tuple(z if ok else 0 for z,ok in zip(context,allowed[i],strict=True))
        if i:
            support[edge[i]]=dot(context[:3],value[i][:3])
        if i in fans:
            for j in ids:
                support[edge[j]]=dot(context,fans[i])
            continue
        local = {}
        for j in ids:
            if value[j] not in local:
                rest = terms(value[k] for k in ids if k!=j)
                local[value[j]]=tuple(dot(context,subtotal(*sizes[i],rest,u)) for u in range(5))
            outside[j]=local[value[j]]
    check(set(marks)==set(support) and all(0<=x<=total for x in support.values()),"missing support")
    return total,support


def preprocess(rows):
    # Four unambiguous tip-state bit vectors. Keep every input column.
    def code(row):
        return tuple(int("".join("1" if a==b else "0" for a in row),2) for b in "ACGT")
    return tuple(map(code,rows))


def price(encoded,masks):
    zero,*tips = encoded
    n = len(tips)
    check(len(masks)==n-1 and masks[-1]==(1<<n)-1,"not a full tree")
    owner = list(1<<i for i in range(n))
    changes = 0
    for z in masks:
        a=(z & -z).bit_length()-1
        other=z^owner[a]
        b=(other & -other).bit_length()-1
        check(0<=a<n and 0<=b<n and owner[a] and other and owner[b]==other and
              not owner[a]&other,"unnested clades")
        u,v=tips[a],tips[b]
        common = (u[0]&v[0]) | (u[1]&v[1]) | (u[2]&v[2]) | (u[3]&v[3])
        same = (u[0]|u[1]|u[2]|u[3])^common
        changes += same.bit_count()
        tips[a]=tuple((x&y)|((x|y)&same) for x,y in zip(u,v,strict=True))
        owner[a]=z
        owner[b]=0
    return changes+sum((x&~y).bit_count() for x,y in zip(zero,tips[0],strict=True))
