"""Last retrospective control. Spend the same 18Q on independent insertion starts."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from time import process_time_ns, perf_counter_ns

from campaign import table
from optimal import check
from u29_region import encode
from u30_run import rows
from u31_spr import regrafts
from u31_windows import shuffle
from u32_check import move_set
from u34_cached import sources
from u34_follow import follow, solve
from u34_walk import attempt, CHARGES, SCALAR, CLOCKS
from u34_project import EXTRA
from u34_nine import BILL


def walk(r,propose):
    paid,fee,champion,_,_ = attempt(r,"PR-cover",None)
    entry,initial = paid[champion],len(paid)
    logs = []
    limit = 18*r.quota
    j = work = 0
    while work+r.size<=limit:
        first = shuffle(r.size,f"U34/restart/{r.name}/{j}")
        # A fresh start itself is a physical price. Only an already
        # paid name within this exact walk may be reused.
        if first not in paid:
            paid[first] = r.price(first)
            work += r.size
        t = first
        fan = repeated = scans = 0
        while True:
            if (paid[t],t)<(paid[champion],champion):
                champion = t
            neighbors = propose(t)
            fresh = neighbors-paid.keys()
            debit = len(fresh)*r.size
            if work+debit>limit:
                stop = True
                break
            work += debit
            scans += 1
            fan += len(neighbors)
            repeated += len(neighbors)-len(fresh)
            for x in fresh:
                paid[x] = r.price(x)
            value,y = min((paid[x],x) for x in neighbors)
            if value>=paid[t]:
                stop = False
                break
            t = y
        logs.append((j,encode(first),paid[first],scans,fan,repeated,encode(t),paid[t],work,
                     paid[champion],encode(champion),int(stop)))
        j += 1
        if stop:
            break
    check(work==(len(paid)-initial)*r.size<=limit and paid[champion]==min(paid.values()),"restart fee")
    return (entry,fee,j,len(paid),work,paid[champion],encode(champion)),logs


def run(root,verify):
    report,paths,times,control = [],[],[],[]
    for group,r,prefix,paid,entry,_ in sources(root):
        if prefix!="PR" or (group=="regression" and (r.name.endswith("-minimal") or r.name=="hold-11-20-0")):
            continue
        key = group,r.name
        cpu,wall = process_time_ns(),perf_counter_ns()
        trigger,logs = walk(r,move_set if verify else regrafts)
        clocks = process_time_ns()-cpu,perf_counter_ns()-wall
        check(trigger[:2]==(entry,paid),"PR prefix drift")
        paths.extend((*key,*z) for z in logs)
        if verify:
            continue
        # Post-selection rule fixed across the panel. Reserve the
        # ninth terminal for the largest n=12, width=20 stratum.
        depth = 9 if r.size==12 and r.width==20 else 8
        answer,elapsed = solve(root,r,paid+trigger[4],trigger[5],depth)
        report.append((*key,r.size,216*r.quota,*trigger,*answer))
        times.append((*key,*clocks,*elapsed))
        print(*key,entry,trigger[5],*answer[:5],flush=True)
        if r.name=="new-12-20-1":
            for guided in (False,True):
                (start,charge,projection,visits,reads,rounds,known,extra,cap,tree),_ = follow(r,guided,54)
                control.append((r.name,"rule" if guided else "refund",start,charge,projection,visits,reads,
                                rounds,known,extra,cap,tree))
    if verify:
        check([tuple(map(str,x)) for x in paths]==[tuple(x.values()) for x in rows(root/"u34-draws.tsv")],
              "restart replay")
        return
    check(len(report)==52 and len(control)==2,"restart coverage")
    table(root/"u34-restart.tsv","group region n ceiling entry fee draws known extra cap tree "+
          "depth spent fits price count names support "+CHARGES+" "+SCALAR+" "+EXTRA+" "+BILL,report)
    table(root/"u34-restart-time.tsv","group region prefix_cpu prefix_wall "+CLOCKS,times)
    table(root/"u34-draws.tsv","group region ordinal start price scans fan repeats final value extra cap tree stop",paths)
    table(root/"u34-long.tsv","region queue entry fee projection visits priority_reads rounds known extra cap tree",control)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("--verify",action="store_true")
    a = p.parse_args()
    run(a.root,a.verify)
