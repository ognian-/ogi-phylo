"""Reopen the frozen A26 compulsory-edge chart of box 1."""
from collections import Counter
from functools import lru_cache
from heapq import nlargest

from a26_marked import axes,check,key,read,table
from a26_marked_prices import affordable,bank,hierarchy,curve
from a26_marked_check import rebuild
from a28_d6 import charts,weights
from a33_d6_pressure import compare,reading
from a34_d6 import SMALL


def initial(p,infos):
    expected={(key(t),int(t['extra'])):int(t['factors'])
              for t in read(p.a26,'d6-receipts.tsv')if key(t)in SMALL}
    counts=Counter()
    for r,info in infos.items():
        n,k,ids,h,q,f,factors=info
        target=[q[i]for i in axes(info,r)]
        side=[bank(t,target)for t in factors]
        money=weights(p,r)
        for i,(x,y,d,limits) in enumerate(charts(p,r),1):
            a,A=side[0](x)
            b,B=side[1](y)
            for e in range(min(max(money),d)+1):
                old=min(affordable(z,w,c-e)for z,w,c in zip(A,B,limits,strict=True))
                counts[r,e]+=old
                if old:yield money[e]*old,r,i,x,y,e,old
        for t in side:t.cache_clear()
    check(counts==expected,'unexpected A26 chart terms')


def pressure(infos,top):
    @lru_cache(maxsize=None)
    def local(r,j,x):
        *_,q,forces,factors=infos[r]
        h,v=hierarchy(factors[j],x)
        _,fees=rebuild(factors[j],x,q)
        d=[reading(curve(h,col),fee)for col,fee in zip(q,fees,strict=True)]
        return v,d
    rank=Counter()
    census=Counter()
    for money,r,i,x,y,e,old in top:
        u,a=local(r,0,x)
        v,b=local(r,1,y)
        for site,l,t in zip(infos[r][2],a,b,strict=True):
            for j,hits in enumerate(compare(l,t,0)):
                if hits:
                    rank[site,j]+=money*hits//(u*v)
                    census[site,j]+=1
    mass=sum(t[0]for t in top)
    for j in range(3):
        order=sorted((s for s,q in rank if q==j),key=lambda s:(-rank[s,j],s))
        for i,s in enumerate(order,1):
            yield (('left','right','both')[j],i,s,census[s,j],rank[s,j],len(top),mass)


LEFT=(1707,1671,2205,1737,1638,279)
RIGHT=(960,1188,2040,786,1134,735)
AUX=(288,166,717,807,792,1815)
SITES=LEFT+RIGHT+AUX


def layout(infos,old):
    from a31_d6 import layout as maps
    groups={r:[]for r in SMALL}
    for _,r,i,x,y,e,v in old:groups[r].append((0,x,y,e,v))
    return [maps(infos,groups,j,cols)for j,cols in ((0,LEFT),(1,RIGHT),(1,AUX))]


def sides(infos,old,replay):
    from a34_d6 import geometry
    words={r:[set(),set()]for r in SMALL}
    for m,r,i,x,y,e,v in old:
        words[r][0].add(x)
        words[r][1].add(y)
    return {r:[geometry(info,j,sorted(words[r][j]),SITES,replay)
               for j in (0,1)]for r,info in infos.items()}

CAPS=((4,5,6,4,3,5),(4,7,7,6,6,6),(6,7,7,7,3,4))
LABELS=('small','large','second')


def ordered(design,old,j):
    ids,bank=design[j]
    mass=Counter()
    for money,r,i,x,y,e,v in old:
        mass[ids[r,x if not j else y]]+=money
    order=sorted(mass,key=lambda k:(-mass[k],k))
    return order,[bank[i]for i in order]

FIELDS='box class rank left right extra lhs primary secondary room old small large other across joint'


