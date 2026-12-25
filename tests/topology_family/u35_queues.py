"""Grade the paid U35 queues against each blind control."""
from collections import Counter,defaultdict

from campaign import table
from optimal import check
from u30_oracle import decode
from u30_run import rows
from u31_check import collect, ints
from u31_windows import Local
from u35_inputs import GROUPS
from u35_steer import LIMITS, POLICIES
from u34_walk import eligible


def groups(group,r):
    if group=="random":
        return ("primary","eligible",group,"n"+str(r.size))
    start = "shuffled" if r.name.endswith("-shuffled") else "natural"
    return ("primary","live",group,start,group+"-"+start,
            "eligible" if eligible(r) else "ineligible")


def grade_queues(root,dest):
    baseline = {z["region"]:z for z in rows(root/"u35-projections.tsv")}
    trials = collect(root/"u35-prices.tsv",lambda t:(t["region"],t["arm"]))
    ends = {(z["region"],z["arm"],int(z["ceiling"])):z for z in rows(root/"u35-steering.tsv")}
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
    check(len(ends)==84*4*4 and len(baseline)==84,"steering coverage")
    table(dest/"u35-steer-summary.tsv","panel arm ceiling "+labels,
          ((*k,*(v[f] for f in labels.split())) for k,v in sorted(accum.items())))
