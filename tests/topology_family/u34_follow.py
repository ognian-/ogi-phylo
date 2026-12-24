"""Post-selection use of physical prices and projected support beyond strict descent.

Compare two paid best-first searches from the same three-round PR
history. Both retain the best tree. Ties use a deterministic draw,
optionally preceded by a paid projected rule score. Only complete SPR
neighborhoods can commit to the next seed. No oracle input to either.
"""
from argparse import ArgumentParser
from hashlib import sha256
from heapq import heappop, heappush
import os
from pathlib import Path
import subprocess
from time import process_time_ns, perf_counter_ns

from campaign import table
from optimal import check
from u29_region import encode, productions
from u30_oracle import decode
from u30_run import rows
from u30_suffix import trace, expand
from u31_check import ints, digest
from u31_spr import regrafts
from u32_blocks import Screened
from u32_center import orient
from u32_support import support, signature
from u34_cached import sources
from u34_steer import focus
from u34_walk import attempt, NATIVE, TRIPLES, CHARGES, SCALAR, CLOCKS
from u34_project import EXTRA
from u34_nine import BILL

ID = "group region queue"


def follow(r,guided,limit=18):
    price,fee,champion,first,scans = attempt(r,"PR-cover",None)
    expanded = {decode(z[4],r.all) for z in scans}
    start = price[champion]
    tree = champion
    visits = joins = reads = 0
    if guided:
        p,restrict,mask = focus(r,first)
        engine = Screened(p,p.score,216*p.quota)
        root, = engine.solve_center()
        lines,heads = trace([root])
        joins = p.size+engine.meter.total()
        _,rules = support(lines,heads,64)
        visits = len(lines)+sum(z[3].count("/") for z in lines)+6
    heap = []
    def push(t):
        nonlocal reads
        if t in expanded:
            return
        rank = 0
        if guided:
            rank = sum(rules[a,b] for _,a,b in productions(restrict(t)))
            reads += 5
        draw = sha256(("U34/follow/"+r.name+"/"+encode(t)).encode()).digest()
        heappush(heap,(price[t],-rank,draw,t))
    for t in price:
        push(t)
    extra = joins
    logs = []
    while heap:
        value,negative,_,seed = heappop(heap)
        candidates = regrafts(seed)
        fresh = candidates-price.keys()
        if extra+r.size*len(fresh)>limit*r.quota:
            break
        for t in sorted(fresh):
            price[t] = r.price(t)
            if (price[t],t)<(price[tree],tree):
                tree = t
            push(t)
        extra += len(fresh)*r.size
        logs.append((len(logs)+1,encode(seed),value,-negative,len(candidates),len(fresh),
                     extra,price[tree],encode(tree)))
    check(extra<=limit*r.quota and extra==joins+r.size*sum(z[5] for z in logs),"follow fee")
    return (start,fee,joins,visits,reads,len(logs),len(price),extra,price[tree],encode(tree)),logs


def solve(root,r,fee,cap,depth):
    msg = " ".join(map(str,(r.size,r.width,2,cap,216*r.quota-fee)))
    cols = " ".join(format(p,"x") for p in (*r.tips.values(),r.above))
    p = subprocess.run([root/"extended",TRIPLES],input=msg+" "+cols+"\n",
                       capture_output=True,encoding="ascii",
                       env={**os.environ,"U34_ROWS":str(depth),"U34_CATALOG":str(root/"prices.bin")})
    check(not p.returncode,p.stderr)
    header,*body = p.stdout.splitlines()
    meta = dict(zip(NATIVE.split(),map(int,header.split()),strict=True))
    work = p.stderr.splitlines()
    extra = dict(zip(EXTRA.split(),map(int,work[0].split()),strict=True))
    ninth = dict(zip(BILL.split(),map(int,work[1].split()) if depth==9 else [0]*6,strict=True))
    lines = []
    for line in body:
        j,m,n,edges = line.split()
        lines.append((int(j),int(m),int(n),edges))
    names = stamp = "-"
    if lines:
        family = {orient(t,r.all+1) for t in expand(lines,str(len(lines)),2*r.all+1)}
        check(len(family)==meta["count"] and all(r.price(t)==meta["price"] for t in family),"wrong chart")
        names = digest(family)
        stamp = signature(*support(lines,str(len(lines)),r.all+1))
    fields = CHARGES+" "+SCALAR
    total = fee+sum(meta[k] for k in CHARGES.split())
    check(total<=216*r.quota and bool(lines)==bool(meta["count"]),"chart ceiling")
    return ((depth,total,int(bool(lines)),meta["price"],meta["count"],names,stamp,
             *(meta[k] for k in fields.split()),*extra.values(),*ninth.values()),
            tuple(meta[k] for k in CLOCKS.split()))


def run(root):
    outputs,history,times = [],[],[]
    selected = {(z["group"],z["region"]) for z in rows(root/"u34-cached.tsv")
                if z["prefix"]=="PR" and z["screen"]=="cover" and z["fits"]=="0"
                and not z["region"].endswith("-minimal")}
    for group,r,prefix,paid,entry,_ in sources(root):
        if prefix!="PR" or (group,r.name) not in selected:
            continue
        selected.remove((group,r.name))
        for guided in (False,True):
            key = group,r.name,"rule" if guided else "refund"
            cpu,wall = process_time_ns(),perf_counter_ns()
            trigger,logs = follow(r,guided)
            clocks = process_time_ns()-cpu,perf_counter_ns()-wall
            check(trigger[:2]==(entry,paid),"different starting price")
            history.extend((*key,*z) for z in logs)
            # Independent alternatives. Each gets the same paid prefix,
            # with no access to the result of the other depth.
            for depth in (8,9):
                answer,elapsed = solve(root,r,paid+trigger[7],trigger[8],depth)
                outputs.append((*key,r.size,216*r.quota,*trigger,*answer))
                times.append((*key,depth,*clocks,*elapsed))
                print(*key,entry,trigger[8],*answer[:5],flush=True)
    check(not selected and len(outputs)==23*4,"follow population")
    table(root/"u34-follow.tsv",ID+" n ceiling entry fee projection visits priority_reads rounds known extra cap tree "+
          "depth spent fits price count names support "+CHARGES+" "+SCALAR+" "+EXTRA+" "+BILL,outputs)
    table(root/"u34-follow-time.tsv",ID+" depth prefix_cpu prefix_wall "+CLOCKS,times)
    table(root/"u34-paths.tsv",ID+" round seed price priority fan fresh extra cap tree",history)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    run(p.parse_args().root)
