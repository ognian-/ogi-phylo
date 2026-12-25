"""Apply the left six-site panel to disjoint A33 widening terms."""
from collections import Counter
from functools import lru_cache
from heapq import nlargest

from a26_marked import check,table,read,key
from a26_marked_prices import hierarchy
from a28_d6 import MENUS,weights
from a31_d6 import layout,encode_side
from a32_d6 import cells
from a33_d6_tail import SITES,acquire as solve
from a35_d6 import columns

LIMIT=8192


def terms(p):
    fees={r:weights(p,r)for r in MENUS}

    def candidates():
        with (p.a33/'d6-rows.tsv').open()as stream:
            next(stream)
            for row in stream:
                if not row.startswith('126\t'):break
                b,c,i,x,y,e=map(int,row.split(None,6)[:6])
                v=int(row.rsplit(None,1)[-1])
                yield v*fees[b,c][e],(b,c),i,x,y,e,v

    top=nlargest(LIMIT,candidates())
    check(len(top)==LIMIT and top[-1][0]>0,'short A33 opening')
    return top


def acquire(infos,build,target,chosen,replay,reference):
    groups={r:[]for r in MENUS}
    for _,r,i,x,y,e,v in chosen:groups[r].append((0,x,y,e))
    ids,bank=layout(infos,groups,0,SITES)
    solve(build,reference,bank,list(bank),replay)
    raw=target/'d6-tail.txt'
    if replay:(build/'d6-tail.txt').replace(raw)
    with raw.open()as stream:
        measured={i:cells(line)for i,line in zip(bank,stream,strict=True)}
    for (r,x),i in ids.items():
        check(sum(measured[i].values())==hierarchy(infos[r][-1][0],x)[1],
              'short widened profile')
    work=tuple(map(int,(build/'tail.log').read_text().splitlines()[-1].split()))
    print('d6 A33 transfer',len(ids),len(bank),*work,flush=True)
    table(target/'d6-tail-work.tsv','words keys cells stars retained products',[
          (len(ids),len(bank),sum(map(len,measured.values())),*work)])
    return ids,measured


def project(info,j,word,replay):
    _,_,ids,_,q,_,factors=info
    ii=tuple(ids.index(s)for s in columns(info))
    return (*encode_side(info,j,word,ii,(),replay),hierarchy(factors[j],word)[1])


def complete(target):
    with (target/'d6-right.txt').open()as stream:
        for record,line in zip(read(target,'d6-right.tsv'),stream,strict=True):
            count,*values=map(int,line.split())
            indices=tuple(values[:count])
            k=values[count]
            it=iter(values[count+1:])
            rows=[(tuple(next(it)for _ in indices),next(it))for _ in range(k)]
            check(next(it,None)is None,'long complete record')
            yield (key(record),int(record['right'])),(indices,rows)


def cost(l,r,fee,replay):
    if replay:
        a=min(int(not l&j)+int(not r&j)for j in (1,2))
    else:a=int(not l&r&3)
    return max(0,l//4+r//4+a-fee)


def prices(infos,chosen,program,target,replay):
    ids,measured=program
    right=dict(complete(target))
    @lru_cache(maxsize=None)
    def side(r,j,w):
        return project(infos[r],j,w,replay)
    @lru_cache(maxsize=None)
    def demand(i,requirements):
        hist=Counter()
        for (m,s),n in measured[i].items():
            payment=0
            for j,(root,cap)in enumerate(requirements):
                whole=(s>>(4*j)&15)
                if replay:
                    whole+=min(int(not (m>>(2*j))&k)+int(not root&k)for k in (1,2))
                else:whole+=int(not (m>>(2*j))&root)
                payment+=max(0,whole-cap)
            hist[payment]+=n
        return hist
    for weight,r,i,x,y,e,v in chosen:
        info=infos[r]
        ordered=columns(info)
        selected=tuple(ordered.index(s)for s in SITES)
        A,B=side(r,0,x),side(r,1,y)
        miss=((A[2]&B[3])|(A[3]&B[2]))&~(A[4]|B[4])
        room=2*len(ordered)-info[1]-e-A[0]-B[0]-miss.bit_count()
        fee=tuple(a+b+((miss>>info[2].index(s))&1)for s,a,b in zip(ordered,A[1],B[1],strict=True))
        check(room>=0,'invalid widened allowance')
        k=ids[r,x]
        def match(current,extra):
            req=tuple((current[j]&3,fee[j]-current[j]//4)for j in selected)
            return sum(n for payment,n in demand(k,req).items()if payment+extra<=room)
        left=min(v,B[-1]*match(B[6],0))
        joint=left
        if (r,y)in right:
            index,rows=right[r,y]
            full=seen=0
            for colors,n in rows:
                current=list(B[6])
                change=0
                for j,color in zip(index,colors,strict=True):
                    current[j]=color
                    if j not in selected:change+=cost(A[6][j],color,fee[j],replay)
                if change<=room:full+=n*match(current,change)
                seen+=n
            check(seen==B[-1],'widened right volume')
            joint=min(left,full)
        yield (*r,i,x,y,e,k,room,int((r,y)in right),v,left,joint)


def transfer(infos,build,target,chosen,replay,reference):
    program=acquire(infos,build,target,chosen,replay,reference)
    table(target/'d6-opening.tsv','box class rank left right extra key room complete previous six joint',
          list(prices(infos,chosen,program,target,replay)))
