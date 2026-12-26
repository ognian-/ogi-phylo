"""Replay the price discontinuity and every one-tip or one-column deletion.

Retain the original random stream name for the heap order on reductions.
A separation means Short4 completes within 216Q while Short2 fails.
"""
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u29_region import encode
from u30_run import rows
from u31_windows import Local
from u32_check import move_set
from u32_support import support,signature
from u34_walk import attempt
from u35_check import prefix
from u36_walk import solve
from u37_witness import smaller
from u38_walk import policy,follow

CASE='new-12-20-1'


def drops(r):
    for j in range(r.size):
        tips=[v for k,v in enumerate(r.tips.values())if j!=k]
        yield f'tip{j}',make(r,smaller(r.start,j),r.above,tips,r.width)
    for j in range(r.width):
        def cut(v):
            k=4*(r.width-1-j)
            return v&((1<<k)-1)|(v>>(k+4))<<k
        yield f'site{j}',make(r,r.start,cut(r.above),[cut(x)for x in r.tips.values()],r.width-1)


def make(r,tree,above,tips,width):
    return Local(dict(region=r.name,panel=r.panel,n=len(tips),width=width,offset=0,start=encode(tree),
                      above=format(above,'x'),tips=','.join(format(x,'x') for x in tips)))


def scan(build,r,record,large=False):
    paid,seed,scans=prefix(r)
    entry=paid[seed]
    fee=len(paid)*r.size
    mode,depth,_,amount=policy(r,'short4',entry)
    paths={}
    traces={}
    for arm in ('short2','short4'):
        step=policy(r,arm,entry)[-1]
        q=paid.copy()
        champion,cost,trail=follow('U38',r,step,q,seed,scans,move_set)
        paths[arm]=(cost,q[champion])
        traces[arm]=trail
    cost2,cap2=paths['short2']
    cost4,cap4=paths['short4']
    check(cost4>=cost2 and cap4<=cap2,'not a prefix')
    prefix_fields=(r.size,r.width,depth,r.quota,r.score,fee,entry,cost2,cap2,cost4,cap4)
    if cap4==cap2:
        # Same chart with at most as much room cannot rescue a refusal.
        return (*prefix_fields,'-','-','-','-',0),False
    cache={}
    def chart(cap):
        if cap not in cache:
            meta,bill,dag=solve(build,r,mode,depth,cap,65536*r.quota)
            check(dag and meta['price']<=cap,'no verification chart')
            cache[cap]=(bill,meta['price'],meta['count'],signature(*support(dag,str(len(dag)),r.all+1)))
        return cache[cap]
    def test(cost,cap):
        budget=216*r.quota-fee-cost
        bill=chart(cap)[0]
        if bill>budget:
            meta,used,partial=solve(build,r,mode,depth,cap,budget)
            check(not partial and used<=budget and meta['price']==-1 and meta['count']==0,'partial chart')
        return fee+cost+bill
    two,four=test(cost2,cap2),test(cost4,cap4)
    if large:
        raw,invoiced,best,_,_=attempt(r,'PR-cover',None)
        check((invoiced,best,raw)==(fee,seed,paid),'wrong entry')
        course=[(-1,encode(seed),entry,0,0,0,0,0,0,encode(seed),entry)]
        for j,line in enumerate(course+traces['short4']):
            cap=line[-1]
            price=chart(cap)[0]
            record.append((j,0 if not j else line[7],line[-2],cap,line[-3],price,fee+line[-3]+price,
                           int(fee+line[-3]+price<=216*r.quota),*chart(cap)[1:]))
    check(len({z[1:]for z in cache.values()})==1,'cap changed support')
    held=four<=216*r.quota<two
    return (*prefix_fields,two,four,*chart(cap4)[1:3],int(held)),held


def run(build,root,out):
    r,=[Local(z)for z in rows(root/'random/inputs.tsv')if z['region']==CASE]
    path=[]
    traces=[]
    checks=[]
    base,held=scan(build,r,path,True)
    check(held,'no initial separation')
    ref,=rows(root/'random'/CASE/'short4/runs.tsv')
    check(path[-1][-1]==ref['signature'] and path[-1][6]==int(ref['spent']) and
          any(x[7]for x in path),'different terminal support')
    def key(r):
        return r.start,r.above,tuple(r.tips.values()),r.width
    queue=[(r,base)]
    labels={key(r):0}
    for stage,(r,base) in enumerate(queue):
        traces.append((stage,encode(r.start),format(r.above,'x'),','.join(format(x,'x')for x in r.tips.values()),*base))
        for cut,s in drops(r):
            line,test=scan(build,s,path)
            if test and key(s) not in labels:
                labels[key(s)]=len(queue)
                queue.append((s,line))
            target=labels.get(key(s),'-')
            check(test==(target!='-'),'different reduction')
            print(stage,cut,*line,flush=True)
            checks.append((stage,cut,target,*line))
    fields='n width depth quota initial prefix entry cost2 cap2 cost4 cap4 spent2 spent4 optimum names strict'
    table(out/'stall.tsv','level start reference tips '+fields,traces)
    table(out/'stall-check.tsv','level cut next '+fields,checks)
    table(out/'stall-path.tsv','fans refused tree cap extra chart total finished optimum names signature',path)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
