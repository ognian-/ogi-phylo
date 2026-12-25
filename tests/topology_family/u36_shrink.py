"""Delete while preserving a real paid endpoint and the whole neutral barrier."""
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u29_region import encode
from u30_oracle import decode
from u30_run import rows
from u30_suffix import expand
from u31_oracle import stream
from u31_shrink import local
from u32_center import orient
from u34_follow import follow
from u35_band import CASE, original
from u35_inputs import A34
from u35_reduce import reduced, sweep
from u35_stall import explore
from u36_walk import solve

HEAD = 'n width entry prefix steps extra score seed optimal winners component improving held'
REF = Path(__file__).resolve().parents[2]/'publication/A35-B35'


def base(row,tips,sites):
    r=local(row,tips,sites)
    r.name=CASE
    return r


def measure(build,r,horizon):
    result,log=follow(r,False,horizon)
    entry,fee,_,_,_,steps,_,extra,score,seed=result
    check(r.price(decode(seed,r.all))==score and fee+extra<=216*r.quota,'unpaid endpoint')
    v,bill,data=solve(build,r,'filter/solver',8 if r.size>=10 else 1,score,4096*r.quota)
    check(data and v['count'] and v['price']<=score,'incomplete deletion oracle')
    component=better='-'
    if v['count']==1 and score-v['price']==1:
        tree,=(orient(t,r.all+1) for t in expand(data,str(len(data)),2*r.all+1))
        check(r.price(tree)==v['price'],'wrong unique price')
        reach,exits=explore(r,decode(seed,r.all))
        component,better=len(reach),len(exits)
    keep=int(better==0 and component>1)
    return (r.size,r.width,entry,fee,steps,extra,score,seed,v['price'],v['count'],component,better,keep),log


def run(build,data,folder,horizon):
    row=original(data)
    if horizon==18:
        past=rows(REF/'u35-stall.tsv')[-1]
        tips,sites=(tuple(int(q)-1 for q in past[k].split(',')) for k in ('tips','sites'))
    else:
        check(horizon==54,'unknown horizon')
        tips,sites=tuple(range(12)),tuple(range(20))
        past=next(z for z in rows(data/A34/'unified/u34-long.tsv') if z['region']==CASE and z['queue']=='refund')
    steps,edits,paths=[],[],[]
    info,log=measure(build,base(row,tips,sites),horizon)
    check(info[7]==past['seed' if horizon==18 else 'tree'] and info[-1],'old endpoint')
    while True:
        r=base(row,tips,sites)
        j=len(steps)
        steps.append(reduced(CASE,j,tips,sites,r,info))
        paths.extend((j,*v) for v in log)
        print(horizon,j,*info,flush=True)
        for axis,k,x,y in sweep(tips,sites):
            if len(x)<3 or not y:
                continue
            trial,detail=measure(build,base(row,x,y),horizon)
            edits.append((j,axis,k+1,*trial))
            print('trial',j,axis,k+1,trial[6],trial[8],trial[9],trial[-1],flush=True)
            if trial[-1]:
                tips,sites=x,y
                info,log=trial,detail
                break
        else:
            break
    check(sum(v[0]==j for v in edits)==r.size+r.width and (horizon!=18 or j==0),'deletion audit')
    message=' '.join(format(v,'x') for v in [r.above,*r.tips.values()])
    truth,=stream(build/'centroid',[f'final {r.size} {r.width} {info[8]} {message}\n'])
    check(truth[:2]==info[8:10],'independent mismatch')
    tag=f'reduction-{horizon}'
    table(folder/(tag+'.tsv'),'region step tips sites ua words start '+HEAD,steps)
    table(folder/(tag+'-edits.tsv'),'step axis index '+HEAD,edits)
    table(folder/(tag+'-path.tsv'),'step scan seed cost priority neighbors fresh extra best name',paths)
    table(folder/(tag+'-oracle.tsv'),'optimum count candidates kept tested',[truth])


if __name__=='__main__':
    run(*map(Path,sys.argv[1:4]),int(sys.argv[4]))
