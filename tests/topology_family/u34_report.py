"""Grade completed U34 transactions at vector and time cutoffs."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from pathlib import Path

from campaign import table
from optimal import check
from u30_oracle import decode
from u30_run import rows
from u31_check import collect, ints
from u31_windows import Local
from u34_check import RESULT
from u34_inputs import GROUPS
from u34_steer import LIMITS, POLICIES
from u34_walk import eligible, SCALAR, CLOCKS, CHARGES
from u34_retry import HEAD as RETRY

KEY = "group region arm"
METRICS = "runs correct proven complete support gap gain"


def groups(group,r):
    if group=="regression":
        return (group,)
    if group=="random":
        return ("primary","eligible",group,"n"+str(r.size))
    start = "shuffled" if r.name.endswith("-shuffled") else "natural"
    return ("primary","live",group,start,group+"-"+start,
            "eligible" if eligible(r) else "ineligible")


def snapshots(root,dest):
    stages,times,verified = [],[],[]
    accum = defaultdict(Counter)
    routes = Counter()
    native,scalar = [],[]
    for group in GROUPS:
        folder = root/group
        for raw,z in zip(rows(folder/"inputs.tsv"),rows(root/("verified-"+group+".tsv")),strict=True):
            r = Local(raw)
            best = int(z["optimum"])
            verified.append(tuple(z.values()))
            check(z["region"]==r.name,"label")
            src = folder/r.name
            runs = {v["arm"]:v for v in rows(src/"runs.tsv")}
            hist = collect(src/"ledger.tsv",lambda a:a["arm"])
            clock = collect(src/"clocks.tsv",lambda a:a["arm"])
            measurements = {v["arm"]:v for v in rows(src/"native.tsv")}
            for arm,a in runs.items():
                m = measurements[arm]
                method = m["route"]
                if arm=="SELECT":
                    routes[group,method] += 1
                keys = group,r.name,arm,method
                seq = hist[arm]
                fees = clock[arm]
                native.append((*keys,*ints(m,CLOCKS)))
                scalar.append((*keys,int(eligible(r)),*ints(m,SCALAR),*ints(m,CHARGES)))
                closed = int(a["status"]=="complete")
                check(len(fees)==len(seq)+closed,"clock length")
                # The input witness and initial independent bound are
                # available before the first charged transaction.
                prices = [r.score]+[int(x["score"]) for x in seq]
                lower = [r.lower]+[int(x["lower"]) for x in seq]
                work = [0]+[int(x["work"]) for x in seq]
                first = next((i for i,x in enumerate(prices) if x==best),None)
                proof = next((i for i,(x,y) in enumerate(zip(prices,lower,strict=True)) if x==y),None)
                def idx(a,i):
                    return a[i] if i is not None else "-"
                stages.append((*keys,r.size,r.width,r.quota,r.lower,r.score,best,prices[1],prices[-2],
                               work[-2],prices[-1],lower[-1],idx(work,first),idx(work,proof),closed,
                               a["total"],a["visits"],a["nodes"],a["rules"],a["clades"],a["whole"]))
                for field,cutoffs in (("work",(6,18,54,216)),("cpu_ns",(100,500,2000,10000)),
                                      ("wall_ns",(100,500,2000,10000))):
                    if field=="work":
                        charges = work
                        scale = r.quota
                    else:
                        charges = [0]+[int(x[field]) for x in fees]
                        scale = 1_000_000
                        times.append((*keys,field,charges[len(seq)-1],idx(charges,first),idx(charges,proof),
                                      charges[len(seq)],charges[-1] if closed else "-"))
                    for limit in cutoffs:
                        committed = max(i for i,x in enumerate(charges) if x<=limit*scale)
                        j = min(len(seq),committed)
                        has = closed and j==len(seq)
                        # Work snapshots test vector joins only. Publish the
                        # separate scalar charge for obtaining support too.
                        marginals = has and (field=="work" or committed>len(seq))
                        vals = (1,int(prices[j]==best),int(prices[j]==lower[j]),int(has),int(marginals),
                                prices[j]-best,r.score-prices[j])
                        for tag in groups(group,r):
                            k = tag,arm,field,limit
                            accum[k].update(dict(zip(METRICS.split(),vals,strict=True)))
                            if marginals:
                                accum[k]["visits"] += int(a["visits"])
    table(dest/"u34-native-time.tsv",KEY+" route "+CLOCKS,native)
    table(dest/"u34-scalar.tsv",KEY+" route eligible "+SCALAR+" "+CHARGES,scalar)
    table(dest/"u34-retry.tsv",RETRY,(tuple(z.values()) for g in GROUPS for z in rows(root/f"retry-{g}.tsv")))
    table(dest/"u34-verification.tsv",RESULT,verified)
    table(dest/"u34-cases.tsv",KEY+(" route n width quota bound initial optimum P prefix prefix_work score lower "+
          "first proof complete spent visits nodes rules clades whole"),stages)
    table(dest/"u34-time.tsv",KEY+" route clock prefix first proof end support",times)
    for work,name in ((True,"limits"),(False,"deadlines")):
        table(dest/("u34-"+name+".tsv"),"panel arm axis limit "+METRICS+" visits",
              ((*k,*(v[f] for f in METRICS.split()),v["visits"]) for k,v in sorted(accum.items())
               if (k[2]=="work")==work))
    check(sum(routes.values())==95,"route coverage")


def grade_queues(root,dest):
    baseline = {z["region"]:z for z in rows(root/"u34-projections.tsv")}
    trials = collect(root/"u34-prices.tsv",lambda t:(t["region"],t["arm"]))
    ends = {(z["region"],z["arm"],int(z["ceiling"])):z for z in rows(root/"u34-steering.tsv")}
    accum = defaultdict(Counter)
    labels = "runs eligible trials joins gains amount hits ties new_ties gap beats_blind loses_blind beats_refund loses_refund"
    for group in GROUPS:
        f = root/group
        for raw,truth in zip(rows(f/"inputs.tsv"),rows(f/"oracle.tsv"),strict=True):
            r = Local(raw)
            best = int(truth["optimum"])
            z = baseline[r.name]
            start = int(z["P"])
            charge = int(z["setup"])+int(z["solve"])
            paid = {}
            check(r.price(decode(z["seed"],r.all))==start>=best,"invalid P")
            for method in POLICIES:
                prefix = trials[r.name,method]
                names = set()
                for j,u in enumerate(prefix):
                    t = u["topology"]
                    if t not in paid:
                        paid[t] = r.price(decode(t,r.all))
                    check(t not in names and paid[t]==int(u["price"])>=best and
                          int(u["ordinal"])==j+1,"duplicate or wrong price")
                    if j and method in ("clade","rule"):
                        check(int(prefix[j-1][method])>=int(u[method]),"priority")
                    names.add(t)
                for k in LIMITS:
                    refund = charge if method=="refund" else 0
                    end = ends[r.name,method,k]
                    take = min(k+refund//r.size,int(z["candidates"]))
                    costs = [int(x["price"]) for x in prefix[:take]]
                    score = min([start,*costs])
                    gain = start-score
                    ties = costs.count(score)
                    work = charge-refund+r.size*take
                    check(len(costs)==take and ints(end,"score gain trials ties work")==
                          (score,gain,take,ties,work) and r.price(decode(end["witness"],r.all))==score,
                          "steering entry")
                    blind = int(ends[r.name,"blind",k]["score"])
                    control = int(ends[r.name,"refund",k]["score"])
                    values = (1,int(start>best),take,work,int(gain>0),gain,int(score==best),ties,
                              int(ties>0 and score==start),score-best,int(score<blind),int(score>blind),
                              int(score<control),int(score>control))
                    for panel in groups(group,r):
                        accum[panel,method,k].update(dict(zip(labels.split(),values,strict=True)))
                check(len(prefix)==take,"unaccounted extra trials")
            check([z["topology"] for z in trials[r.name,"blind"]]==
                  [z["topology"] for z in trials[r.name,"refund"]][:len(trials[r.name,"blind"])],"blind refund")
    check(len(ends)==95*4*4 and len(baseline)==95,"steering coverage")
    table(dest/"u34-steer-summary.tsv","panel arm ceiling "+labels,
          ((*k,*(v[f] for f in labels.split())) for k,v in sorted(accum.items())))


def shrink(root,dest):
    terminal = {z["region"]:z for z in rows(root/"u34-survivors.tsv")}
    check(len(terminal)==8,"terminal coverage")
    for book in ("shrink","edits"):
        all_rows = []
        for raw in rows(root/"regression/inputs.tsv"):
            name = raw["region"]
            if not (name.startswith("test-") or name=="hold-11-20-2"):
                continue
            part = rows(root/(name+"-"+book+".tsv"))
            stages = rows(root/(name+"-shrink.tsv"))
            check(ints(stages[-1],"optimum count")==ints(terminal[name],"optimum count"),"bad survivor")
            if book=="edits":
                for j,z in enumerate(stages):
                    trials = [v for v in part if int(v["step"])==j]
                    sites = list(reversed(z["sites"].split(",")))
                    tips = list(reversed(z["tips"].split(",")))
                    expected = [("site",i) for i in sites]+[("tip",i) for i in tips]
                    check([(x["axis"],x["index"]) for x in trials]==expected[:len(trials)]
                          and not any(int(x["refuses"]) for x in trials[:-1]),"deletion order")
                    if j+1==len(stages):
                        check(len(trials)==len(expected) and trials[-1]["refuses"]=="0","not deletion minimal")
                    else:
                        check(trials[-1]["refuses"]=="1" and all(trials[-1][k]==stages[j+1][k]
                              for k in "n width initial price prefix inside front probes total".split()),"lost refusal")
            all_rows.extend(tuple(q.values()) for q in part)
        table(dest/("u34-"+book+".tsv")," ".join(part[0]),all_rows)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("dest",type=Path)
    p.add_argument("--queues",action="store_true")
    a = p.parse_args()
    grade_queues(a.folder,a.dest)
    if not a.queues:
        snapshots(a.folder,a.dest)
        shrink(a.folder,a.dest)
