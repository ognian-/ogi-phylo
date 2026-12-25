"""Short atomic best-first fans and a paid fail-then-restart family chart."""
from fractions import Fraction
from pathlib import Path
import resource
import sys
from time import perf_counter_ns
from unittest.mock import patch

from campaign import table
from optimal import check
from u29_region import encode,pair
from u31_spr import regrafts
from u32_center import orient
from u32_support import support,signature
from u34_walk import CLOCKS,attempt,cpu_total,eligible
from u35_walk import KEY,NATIVE
from u36_inputs import Frame
from u36_walk import solve,HEAD,AUX
import u36_walk
from u37_frame import PREVIOUS

ARMS=('eight','filter','follow','select','short4','short8','stage12','stage48')
DURATION={'short4':4,'short8':8,'stage12':8,'stage48':18}
STAGE={'stage12':12,'stage48':48}
FIELDS=NATIVE+' '+AUX
HEADER=KEY+' stage cap allowed spent price count '+FIELDS
TIMING=KEY+' stage cpu wall '+CLOCKS+' rss'


def sequence(group,i):
    j=i%len(ARMS)
    return ARMS[j:]+ARMS[:j]


def policy(r,arm,entry):
    path,depth,route=u36_walk.policy(r,'select' if arm in DURATION else arm,entry)
    return path,depth,STAGE.get(arm,0) if route=='follow' else 0,DURATION.get(arm,18) if route=='follow' else 0


def continuation(label,r,amount,paid,seed,scans,neighbors=regrafts):
    """Keep the U36 best-first code and exact atomic fan boundary."""
    with patch.object(r,'quota',Fraction(amount*r.quota,18)):
        return u36_walk.continuation(label,r,'follow' if amount else '-',paid,seed,scans,neighbors)


def transaction(label,build,root,group,r,arm,plan=policy):
    cpu,wall=cpu_total(),perf_counter_ns()
    def elapsed():
        return cpu_total()-cpu,perf_counter_ns()-wall
    key=group,r.name,arm
    paid,fee,champion,_,scans=attempt(r,'PR-cover',None)
    entry,initial=paid[champion],len(paid)
    prefix_clock=elapsed()
    path,depth,stage,span=plan(r,arm,entry)
    remaining=216*r.quota-fee
    charts=[]
    stamps=[]
    meta=dict.fromkeys((FIELDS+' '+CLOCKS+' rss').split(),0)

    def visit(cap,budget):
        nonlocal remaining
        start=elapsed()
        bill,debit,rows=solve(build,r,path,depth,cap,budget)
        remaining-=debit
        end=elapsed()
        num=len(charts)+1
        charts.append((*key,num,cap,budget,debit,bill['price'],bill['count'],*(bill[k]for k in FIELDS.split())))
        stamps.append((*key,num,*(v-u for u,v in zip(start,end)),*(bill[k]for k in CLOCKS.split()),bill['rss']))
        for k in meta:
            if k in ('rss','ord_peak'):
                meta[k]=max(meta[k],bill[k])
            else:
                meta[k]+=bill[k]
        meta.update(price=bill['price'],count=bill['count'])
        return rows

    seed,extra,logs=champion,0,[]
    lines=visit(entry,min(remaining,stage*r.quota)) if stage else []
    search_clock=prefix_clock
    if not lines:
        begin=elapsed()
        seed,extra,logs=continuation(label,r,span,paid,champion,scans)
        search_clock=tuple(a+c-b for a,b,c in zip(prefix_clock,begin,elapsed()))
        remaining-=extra
        lines=visit(paid[seed],remaining)
    total=216*r.quota-remaining
    cap=paid[seed]
    score,count,witness = cap,0,seed
    stamp = '-'
    visits = nc = nr = 0
    if lines:
        def first(j):
            _,mask,_,edges = lines[j-1]
            return (mask,) if edges=='-' else pair(*map(first,map(int,edges.split(',')[0].split('/'))))
        witness = orient(first(len(lines)),r.all+1)
        score,count = meta['price']+r.offset,meta['count']
    solved_clock = elapsed()
    if lines:
        clade,rule = support(lines,str(len(lines)),r.all+1)
        stamp = signature(clade,rule)
        visits = len(lines)+sum(x[3].count('/') for x in lines)+r.size
        nc,nr = len(clade),len(rule)
    end_clock = elapsed()
    proven = int(bool(lines) or score==r.lower)
    check(r.lower<=score<=cap<=entry and r.price(witness)==score,'not physical')
    observation = (*key,r.size,r.width,int(eligible(r)),depth,r.quota,r.score,r.lower,entry,fee,initial,len(logs),
                   len(paid)-initial,extra,cap,encode(seed),total,score,proven,int(bool(lines)),count,
                   encode(witness),visits,nc,nr,stamp)
    receipts = {
        'runs':[observation],
        'costs':[(*key,*(meta[k] for k in (NATIVE+' '+AUX).split()))],
        'time':[(*key,*prefix_clock,*search_clock,*(meta[k] for k in CLOCKS.split()),meta['rss'],
                 *solved_clock,*end_clock,resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)],
        'dag':[(*key,*z) for z in lines],
        'moves':[(*key,*z) for z in logs]
    }
    folder = root/group/r.name/arm
    folder.mkdir(parents=True)
    receipts.update(charts=charts,stamps=stamps)
    for book,fields in dict(HEAD,charts=HEADER,stamps=TIMING).items():
        table(folder/(book+'.tsv'),fields,receipts[book])
    print(*key,entry,cap,total,score,count,flush=True)


def run(frame,build,root,group,start=0,stop=1000,selected=None,arrangement=sequence,apply=transaction):
    # The fork isolates clock and memory counters, including any refusal.
    with patch.multiple(u36_walk,sequence=arrangement,transaction=apply):
        u36_walk.run(frame,build,root,group,start,stop,selected)


if __name__=='__main__':
    build,root=map(Path,sys.argv[1:3])
    run(Frame(None,PREVIOUS),build,root,sys.argv[3],*map(int,sys.argv[4:]))
