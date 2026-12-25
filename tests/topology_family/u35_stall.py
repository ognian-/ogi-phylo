"""Reduce the U34 paid walk stall, preserving its score gap and neutral component."""
from argparse import ArgumentParser
from pathlib import Path
from campaign import table
from optimal import check
from u29_region import encode, productions
from u30_oracle import decode
from u30_run import rows
from u30_suffix import expand
from u31_oracle import stream
from u31_shrink import local
from u31_spr import regrafts
from u32_center import orient
from u32_check import move_set
from u34_follow import follow
from u35_band import CASE, original
from u35_inputs import A34
from u35_reduce import label, sweep
from u35_walk import solve

FIELDS="n width initial entry prefix extra steps stall seed optimum count winner component exits gap held"


def features(tree):
    return ({m for m,x,y in productions(tree) if m!=tree[0]},set(productions(tree)))


def matches(x,y):
    return tuple(len(a&b) for a,b in zip(features(x),features(y)))


def explore(r,seed):
    score=r.price(seed)
    queue,seen,better,prices=[seed],{seed},set(),{}
    for t in queue:
        neighbors=regrafts(t)
        check(neighbors==move_set(t),"different SPR neighborhood")
        for y in sorted(neighbors):
            if y not in prices:
                prices[y]=r.price(y)
            if prices[y]==score and y not in seen:
                queue.append(y)
                seen.add(y)
            if prices[y]<score:
                better.add(y)
    return seen,better


def evaluate(run,r):
    offer,logs=follow(r,False,18)
    entry,fee,_,_,_,steps,_,extra,stall,name=offer
    seed=decode(name,r.all)
    check(stall==r.price(seed) and fee+extra<=216*r.quota,"unpaid seed")
    meta,_,dag,_=solve(run,r,8 if r.size>=10 else 2,stall,4096*r.quota)
    best,count=meta["price"],meta["count"]
    check(0<=best<=stall and count,"missing target")
    winner="-"
    tied=exits="-"
    if count==1:
        target,=(orient(t,r.all+1) for t in expand(dag,str(len(dag)),2*r.all+1))
        winner=encode(target)
        check(best==r.price(target),"missing optimal name")
        if stall-best==1:
            component,better=explore(r,seed)
            tied,exits=len(component),len(better)
    held=int(stall-best==1 and count==1 and tied>1 and exits==0)
    return (r.size,r.width,r.score,entry,fee,extra,steps,stall,name,best,count,winner,tied,exits,stall-best,held),logs


def run(data,dest):
    row=original(data)
    prev=next(z for z in rows(data/A34/"unified/u34-follow.tsv") if z["region"]==CASE and z["queue"]=="refund")
    def problem(tips,sites):
        r=local(row,tips,sites)
        r.name=CASE  # U34 ties depend on the name even after deleting a tip
        return r
    tips,sites=tuple(range(12)),tuple(range(20))
    stage,edits,paths,sets=[],[],[],[]
    status,logs=evaluate(dest,problem(tips,sites))
    check(tuple(map(str,status[3:9]))==tuple(prev[k] for k in ("entry","fee","extra","rounds","cap","tree")),
          "failed U34 reproduction")
    while True:
        r=problem(tips,sites)
        j=len(stage)
        check(status[-1],"lost failure")
        print(j,*status,flush=True)
        words=[format(v,"x").translate(str.maketrans("1248","ACGT")) for v in [r.above,*r.tips.values()]]
        stage.append((j,label(tips),label(sites),words[0],",".join(words[1:]),encode(r.start),*status))
        paths.extend((j,*z) for z in logs)
        target=decode(status[11],r.all)
        component,better=explore(r,decode(status[8],r.all))
        check(len(component)==status[12] and not better,"escapable plateau")
        for x in sorted(component):
            sets.append((j,encode(x),*matches(x,target)))
        for axis,k,x,y in sweep(tips,sites):
            if len(x)<3 or not y:
                continue
            trial,detail=evaluate(dest,problem(x,y))
            edits.append((j,axis,k+1,*trial))
            print("trial",j,axis,k+1,trial[7],trial[9],trial[10],trial[-1],flush=True)
            if trial[-1]:
                status,logs=trial,detail
                tips,sites=x,y
                break
        else:
            break
    table(dest/"u35-stall.tsv","step tips sites ua words start "+FIELDS,stage)
    table(dest/"u35-stall-edits.tsv","step axis index "+FIELDS,edits)
    table(dest/"u35-stall-component.tsv","step name clades rules",sets)
    table(dest/"u35-stall-path.tsv","step scan seed cost priority neighbors fresh extra best name",paths)
    message=" ".join(format(v,"x") for v in [r.above,*r.tips.values()])
    truth,=stream(dest/"centroid",[f"final {r.size} {r.width} {status[9]} {message}\n"])
    check(truth[:2]==status[9:11],"final independent stall check")
    table(dest/"u35-stall-oracle.tsv","price winners candidates kept tested",[truth])


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("data",type=Path)
    p.add_argument("dest",type=Path)
    a=p.parse_args()
    run(a.data,a.dest)
