"""One shared excess budget for the largest remaining 126 witness rows."""

from functools import lru_cache

from a26_marked import check
from a26_marked_check import rebuild,network,tau
from a26_marked_prices import hierarchy
from a27_marked import profiles

FOCUS=((813,735),(1551,717,192))
DEPTH=5


def local_floor(factor,w,q,forces,selected):
    """Independent A26 local obligations and soft minima at the port."""
    links,assigned=rebuild(factor,w,q)
    soft,edges=network(links,factor[0],q)
    under=sum(1<<j for j,(s,a) in enumerate(zip(soft,assigned)) if s<a)
    nodes,mass=hierarchy(factor,w)
    m=[]
    for degree,tips,children in nodes:
        red=blue=0
        for r,b in [forces[i]for i in tips]+[m[i]for i in children]:
            red|=r
            blue|=b
        m.append((red&~blue,blue&~red))
    return (sum(map(max,soft,assigned)),tuple(max(soft[i],assigned[i])for i in selected),
            under,tuple(sorted(e for e in edges if not under&e)),m[-1],soft)


def price(x,y,selected,limit):
    a,u,o,E,(l,r),_=x
    b,v,t,F,(s,z),_=y
    miss=((l&z)|(r&s))&~(o|t)
    omit=miss|sum(1<<i for i in selected)
    room=limit-a-b-miss.bit_count()-sum(tau(tuple(e for e in g if not omit&e)) for g in (E,F))
    check(room>=0,'A26 residual conflict')
    floors=tuple(u[j]+v[j]+int(bool(1<<i&miss)) for j,i in enumerate(selected))
    return floors,room


def requirements(opposite,selected,floors):
    red,blue=opposite[4]
    return tuple((base-opposite[5][i],1 if red>>i&1 else 2 if blue>>i&1 else 3)
                 for i,base in zip(selected,floors,strict=True))


def charges(profile,req,room,depth):
    if any(base+room>depth for base,mask in req):return None
    counts=[0]*(room+1)
    for mask,score,ways in profile:
        excess=sum(max(0,(score>>(4*j)&15)+int(not ((mask>>(2*j))&color))-base)
                   for j,(base,color) in enumerate(req))
        if excess<=room:counts[excess]+=ways
    return tuple(counts)


def refine(engine,info,top,volumes):
    n,k,ids,h,q,forces,factors=info
    indices=tuple(tuple(ids.index(s)for s in group)for group in FOCUS)
    selected=sum(indices,())
    check(len(set(selected))==len(selected),'repeated excess')
    sides=[{},{}]
    answers=[]
    for j,factor in enumerate(factors):
        words=sorted({t[1+j]for t in top})
        menus={}
        for w in words:
            sides[j][w]=local_floor(factor,w,q,forces,selected)
            menus[w]=hierarchy(factor,w)[0]
        answers.append(profiles(engine,[q[i]for i in indices[j]],[DEPTH]*len(indices[j]),menus))
    @lru_cache(maxsize=50000)
    def lookup(j,w,terms,room):
        return charges(answers[j][w],terms,room,DEPTH)
    log=[]
    for _,x,y,extra,prior in sorted(top,reverse=True):
        a,b=sides[0][x],sides[1][y]
        floors,room=price(a,b,selected,2*len(q)-k-extra)
        left=lookup(0,x,requirements(b,indices[0],floors[:len(indices[0])]),room)
        right=lookup(1,y,requirements(a,indices[1],floors[len(indices[0]):]),room)
        solo=total=prior
        if left is not None and right is not None:
            solo=min(prior,sum(left)*sum(right))
            total=min(prior,sum(m*sum(right[:room+1-i]) for i,m in enumerate(left)))
        volumes[extra][5]+=solo-prior
        volumes[extra][6]+=total-prior
        log.append((x,y,extra,prior,room,solo,total))
    return log
