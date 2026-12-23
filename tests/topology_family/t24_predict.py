"""Sample exact alternative winners and price newly exposed local edits."""
from collections import Counter
from hashlib import sha256
from random import Random

from a15_founder import check,nodes,proper,tags
from t18_policy import CAP
from t19_replan import literal_tree

SAMPLE=6
EMPTY=frozenset()


def distribution(e,menu):
    """Minimum conditional price, exact count, ordered winning child pairs."""
    dp={m:{v.profile:[0,1,[]]}for m,v in e.tips.items()}
    work=0
    for m,(a,b)in sorted(menu):
        if a not in dp or b not in dp:
            continue
        dest=dp.setdefault(m,{})
        for x,(p,n,_)in dp[a].items():
            for y,(q,k,_)in dp[b].items():
                work+=1
                check(work<=CAP,"winning DP cap")
                z,d=e.fitch.join(x,y)
                c=p+q+d
                edge=(a,x,b,y,n*k)
                if z not in dest or c<dest[z][0]:
                    dest[z]=[c,n*k,[edge]]
                elif c==dest[z][0]:
                    dest[z][1]+=n*k
                    dest[z][2].append(edge)
    roots=[(v+e.fitch.join(x,e.fitch.leaves[0])[1],x,n)
           for x,(v,n,_)in dp[e.full].items()]
    best=min(v for v,_,_ in roots)
    winners=[(x,n)for v,x,n in roots if v==best]
    count=sum(n for x,n in winners)
    def descend(m,x,r):
        if m in e.tips:
            check(not r,"leaf rank")
            return e.tips[m]
        for a,p,b,q,n in dp[m][x][2]:
            if r<n:
                i,j=divmod(r,dp[b][q][1])
                return e.join(descend(a,p,i),descend(b,q,j))
            r-=n
        raise RuntimeError("no ranked edge")
    def build(r):
        for x,n in winners:
            if r<n:
                return descend(e.full,x,r)
            r-=n
        raise RuntimeError("root rank out of range")
    tariff=(work+len(roots))*len(e.columns)+len(menu)*((e.n+63)//64)
    return best,count,build,tariff


def contexts(e,t,charge):
    inside={}
    up={}
    outside={e.full:(e.fitch.leaves[0],0)}
    for p in nodes(t):
        inside[p.mask]=p
        charge["scans"]+=1
        if p.left:
            up[p.left.mask]=(p.mask,p.right)
            up[p.right.mask]=(p.mask,p.left)
    def context(m):
        if m not in outside:
            parent,s=up[m]
            f,v=context(parent)
            r,d=e.fitch.join(f,s.profile)
            charge["joins"]+=1
            outside[m]=r,v+s.cost+d
        return outside[m]
    return inside,context


def triples(t):
    for p in nodes(t):
        if p.left:
            for c,s in ((p.left,p.right),(p.right,p.left)):
                if c.left:
                    yield p,c,s


def exposed(e,t,score,menu,known):
    """Count new, price-neutral or strict NNI neighbors outside the menu."""
    cost=Counter()
    _,exterior=contexts(e,t,cost)
    seen=set()
    best=None
    for p,c,s in triples(t):
        if (p.mask,c.mask,c.left.mask)in known:
            continue
        for x,y in ((c.left,c.right),(c.right,c.left)):
            k=x.mask|s.mask
            split=(k,tuple(sorted((x.mask,s.mask))))
            upper=(p.mask,tuple(sorted((k,y.mask))))
            if split in menu and upper in menu:
                continue
            if (k,p.mask)in seen:
                continue
            seen.add((k,p.mask))
            f,w=exterior(p.mask)
            a,d=e.fitch.join(x.profile,s.profile)
            b,h=e.fitch.join(y.profile,f)
            _,z=e.fitch.join(a,b)
            cost["joins"]+=3
            gain=score-(w+x.cost+y.cost+s.cost+d+h+z)
            cost["zero"]+=int(gain==0)
            cost["strict"]+=int(gain>0)
            if best is None or gain>best[0]:
                best=gain,x.mask,s.mask
    work=cost["joins"]*len(e.columns)+cost["scans"]*((e.n+63)//64)
    if best:
        value,x,s=best
        check(e.score(e.move(t,(x,s)))==score-value,"bad external NNI price")
    return (best[0]if best else -999,cost["strict"],cost["zero"],len(seen),work)


def predict(e,case,stage,menu,t,score,n):
    """The function has no access to the proposal memo or future donor."""
    v,count,build,tariff=distribution(e,menu)
    check((score,n)==(v,count)and literal_tree(t)<=menu,"winner population mismatch")
    rng=Random(int.from_bytes(sha256(f"T24/{case}/{stage}".encode()).digest()))
    known={(p.mask,c.mask,c.left.mask) for p,c,s in triples(t)}
    chosen=set()
    pool=[]
    attempts=0
    fee=tariff
    response=0
    words=(e.n+63)//64
    while len(pool)<min(SAMPLE,n-1):
        j=rng.randrange(n)
        if j in chosen:
            continue
        chosen.add(j)
        u=build(j)
        attempts+=1
        fee+=e.n*len(e.columns)+(2*e.n-1)*words
        if u.key==t.key:
            continue
        check(e.score(u)==v and literal_tree(u)<=menu,"invalid tie witness")
        diff=len(proper(u)-proper(t))
        gain,strict,zero,seen,cost=exposed(e,u,v,menu,known)
        response+=cost
        pool.append([j,u,diff,gain,strict,zero,seen,fee,cost])
    choices={"canonical":(t,0)}
    if pool:
        far=max(pool,key=lambda r:r[2])
        pick=max(pool,key=lambda r:(r[3],r[4],r[5],r[2]))
        choices.update(uniform=(pool[0][1],pool[0][7]),
                       far=(far[1],fee+len(pool)*e.n*words),
                       expose=(pick[1],fee+response+(len(pool)+2)*e.n*words))
    else:
        choices.update({m:(t,tariff)for m in ("uniform","far","expose")})
    ledger=[]
    for j,u,d,g,s,z,k,p,w in pool:
        ledger.append([case,stage,t.key.hex(),v,n,j,u.key.hex(),d,g,s,z,k,p,w,
                       int(u.key==choices["uniform"][0].key),int(u.key==choices["far"][0].key),
                       int(u.key==choices["expose"][0].key),tags(proper(u))])
    return choices,ledger


def neutral_four(e,t,history,menu):
    """Offer one complete neutral graft or a union of disjoint neutral grafts."""
    cost=Counter()
    inside,exterior=contexts(e,t,cost)
    rows=[]
    seen=set()
    score=e.score(t)
    for i,donor in enumerate(history):
        for trim in (True,False):
            state={}
            for u in reversed(list(nodes(donor))):
                cost["scans"]+=1
                if not u.left:
                    state[u.mask]=u,EMPTY
                    continue
                need=EMPTY
                sub=[]
                for c in (u.left,u.right):
                    v,b=(inside[c.mask],EMPTY) if trim and c.mask in inside else state[c.mask]
                    need=need|b
                    cost["copies"]+=len(b)
                    sub.append(v)
                rule=(u.mask,(u.left.mask,u.right.mask))
                if rule not in menu:
                    need=need|{rule}
                x,y=sub
                if (x.key,y.key)==(u.left.key,u.right.key):
                    v=u
                else:
                    v=e.join(x,y)
                    cost["joins"]+=1
                state[u.mask]=v,need
                if not need or len(need)>4 or u.mask not in inside or v.key in seen:
                    continue
                seen.add(v.key)
                f,w=exterior(u.mask)
                _,d=e.fitch.join(v.profile,f)
                cost["joins"]+=1
                if v.cost+w+d==score:
                    rows.append((v,need,f"{i}/{'trim' if trim else 'whole'}/{u.mask:x}"))
    rows.sort(key=lambda r:(-len(r[1]),r[2]))
    def packs(j,m,need,items):
        if len(need)==4:
            yield need,items
            return
        for k in range(j,len(rows)):
            v,p,r=rows[k]
            cost["scans"]+=1
            if len(p)+len(need)<=4 and not v.mask&m:
                yield from packs(k+1,v.mask|m,need|p,items+[(v,r)])
    selected=EMPTY
    where="-"
    key="-"
    for j,(rights,items)in enumerate(packs(0,0,EMPTY,[])):
        if j>=64:
            break
        replace={v.mask:v for v,r in items}
        def edit(x):
            cost["scans"]+=1
            if x.mask in replace:
                return replace[x.mask]
            if not x.left:
                return x
            a,b=edit(x.left),edit(x.right)
            if a is x.left and b is x.right:
                return x
            cost["joins"]+=1
            return e.join(a,b)
        alt=edit(t)
        cost["joined"]+=1
        if e.score(alt)==score:
            check(literal_tree(alt)-menu==rights,"bad neutral packet")
            selected=rights
            where=",".join(r for v,r in items)
            key=alt.key.hex()
            break
    units=(1+cost["joins"]+cost["joined"])*len(e.columns)
    units+=(cost["scans"]+cost["copies"])*((e.n+63)//64)
    return selected,units,[len(rows),cost["joined"],where,key]
