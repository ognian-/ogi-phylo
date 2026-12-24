"""Reconcile work-limited and clock-limited outcomes and keep paired starts intact."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from statistics import median

from campaign import table
from optimal import check
from u30_run import rows, STATUS
from u30_suffix import expand
from u31_check import collect, digest, ints
from u31_report import CAPS
from u31_windows import Local
from u32_center import BILL, orient
from u32_challenge import inputs as challenge
from u32_check import group_by, run_check
from u32_inputs import PANELS
from u32_walk import ARMS

SIDE = "group region panel n arm"
MATCH = [("PR","P"),("PBGP","P"),("PBGPR","PR"),("BOTH","PBGPR"),("BOTH","PR"),("CENTER","PR")]


def region(z):
    return z["region"]


def center_answer(r, entry, graph, best, count):
    if entry["status"]!="complete":
        check(not graph and entry["roots"]=="-" and entry["sha256"]=="-","published partial answer")
        return None
    lines = [(*ints(z,"node mask count"),z["edges"]) for z in graph]
    vals = expand(lines,entry["roots"],r.all*2+1)
    names = {orient(t,r.all+1) for t in vals}
    check(len(names)==len(vals)==count and all(r.price(t)==best for t in names) and
          ints(entry,"score trees")== (best,count) and entry["sha256"]==digest(names),
          "incorrect challenge answer")
    return names


def check_challenge(folder, dest):
    raw = rows(folder/"inputs.tsv")
    check([tuple(z.values()) for z in raw]==[tuple(map(str,x)) for x in challenge()],"challenge drift")
    history,times,steps,graph = [collect(folder/(k+".tsv"),group_by) for k in ("ledger","clocks","scans","dag")]
    main,center = rows(folder/"runs.tsv"),rows(folder/"center.tsv")
    cnodes = collect(folder/"center-dag.tsv",region)
    rescue = {region(z):z for z in rows(folder/"larger/center.tsv")}
    extra = collect(folder/"larger/center-dag.tsv",region)
    answers = []
    check(set(rescue)=={region(z) for z in center if z["status"]=="refused"},"changed accuracy list")
    for record,p,q,truth in zip(raw,main,center,rows(folder/"oracle.tsv"),strict=True):
        r = Local(record)
        name = r.name
        best,count = ints(truth,"optimum count")
        key = name,"PR"
        check(name==region(p)==region(q)==region(truth) and key==group_by(p) and
              0<count<=int(truth["tested"])<=int(record["total"])==int(truth["total"]) and
              r.lower<=best<=int(truth["cap"])<=r.score,"challenge scope")
        baseline = run_check(r,"PR",p,history[key],times[key],steps[key],graph[key],best,count)
        fee,cap = ints(history[key][-2],"work score")
        for z,limit in ((q,216), (rescue.get(name),4096)):
            if z is None:
                continue
            check(ints(z,"prefix cap ceiling")== (fee,cap,limit*r.quota) and
                  fee+sum(ints(z,BILL))==int(z["total"])<=limit*r.quota,"challenge budget")
        answer = center_answer(r,q,cnodes[name],best,count)
        if answer is None:
            answer = center_answer(r,rescue[name],extra[name],best,count)
        check(answer and (baseline is None or baseline==answer),"challenge languages disagree")
        answers.append((name,r.size,best,count,cap,p["status"],p["total"],q["status"],q["total"],
                        rescue.get(name,{}).get("total","-"),digest(answer)))
    table(dest/"u32-challenge.tsv","region n optimum count incumbent direction old_work center new_work recovery sha256",
          answers)


def summary(root,dest):
    attempts,clocks = [],[]
    cases,paired = defaultdict(list),defaultdict(list)
    for group in (*PANELS,"challenge"):
        folder = root/group
        records = {group_by(z):z for z in rows(folder/"runs.tsv")}
        stages,measure = [collect(folder/(k+".tsv"),group_by) for k in ("ledger","clocks")]
        centers,ctimes = [{region(z):z for z in rows(folder/(k+".tsv"))} for k in ("center","center-time")]
        for x,truth in zip(rows(folder/"inputs.tsv"),rows(folder/"oracle.tsv"),strict=True):
            name,n,quota = x["region"],int(x["n"]),int(x["quota"])
            label = x["panel"] if group!="regression" else ("sentinel" if name=="reversal" else "regression")
            best,count = ints(truth,"optimum count")
            arms = ("PR",) if group=="challenge" else ARMS
            all_arms = {}
            for arm in (*arms,"CENTER"):
                key = (name,"PR" if arm=="CENTER" else arm)
                line = records[key]
                values = [(int(z["work"]),*ints(t,"cpu_ns wall_ns"),z["step"],*ints(z,STATUS))
                          for z,t in zip(stages[key],measure[key],strict=True)]
                prefix,cpu,wall,_,price,lb,strict,upper,known = values[-2]
                if arm=="CENTER":
                    z = centers[name]
                    extra = ints(ctimes[name],"cpu_ns wall_ns")
                    check((prefix,price)==ints(z,"prefix cap") and z["bounded"]==line["status"] and
                          int(z["total"])==prefix+sum(ints(z,BILL))<=216*quota,"unmatched suffix")
                    done = z["status"]=="complete"
                    status = (best,best,0,count,count) if done else (price,lb,strict,upper,known)
                    values[-1] = (int(z["total"]),cpu+extra[0],wall+extra[1],z["status"],*status)
                work,process,elapsed,stage,score,lo,_,up,seen = values[-1]
                closed = stage=="complete"
                check(work<=216*quota and (not closed or (lo==score==best and seen==count==up)),
                      "incomplete charge")
                head = group,name,label,n,arm
                attempts.append((*head,best,count,prefix,price,lb,known,stage,work,score,lo,seen,up,
                                 *ints(line,"physical partitions restricted verify_prefix scans repeats priced extra")))
                clocks.append((*head,process,elapsed))
                all_arms[arm] = price,known,closed,work
                for axis,limits in CAPS.items():
                    pos = {"work":0,"cpu_ns":1,"wall_ns":2}[axis]
                    for cap in limits:
                        cutoff = cap*(quota if not pos else 10**6)
                        tag,last,low,cnt,num = "initial",int(x["score"]),int(x["lower"]),int(x["total"]),1
                        for item in values:
                            if item[pos]>cutoff:
                                break
                            tag,last,low,_,cnt,num = item[3:]
                        check(low<=best<=last and count<=cnt and (last>best or num<=count),"bad snapshot")
                        # Capture only known ties at the actual optimum.
                        for panel in [label]+(["all"] if group in PANELS[:3] else []):
                            cases[panel,arm,axis,cap].append((last==best,low==last,
                              last==low and num==cnt,tag=="complete",tag=="refused",num if last==best else 0,
                              count,work,work if not closed else 0,price==best,known if price==best else 0))
            for arm,base in MATCH:
                if base not in all_arms or arm not in all_arms:
                    continue
                a,t,done,work = all_arms[arm]
                b,s,previous,cost = all_arms[base]
                common = done and previous
                for panel in [label]+(["all"] if group in PANELS[:3] else []):
                    paired[panel,arm,base].append((a<b,a>b,a==b and t>s,a==b and t<s,
                          done and not previous,previous and not done,common,
                          common and work<cost,common and work>cost,work,cost,
                          work if common else 0,cost if common else 0))

    def totals(items):
        return [sum(col) for col in zip(*items,strict=True)]
    table(dest/"u32-results.tsv",SIDE+" optimum count prefix before floor prefix_known status work score lower "
          "known upper physical proof grammar verify scans reused fresh extra",attempts)
    table(dest/"u32-time.tsv",SIDE+" cpu_ns wall_ns",clocks)
    fields = "cases minimum proof count grammar stopped ties available"
    table(dest/"u32-limits.tsv","panel arm cap "+fields+" full_work refusal_work prefix_min prefix_ties median_work",
          [(p,a,c,len(v),*totals(v),median(z[7] for z in v))
           for (p,a,k,c),v in cases.items() if k=="work"])
    table(dest/"u32-deadlines.tsv","panel arm axis ms "+fields,
          [(*key,len(v),*totals(v)[:7]) for key,v in cases.items() if key[2]!="work"])
    table(dest/"u32-paired.tsv","panel arm control pairs better worse more fewer gained lost both "
          "cheaper dearer total previous matched reference", [(*k,len(v),*totals(v)) for k,v in paired.items()])


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    args = p.parse_args()
    check_challenge(args.root/"challenge",args.dest)
    summary(args.root,args.dest)
