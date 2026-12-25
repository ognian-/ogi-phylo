"""Nine paid first-escape policies on common checkpoint histories.

Only the endpoint is an initial action. Other history trees can refund
a price but cannot be used as teleportation to a different component.
"""
from pathlib import Path
import sys
from hashlib import sha256
from heapq import heappop, heappush
from itertools import product
from campaign import table
from optimal import check
from u29_region import encode, productions
from u30_oracle import decode
from u30_run import rows
from u30_suffix import expand
from u31_spr import regrafts
from u31_windows import Local
from u32_center import orient
from u32_check import move_set
from u32_support import support, signature
from u34_follow import follow
from u34_walk import attempt
from u35_band import CASE, original
from u35_check import prefix
from u35_examples import raw
from u36_shrink import REF
from u36_walk import solve


def sources(data,root,group):
    if group=='old':
        z=next(r for r in rows(REF/'u35-spr-examples.tsv') if r['type']=='unique')
        yield 'barrier',Local(raw(z)),-1,8,1
        for h in (18,54):
            yield f'old-{h}',Local(original(data)),h,116,1
        z=rows(REF/'u35-stall.tsv')[-1]
        r=Local(raw(dict(z,tips=z['words'])))
        r.name=CASE
        yield 'reduced',r,18,72,1
    else:
        for record,label in zip(rows(root/'random/inputs.tsv'),rows(root/'random/oracle.tsv'),strict=True):
            r=Local(record)
            if r.size==int(group):
                check(r.name==label['region'],'label')
                yield r.name,r,0,int(label['optimum']),int(label['count'])


def checkpoint(r,h):
    if h<0:
        return {r.start:r.score},r.start
    history,fee,seed,_,_=attempt(r,'PR-cover',None)
    paid,y,_=prefix(r)
    check(history==paid and y==seed and r.size*len(paid)==fee,'prefix mismatch')
    if h:
        result,log=follow(r,False,h)
        for _,name,cost,_,fan,new,extra,score,best in log:
            t=decode(name,r.all)
            neighbors=move_set(t)
            fresh=neighbors-paid.keys()
            check(paid[t]==cost and fan==len(neighbors) and new==len(fresh),'fan')
            for x in fresh:
                paid[x]=r.price(x)
                if (paid[x],x)<(paid[seed],seed):
                    seed=x
            check((r.size*len(paid)-fee,paid[seed],encode(seed))==(extra,score,best),'paid prefix')
        check(result[-2:]==(paid[seed],encode(seed)),'old seed')
    return paid,seed


def walk(r,history,seed,level,policy,label):
    budget=108*r.quota
    entry=history[seed]
    heap=[]
    offered=set()
    paid=history.copy()
    reads=0
    best=seed
    def keys(t):
        nonlocal reads
        parts=productions(t)
        values={m for m,x,y in parts if m!=r.all} if policy=='clade' else set(parts)
        reads+=len(values)
        return values
    reference=keys(seed) if policy!='blind' else set()
    def put(t):
        if t in offered:
            return
        offered.add(t)
        common=0 if policy=='blind' or t==seed else len(keys(t)&reference)
        draw=sha256(f'{label}/follow/{r.name}/{encode(t)}'.encode()).digest()
        heappush(heap,(paid[t],common,draw,t))
    logs=[]
    reason='floor'
    if entry>r.lower:
        reason='closed'
        put(seed)
    while heap:
        value,common,_,tree=heappop(heap)
        fan=regrafts(tree)
        check(fan==move_set(tree),'different SPR edges')
        unseen=fan-paid.keys()
        refuse=r.size*(len(paid)+len(unseen))>budget
        if not refuse:
            for t in unseen:
                paid[t]=r.price(t)
            x=min(fan,key=lambda t:(paid[t],t))
            if paid[x]<entry:
                best=x
                reason='escape'
            elif level!='strict':
                for t in fan:
                    if paid[t]<=entry+(level=='up'):
                        put(t)
        logs.append((len(logs),encode(tree),value,common,len(fan),len(unseen),int(refuse),
                     len(paid)*r.size,reads,paid[best],encode(best)))
        if refuse:
            reason='budget'
            break
        if reason=='escape':
            break
    return (len(history)*r.size,entry,encode(seed),reason,len(logs),len(offered),reads,
            len(paid)*r.size,paid[best],encode(best)),logs


def run(build,data,root,out,group,label='U36'):
    records,steps=[],[]
    for name,r,h,optimum,count in sources(data,root,group):
        history,seed=checkpoint(r,h)
        expected={}
        signatures=set()
        for level,policy in product(('strict','neutral','up'),('blind','clade','rule')):
            key=(name,level,policy)
            info,path=walk(r,history,seed,level,policy,'U34' if h>0 else label)
            charged,cap=info[-3:-1]
            check(optimum<=cap<=info[1] and charged<=108*r.quota,'overdraft')
            if level!='up' and h!=0:
                check(cap==info[1]==optimum+1 and info[3]=='closed','lost plateau')
            if (charged,cap) not in expected:
                depth=9 if r.size==12 and r.width==20 else 8 if r.size>=10 else 1
                meta,fee,dag=solve(build,r,'filter/solver',depth,cap,216*r.quota-charged)
                visits=0
                stamp='-'
                if dag:
                    check((meta['price'],meta['count'])==(optimum,count),'wrong optimum')
                    names={orient(t,r.all+1) for t in expand(dag,str(len(dag)),2*r.all+1)}
                    check(len(names)==count and all(r.price(t)==optimum for t in names),'incorrect return')
                    stamp=signature(*support(dag,str(len(dag)),r.all+1))
                    signatures.add(stamp)
                    visits=len(dag)+r.size+sum(x[3].count('/') for x in dag)
                expected[charged,cap]=(fee+charged,int(bool(dag) or cap==r.lower),int(bool(dag)),
                    optimum if dag else cap,meta['count'],visits,stamp)
            result=(*key,r.size,r.width,h,optimum,count,*info,*expected[charged,cap])
            records.append(result)
            steps.extend((*key,*v) for v in path)
            print(*result[:-1],flush=True)
        check(len(signatures)<=1,'support disagreement')
    check(len(records)==(36 if group=='old' else 108),'missing cells')
    table(out/f'cross-{group}.tsv','case level policy n width horizon optimum winners prefix entry seed '
          'reason scans offered reads paid cap tree total proven complete score count visits support',records)
    table(out/f'cross-{group}-path.tsv','case level policy step tree price priority fan fresh refused paid '
          'reads cap leader',steps)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:5]),*sys.argv[5:])
