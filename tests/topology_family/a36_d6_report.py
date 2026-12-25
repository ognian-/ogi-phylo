"""Price disjoint right replies and replace each signed d6 term once."""
from collections import Counter,defaultdict
from functools import lru_cache
from pathlib import Path
from subprocess import run
from unittest.mock import patch
import os,sys

from a26_marked import read,key,table,check,ROOT
from a19_repack import pin
from a28_d6 import MENUS,weights
from a35_d6 import premises,terms,contexts,LI,PANEL
from a35_d6_credit import right_bank
from a35_d6_wide import cost
from a35_d6_report import next_terms
from a36_d6 import PREVIOUS,HERE,QUERIES,collect
from a36_d6_common import separate,responses,convolution
from a36_d6_extra import WIDER

TASKS=('no_room','eighteen','other','extra807','wider')


def load(data):
    source=data/PREVIOUS
    for line in (ROOT/'publication/A35-B35/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        pin(source/name,digest)
    saved={(key(z),int(z['rank'])):int(z['combined'])for z in read(source,'d6-rows.tsv')}
    missed=set()
    for z in read(source,'d6-credit.tsv'):
        tag=key(z),int(z['rank'])
        check(saved[tag]==int(z['previous']),'old row identity')
        saved[tag]=int(z['joint'])
        if int(z['exact']):missed.add(tag)
    check(len(missed)==40,'old misses')
    return source,saved,missed


def replies(build,hists,orders,reverse):
    raw=build/'requests'
    with raw.open('w')as file:
        for index,h in sorted(hists.items()):
            # Primitive counts are accumulated only within a single query.
            check(sum(h.values())<2**64,'response exceeds count type')
            print(len(h),len(PANEL),len(orders[index]),file=file)
            for (u,s),n in sorted(h.items()):print(u,s,n,file=file)
            for req,free in sorted(orders[index]):
                print(free,*[v for pair in req for v in pair],file=file)
    run([os.environ.get('CXX','g++'),'-O3','-march=native','-std=c++17',
         HERE/'a36_d6_price.cpp','-o',build/'price'],check=True)
    with raw.open('rb') as f:
        answer=run([build/'price',str(int(reverse))],stdin=f,capture_output=True,check=True)
    vals=iter(map(int,answer.stdout.split()))
    values={}
    for index,h in sorted(hists.items()):
        volume=sum(h.values())
        for req,free in sorted(orders[index]):
            n=next(vals)
            check(0<=n<=volume,'unattainable volume')
            values[index,req,free]=n
    check(next(vals,None)is None,'long response')
    return values


def process(data,build,source,dest,reverse=False,all_queries=True):
    old,saved,missed=load(data)
    p,infos=premises(data)
    stocks=[collect(data,source,dest,QUERIES,reverse)]
    if all_queries:
        (dest/'wider').mkdir(exist_ok=True)
        with patch.dict(QUERIES,WIDER):
            stocks.append(collect(data,source/'wider',dest/'wider',WIDER,reverse))
    ts=[t for t in terms(p,True)if t.measured in QUERIES and saved.get((t.r,t.i),t.previous)]
    check(missed<={(t.r,t.i)for t in ts},'missing old rows')
    bank=right_bank(p,old,{(t.r,t.y):t for t in ts})
    hists={}
    orders=defaultdict(set)
    state=lru_cache(None)(lambda r,x:separate(infos,r,x))
    @lru_cache(None)
    def covers(r,x,condition,req,free):
        caps,ops,room=condition
        groups=[]
        for raw,(m,a),cap,opp in zip(state(r,x),req,caps,ops,strict=True):
            groups.append({(cost(y,m,a,reverse),cost(y,opp,cap,reverse))for y in raw})
        value=convolution(groups,free)
        if value<0:return -1
        high=free+sum(max(y-x for x,y in g)for g in groups)
        check(value<=high,'invalid independent difference')
        return 2 if high<=room else 1 if value<=room else 0
    logs=[]
    for t,c in zip(ts,contexts(infos,ts,reverse),strict=True):
        queries=[]
        for j,stock in enumerate(stocks):
            if (t.r,t.x)not in stock:continue
            k,i,q,h=stock[t.r,t.x]
            check(k==t.measured,'changed measured key')
            index=j,k,i
            hists[index]=h
            queries.append((index,q))
        check(queries and queries[0][0][0]==0,'unaddressed word')
        charges=[]
        for (req,free),count in sorted(responses(t,c,bank,infos,reverse).items()):
            hit=None
            for index,q in queries:
                status=covers(t.r,t.x,q,req,free)
                if status:
                    hit=index if status>0 else None
                    if hit:orders[hit].add((req,free))
                    break
            if status>=0:charges.append((hit,req,free,count,status))
        logs.append((t,c.L[-1],charges))
    print('d6 priced',len(ts),len(missed),covers.cache_info(),sum(map(len,orders.values())),flush=True)
    values=replies(build,hists,orders,reverse)
    rows=[]
    for t,v,charges in logs:
        tag=t.r,t.i
        prev=saved.get(tag,t.previous)
        stage=0 if t.measured in (0,5) else 1 if t.measured==18 else 2 if t.measured in (31,139) else 3
        first=second=0
        hits=Counter()
        for index,req,free,n,status in charges:
            actual=v if index is None else values[index,req,free]
            first+=n*(actual if index and not index[0]else v)
            second+=n*actual
            hits[-1 if index is None else index[0]]+=1
            hits['conditional']+=status==1
        start=min(prev,first)
        result=min(start,second)
        rows.append((*t.r,t.i,t.x,t.y,t.e,t.measured,t.left,t.rhs,t.room,t.weight,
                     int(tag in missed),len(charges),hits[0],hits[1],hits['conditional'],hits[-1],
                     prev,*([prev]*stage+[start]*(4-stage)),result))
    table(dest/'d6-rows.tsv','box class rank left right extra measured_key full_key rhs room multiplier '
          'failed replies first second conditional miss previous '+' '.join(TASKS),rows)
    report(p,old,dest,rows,saved)


def report(p,old,dest,rows,saved):
    phases=('previous',*TASKS)
    regional={(key(z),int(z['extra'])):[int(z['joint'])]*len(phases)for z in read(old,'d6-receipts.tsv')}
    bucket=defaultdict(list)
    for row in rows:
        r=row[0:2]
        prev,*prices=row[-len(phases):]
        check(all(u>=v>=0 for u,v in zip([prev]+prices,prices)),'term increased')
        saved[r,row[2]]=prices[-1]
        bucket[row[6]].append(row)
        for j,v in enumerate(prices,1):
            regional[r,row[5]][j]-=prev-v
    table(dest/'d6-receipts.tsv','box class extra '+' '.join(phases),
          [(*r,e,*v)for (r,e),v in sorted(regional.items())])
    ledger=[]
    for z in read(old,'d6-ledgers.tsv'):
        a=key(z)
        r=p.refs[a]
        prior=int(z['joint'])
        prices=[prior]*len(phases)
        if r in MENUS:
            k=min(p.meta[q]for q in p.aliases[r])
            values=[0]*len(phases)
            for i,n in enumerate(p.copies[a]):
                for j,q in enumerate(regional[r,p.meta[a]+i-k]):
                    check(q>=0,'negative region')
                    values[j]+=q*n*p.ways[a]
            check(values[0]>=prior,'wrong regional premise')
            prices=list(map(min,prices,values))
        ledger.append((*a,*prices))
    totals=tuple(map(sum,zip(*(t[2:]for t in ledger),strict=True)))
    check(len(ledger)==552 and totals[0]==int(read(old,'d6-final.tsv')[0]['joint']),'wrong predecessor')
    table(dest/'d6-ledgers.tsv','box class '+' '.join(phases),ledger)
    table(dest/'d6-final.tsv','classes improved zero '+' '.join(phases),[
        (len(ledger),sum(r[-1]<r[2]for r in ledger),sum(not r[-1]for r in ledger),*totals)])
    table(dest/'d6-actions.tsv','step rows zero classes before after saved',[
        (label,sum(t[17+j]<t[16+j]for t in rows),sum(t[17+j]==0<t[16+j]for t in rows),
         sum(t[j+2]<t[j+1]for t in ledger),totals[j-1],totals[j],totals[j-1]-totals[j])
        for j,label in enumerate(TASKS,1)])
    table(dest/'d6-families.tsv','measured_key group rows improved zero missed cells previous first wider',[
        (k,label,len(block),sum(t[-1]<t[17]for t in block),sum(not t[-1]for t in block),
         sum(t[16]>0 for t in block),sum(t[16]for t in block),
         *(sum(t[j]*t[10]for t in block)for j in (17,-2,-1)))
        for k,tree in sorted(bucket.items()) for label in ('all','old')
        if (block:=[t for t in tree if label=='all' or t[11]])])
    next_terms(p,dest,saved)
    print('d6 upper',totals[-1],flush=True)


if __name__=='__main__':
    mode,data,build,src,dest=sys.argv[1:]
    process(*map(Path,(data,build,src,dest)),mode=='replay',mode!='short')
