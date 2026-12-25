"""Reconcile the U35 transaction ledgers after each panel is sealed."""
from argparse import ArgumentParser
from collections import defaultdict, Counter
from pathlib import Path
from statistics import median
from campaign import table
from optimal import check
from u30_run import rows
from u31_check import ints
from u31_windows import Local
from u34_walk import eligible, CHARGES, SCALAR
from u35_check import records, graph, charges
from u35_inputs import GROUPS
from u35_queues import grade_queues, groups
from u35_walk import sequence, RECEIPTS, AMBIG
from u34_nine import BILL
from u34_project import EXTRA

METRICS="runs entry_hits cap_hits correct proven complete gap gains points joins prefix extra strict_fees excluded certified_only recoveries"
WORK=CHARGES+" "+SCALAR+" "+AMBIG+" "+EXTRA+" "+BILL
PANELS="panel arm "
TIMES="prefix_cpu search_cpu compile_cpu fill_cpu trace_cpu cpu support_cpu wall support_wall"
COMPARISONS="runs completions losses wins_score losses_score fewer more joins_baseline joins_trial"


def report(root,dest):
    data={name:[] for name in ("runs","costs","time")}
    checks=[]
    sums=defaultdict(Counter)
    scalar=defaultdict(Counter)
    clocks=defaultdict(list)
    pairs=defaultdict(Counter)
    completion=defaultdict(Counter)
    cases=[]
    for group in GROUPS:
        inputs=rows(root/group/"inputs.tsv")
        oracle=rows(root/group/"oracle.tsv")
        audit=rows(root/f"verified-{group}.tsv")
        check(len(inputs)==(36 if group=="random" else 24),"missing inputs")
        for i,(raw,truth,seal) in enumerate(zip(inputs,oracle,audit,strict=True)):
            r=Local(raw)
            best,count=ints(truth,"optimum count")
            check(seal["region"]==r.name==truth["region"] and seal["group"]==group and
                  ints(seal,"optimum count")== (best,count) and len(seal["digest"])==64,"verification")
            checks.append(tuple(seal.values()))
            arms=sequence(group,i)
            book={}
            complete=proven=0
            labels=groups(group,r)
            if group=="random" and r.size==12 and r.width==20:
                labels+=("ninth",)
            for arm in arms:
                z,c,t,dag,moves=records(root,group,r,arm)
                lines=graph(dag)
                charges(r,arm,z,c,t,lines,moves,best,count)
                for name,line in zip(data,(z,c,t),strict=True):
                    check(" ".join(line)==RECEIPTS[name],"schema")
                    data[name].append(tuple(line.values()))
                check(ints(z,"n width initial floor quota eligible")== (r.size,r.width,r.score,r.lower,r.quota,int(eligible(r))),
                      "boundary")
                entry,cap,score,done,proof,total,fee,extra=ints(z,"entry cap score complete proven spent prefix extra")
                complete+=done
                proven+=proof
                book[arm]=(z,c)
                empty=int(c["empty"])
                check((not empty or arm=="strict") and (arm=="strict" or not int(c["proof_fee"])) and
                      not (arm!="ambiguous" and any(ints(c,AMBIG))),"crossed charges")
                values=(1,entry==best,cap==best,score==best,proof,done,score-best,entry>cap,entry-cap,
                        total,fee,extra,int(c["proof_fee"]),empty,proof and not done,empty and done)
                for label in labels:
                    sums[label,arm].update(dict(zip(METRICS.split(),values,strict=True)))
                    scalar[label,arm].update(dict(zip(WORK.split(),ints(c,WORK),strict=True)))
                    clocks[label,arm].append(t)
                    for mark in (6,54,216):
                        completion[label,arm]["q"+str(mark)]+=int(done and total<=mark*r.quota)
                    for resource in ("cpu","wall"):
                        for ms in (100,500,2000):
                            completion[label,arm][resource+str(ms)]+=int(done and
                                int(t["support_"+resource])<=ms*1000000)
            check(ints(seal,"runs complete proven")== (len(arms),complete,proven) and
                  bool(int(seal["recovery"]))==(not complete),"unverified")
            check(len({ints(z,"entry prefix dictionary") for z,c in book.values()})==1,"prefix mismatch")
            groups_by_mode={}
            for arm,(z,c) in book.items():
                if arm in ("follow","restart","strict"):
                    continue
                key=z["depth"]
                exact=tuple(z.values())[3:],tuple(c.values())[3:]
                check(groups_by_mode.setdefault(key,exact)==exact,"same policy differs")
            for base,arm in (("plain","cover"),("cover","eight"),("eight","select"),
                             ("select","strict"),("select","follow"),("select","restart"),
                             ("follow","restart"),("plain","ambiguous")):
                if arm not in book:
                    continue
                before,after=(ints(book[k][0],"complete score spent") for k in (base,arm))
                a,b,c=before
                x,y,z=after
                values=(1,x>a,x<a,y<b,y>b,z<c,z>c,c,z)
                for label in labels:
                    pairs[label,base,arm].update(dict(zip(COMPARISONS.split(),values,strict=True)))
            cases.append((group,r.name,r.panel,r.size,r.width,seal["fresh"],best,count,
                          book["plain"][0]["entry"],*(book[k][0]["cap"] for k in ("follow","restart")),
                          *(book[k][0]["complete"] if k in book else "-" for k in
                            ("plain","cover","eight","select","strict","follow","restart","ambiguous"))))
    check(len(cases)==84 and len(data["runs"])==636,"campaign size")
    for name in data:
        table(dest/f"u35-{name}.tsv",RECEIPTS[name],data[name])
    table(dest/"u35-verification.tsv"," ".join(seal),checks)
    table(dest/"u35-cases.tsv","group region panel n width fresh optimum count entry continued restarted "
          "plain cover eight select strict follow restart ambiguous",cases)
    for name,stats,head,fields in (("summary",sums,PANELS,METRICS),("work",scalar,PANELS,WORK),
                                   ("paired",pairs,"panel baseline arm ",COMPARISONS)):
        table(dest/f"u35-{name}.tsv",head+fields,((*key,*(v[k] for k in fields.split())) for key,v in sorted(stats.items())))
    timing=[]
    for key,logs in sorted(clocks.items()):
        def series(k):
            return [int(z[k]) for z in logs]
        timing.append((*key,len(logs),*(sum(series(k)) for k in TIMES.split()),
                       *(int(median(series(k))) for k in ("support_cpu","support_wall")),
                       *(max(series(k)) for k in ("native_rss","python_rss"))))
    table(dest/"u35-total-time.tsv",PANELS+"runs "+TIMES+" median_cpu median_wall max_native_rss max_python_rss",timing)
    cuts="q6 q54 q216 cpu100 cpu500 cpu2000 wall100 wall500 wall2000"
    table(dest/"u35-deadline-time.tsv",PANELS+"runs "+cuts,
          ((*key,sums[key]["runs"],*(z[k] for k in cuts.split())) for key,z in sorted(completion.items())))
    build=list(map(int,(root/"catalogue.bill").read_text().split()))
    cold=list(map(int,(root/"catalogue.log").read_text().split()))
    check(build[1:3]==[86656570,(root/"prices.bin").stat().st_size] and len(cold)==2,"catalogue")
    table(dest/"u35-cold-time.tsv","patterns joins bytes cpu wall rss",[(*build[:3],*cold,int((root/"catalogue.rss").read_text()))])
    grade_queues(root,dest)
    print("verified",len(cases),"starts",len(data["runs"]),"transactions")


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    a=p.parse_args()
    report(a.root,a.dest)
