"""Measure four more readings within each selected A31 right response."""
from collections import Counter
from functools import lru_cache

from a26_marked import check,table
from a28_d6 import weights
from a31_d6 import layout,RIGHT
from a32_d6 import cells
from a34_d6 import geometry,charges

MORE=(1491,288,1017,166)
SITES=RIGHT+MORE
LIMIT=256
ONES=sum(1<<(2*i)for i in range(len(SITES)))


def inventory(p,infos,design_,out):
    groups=design_[2]
    ids,bank=layout(infos,groups,1,SITES)
    weights_={r:weights(p,r)for r in infos}
    mapping={}
    money=Counter()
    counts=Counter()
    with (out/'d6-rows.tsv').open()as stream:
        next(stream)
        for line in stream:
            b,c,i,x,y,e,l,h,*other=map(int,line.split())
            idx=ids[(b,c),y]
            check(mapping.setdefault(idx,h)==h,'misaligned extended right key')
            money[idx]+=weights_[b,c][e]*other[-1]
            counts[idx]+=1
    order=sorted(money,key=lambda i:(-money[i],i))
    selected=[(j,i,mapping[i],money[i],counts[i])for j,i in enumerate(order,1)
              if j<=LIMIT and max(d for d,t,c in bank[i])<=7]
    check(len(order)==len(bank)==2310,'wrong right extension domain')
    return ids,bank,selected


@lru_cache(maxsize=32768)
def deltas(empty):
    return sum(bool(empty>>(2*j)&1)<<(4*j)for j in range(len(SITES)))


def resolve(nodes,reverse,work):
    """Subset recurrence with named children. Include prior junction scores."""
    menus=[]
    for degree,tips,children in nodes:
        data=[{(t,0):1}for t in tips]+[menus[c]for c in children]
        check(len(data)==degree and 1<degree<=7,'unexpected right junction')
        partial={1<<i:profile for i,profile in enumerate(data)}
        for mask in range(1,1<<degree):
            if mask in partial:continue
            result=Counter()
            anchor=(1<<(mask.bit_length()-1)) if reverse else (mask&-mask)
            z=(mask-1)&mask
            while z:
                if z&anchor:
                    a,b=partial[z],partial[mask^z]
                    work[2]+=len(a)*len(b)
                    for (m,s),u in a.items():
                        for (n,t),v in b.items():
                            y=m&n
                            missing=ONES&~(y|(y>>1))
                            x=(y|3*missing) if not reverse else y|((m|n)&(3*missing))
                            result[x,s+t+deltas(missing)]+=u*v
                z=(z-1)&mask
            partial[mask]=result
            work[0]+=1
            work[1]+=len(result)
        menus.append(partial[(1<<degree)-1])
    return menus[-1]


def acquire(p,inv,target,reverse):
    ids,bank,selected=inv
    wanted={k for j,i,k,money,n in selected}
    with (p.a31/'d6-right.txt').open()as stream:
        previous={idx:cells(line)for idx,line in enumerate(stream)if idx in wanted}
    work=[0,0,0]
    with (target/'d6-wider.txt').open('w')as stream:
        for j,i,k,money,n in selected:
            wide=resolve(bank[i],reverse,work)
            base=Counter()
            for (m,s),count in wide.items():base[m&((1<<22)-1),s&((1<<44)-1)]+=count
            check(base==previous[k],'wrong projection on right')
            print(len(wide),*(z for kv,v in sorted(wide.items())for z in (*kv,v)),file=stream)
            if j%32==0:print('d6 right',j,*work,flush=True)
    table(target/'d6-right-keys.tsv','rank key rhs exposure rows',selected)
    return ('wider',0,len(selected),*work)


def encode(infos,inv,build,out,replay):
    ids,bank,selected=inv
    index={k:i for i,(j,k,h,w,n)in enumerate(selected)}
    active=None
    with (build/'old').open()as raw,(out/'d6-rows.tsv').open()as prices:
        next(prices)
        with (build/'widen').open('w')as stream:
            for a,b in zip(raw,prices,strict=True):
                box,c,i,x,y,e=map(int,b.split(None,6)[:6])
                r=box,c
                if active!=r:
                    active=r
                    info=infos[r]
                    left={}
                    right={}
                k=ids[r,y]
                if k not in index:continue
                if x not in left:left.update(geometry(info,0,[x],MORE,replay))
                if y not in right:right.update(geometry(info,1,[y],MORE,replay))
                room,fee=charges(info,MORE,left[x],right[y],e)
                check(int(b.rsplit(None,5)[1])==room,'changed allowance')
                print(index[k],k,b.rsplit(None,1)[-1],*fee,*left[x][5],a,end='',file=stream)