def common(left,right,room,replay):
    """Match two disjoint readings of the same right refinements."""
    if room<0:return 0
    if not replay:
        t=sum(right[:room+1])
        best=t
        for i in range(room+1):
            t+=left[i]-right[room-i]
            best=min(best,t)
        return best
    stock=list(right)
    total=0
    for i in range(room,-1,-1):
        demand=left[i]
        for j in range(room-i,-1,-1):
            n=min(demand,stock[j])
            stock[j]-=n
            demand-=n
            total+=n
            if not demand:break
    return total


def amounts(old,infos,design,local,out,replay):
    from a32_d6 import cells
    from a34_d6 import charges
    limit=8
    order=[]
    for j,label in enumerate(LABELS):
        sequence,_=ordered(design,old,j)
        with (out/f'd6-{label}.txt').open('rb') as raw:
            order.append({i:line for i,line in zip(sequence,raw,strict=True)})
    complete={}
    for r,info in infos.items():
        n,k,ids,h,q,f,factors=info
        for j,cols in enumerate((LEFT,RIGHT,AUX)):
            possible=[]
            for idx,site in enumerate(cols):
                col=q[ids.index(site)]
                mask=factors[int(j>0)][0]
                red,blue=[sum(bool(t==z and mask>>i&1)for i,t in enumerate(col))for z in (1,2)]
                if min(red,blue)>CAPS[j][idx]:possible.append(idx)
            complete[r,j]=tuple(possible)

    @lru_cache(maxsize=150000)
    def packed(j,key,volume,terms,hidden):
        profile=cells(order[j][key])
        result=[0]*(limit+1)
        missing=volume-sum(profile.values())
        check(missing>=0 and (not missing or hidden),'bad volume under cap')
        if missing:
            # At least one coordinate with sufficient minority support
            # missed its cap. Other charges can all be zero.
            min_charge=min(max(0,CAPS[j][i]+1+terms[i][1]//4-terms[i][0])
                           for i in hidden)
            if min_charge<=limit:result[min_charge]=missing
        for (m,s),count in profile.items():
            total=0
            for i,(fee,opposite)in enumerate(terms):
                mask=m>>(i*2)&3
                score=s>>(i*4)&15
                check(mask and score<=CAPS[j][i],'invalid measured reading')
                if replay:
                    mismatch=min(int(not mask&k)+int(not opposite&k)for k in (1,2))
                else:mismatch=int(not mask&opposite)
                total+=max(0,score+opposite//4+mismatch-fee)
            if total<=limit:result[total]+=count
        return tuple(result)

    @lru_cache(maxsize=50000)
    def pairing(A,B):
        return tuple(common(A,B,room,replay)for room in range(limit+1))

    for money,r,i,x,y,e,prior in old:
        a,b=local[r][0][x],local[r][1][y]
        room,fees=charges(infos[r],SITES,a,b,e)
        check(0<=room<=limit,'outside chart range')
        keys=[ids[r,y if j else x]for j,(ids,bank)in enumerate(design)]
        h=[]
        for j,key_ in enumerate(keys):
            terms=tuple((fees[t],(a if j else b)[5][t])for t in range(6*j,6*j+6))
            h.append(packed(j,key_,(b if j else a)[0],terms,complete[r,j]))
        A,B,C=h
        small=min(prior,sum(A[:room+1])*b[0])
        large=min(prior,a[0]*sum(B[:room+1]))
        other=min(prior,a[0]*sum(C[:room+1]))
        if replay:
            across=min(prior,sum(n*sum(B[:room-t+1])for t,n in enumerate(A[:room+1])))
        else:
            across=min(prior,sum(n*sum(A[:room-t+1])for t,n in enumerate(B[:room+1])))
        both=pairing(B,C)
        joint=min(prior,sum(n*both[room-t]for t,n in enumerate(A[:room+1])))
        check(0<=joint<=min(other,across)<=across<=min(small,large)<=prior,
              'invalid box 1 prices')
        yield (*r,i,x,y,e,*keys,room,prior,small,large,other,across,joint)


def issue(old,infos,design,local,out,target,replay):
    with (target/'d6-one.tsv').open('w')as stream:
        print(*FIELDS.split(),sep='\t',file=stream)
        for row in amounts(old,infos,design,local,out,replay):
            print(*row,sep='\t',file=stream)
