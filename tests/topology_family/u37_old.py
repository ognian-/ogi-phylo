"""The original and reduced stalls remain outside the U37 validation cohort."""
from itertools import product
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u29_region import encode
from u30_run import rows
from u30_suffix import expand
from u31_windows import Local
from u32_center import orient
from u32_support import support,signature
from u34_walk import attempt
from u35_band import CASE
from u35_examples import raw
from u36_cross import checkpoint,sources,walk,move_set
from u36_walk import solve
from u37_walk import ARMS,policy,continuation
from c37_sources import A36


def reduction(data,h):
    z=rows(data/A36/f'obstructions/reduction-{h}.tsv')[-1]
    r=Local(raw(dict(z,tips=z['words'])))
    r.name=CASE
    check(z['held']=='1' and z['component']!='-' and int(z['component'])>1 and
          z['winners']=='1','not a unique reduced stall')
    return f'reduced-{h}',r,h,int(z['optimal']),1


def cross(build,data,out):
    label="U34"
    group="reduced54"
    records,steps=[],[]
    for name,r,h,optimum,count in [reduction(data,54)]:
        history,seed=checkpoint(r,h)
        expected={}
        signatures=set()
        for level,policy in product(('strict','neutral','up'),('blind','clade','rule')):
            key=(name,level,policy)
            info,path=walk(r,history,seed,level,policy,'U34' if h>0 else label)
            charged,cap=info[-3:-1]
            check(optimum<=cap<=info[1] and charged<=108*r.quota,'overdraft')
            if level!='up':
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
    check(len(records)==9,'missing cells')
    table(out/f'cross-{group}.tsv','case level policy n width horizon optimum winners prefix entry seed '
          'reason scans offered reads paid cap tree total proven complete score count visits support',records)
    table(out/f'cross-{group}-path.tsv','case level policy step tree price priority fan fresh refused paid '
          'reads cap leader',steps)


def revisit(build,data,out,arms=ARMS,plan=policy,token='U34'):
    records=[]
    steps=[]
    cases=list(sources(data,None,'old'))[:2]
    cases.extend(reduction(data,h) for h in (18,54))
    for name,r,h,optimum,count in cases:
        paid,fee,seed,_,scans=attempt(r,'PR-cover',None)
        seen={}
        for arm in arms:
            path,depth,stage,span=plan(r,arm,paid[seed])
            if r.size<8:depth=1  # Six-tip barrier cannot project to eight names.
            remaining=216*r.quota-fee
            lines=[]
            sunk=0
            if stage:
                info,sunk,lines=solve(build,r,path,depth,paid[seed],min(remaining,stage*r.quota))
                remaining-=sunk
            a,extra,log=seed,0,[]
            prices=paid.copy()
            retry=int(stage>0 and not lines)
            if not lines:
                if span not in seen:
                    before=paid.copy()
                    best,cost,trail=continuation(token,r,span,before,seed,scans,move_set)
                    seen[span]=best,cost,trail,before
                a,extra,log,prices=seen[span]
                info,charge,lines=solve(build,r,path,depth,prices[a],remaining-extra)
                remaining-=extra+charge
            check(0<=remaining and optimum<=prices[a]<=paid[seed],'unpaid old policy')
            stamp='-'
            if lines:
                check((info['price']+r.offset,info['count'])==(optimum,count),'historical chart')
                names={orient(t,r.all+1) for t in expand(lines,str(len(lines)),2*r.all+1)}
                check(len(names)==count and all(r.price(t)==optimum for t in names),'incorrect return')
                stamp=signature(*support(lines,str(len(lines)),r.all+1))
            records.append((name,r.size,r.width,arm,optimum,paid[seed],fee,span,len(log),extra,
                           prices[a],encode(a),stage,sunk,retry,216*r.quota-remaining,
                           int(bool(lines)),info['count'],stamp))
            steps.extend((name,arm,*v)for v in log)
            print(name,arm,prices[a],bool(lines),flush=True)
    table(out/'historical.tsv','case n width arm optimum entry fee span fans extra cap seed first '
          'prepaid retry spent complete count support',records)
    table(out/'historical-fans.tsv','case arm draw scan seed price fan repeated fresh stop extra champion best',steps)


if __name__=='__main__':
    args=tuple(map(Path,sys.argv[1:]))
    cross(*args)
    revisit(*args)
