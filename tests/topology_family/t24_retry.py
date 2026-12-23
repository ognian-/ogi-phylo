"""Descriptive stop-panel retry costs under resets to the identical terminal chart.

The single-draw interventions are real. Reordering those paid observations
requires discarding every failed proposal, including its neutral new rights.
"""
from argparse import ArgumentParser
from collections import Counter
from itertools import permutations
from pathlib import Path

from a15_founder import check,table
from a15_founder_native import read
from t24_acquire import CASES
from t24_report import RESTART
from t24_transfer import HELD,ARMS


def retry(folder,case,panels,rows,transfer):
    choices={r["method"]:r for r in read(folder/"fork-stop.tsv")}
    samples=read(folder/"draw-stop.tsv")
    donations={r["arm"]:r for r in read(folder/"forks.tsv")if r["stage"]=="stop"
               and r["offset"]=="1"}
    constant=choices["canonical"]
    p=int(constant["price"])
    k=len(samples)
    data=[donations["draw"+str(j)]for j in range(k)]
    available=sum(int(d["price"])<p for d in data)
    panels.append([case,p,k,len({d["donor"]for d in data}),available,
        sum(d["donor"]!=donations["canonical"]["donor"]for d in data),
        min([p]+[int(d["price"])for d in data])])
    if not samples:
        return
    def outcome(order,method,cap):
        price=p
        tried=0
        # The frozen order pays incremental sampling. Examining all
        # distances or contacts entails its whole selector charge.
        fee=int(choices["far"if method in ARMS else method]["screen"])
        paid=0
        work=[0,0,0]
        for j in order:
            d=data[j]
            charge=int(samples[j]["sampled"])if method=="uniform"else fee
            nextwork=[work[0]+int(d["tbr"]),work[1]+int(d["profile"]),
                      work[2]+int(d["grammar"])+charge-paid]
            if any(x>bound for x,bound in zip(nextwork,cap,strict=True)):
                break
            work=nextwork
            paid=charge
            tried+=1
            if int(d["price"])<p:
                price=int(d["price"])
                break
        return [tried,int(price<p),p-price,*work]
    keys=("gain","strict","neutral","distance")
    pool=list(range(k))
    far=sorted(pool,key=lambda i:-int(samples[i]["distance"]))
    exposed=sorted(pool,key=lambda i:tuple(-int(samples[i][a])for a in keys))
    orders={"uniform":pool,"far":far,"expose":exposed}
    for m,order in orders.items():
        check(samples[order[0]]["key"]==choices[m]["source"],"changed first choice")
    group=int(case.split("-")[1])
    if group in HELD:
        scores=read(folder.parent/f"transfer-{group}.tsv")
        for r,v in zip(samples,scores,strict=True):
            check(r["key"]==v["key"],"transfer reassignment")
        for m in ARMS:
            orders[m]=sorted(pool,key=lambda i:-int(scores[i][m]))
        for i,v in enumerate(scores):
            r=data[i]
            transfer.append([case,i,v["key"],p,int(r["physical"]),int(r["price"]),r["count"],
                *[v[m]for m in ARMS],*[int(orders[m][0]==i)for m in orders]])
    for scale in (1,2):
        cap=tuple(scale*x for x in RESTART)
        for m,order in orders.items():
            rows.append([case,scale,m,1,*outcome(order,m,cap)])
        # Exact within-sample randomization conditional on paying the same
        # full charge and observing the same pool as the exposed policy.
        totals=Counter()
        n=0
        for seq in permutations(pool):
            n+=1
            for j,x in enumerate(outcome(seq,"expose",cap)):
                totals[j]+=x
        rows.append([case,scale,"shuffled",n,*(totals[i]for i in range(6))])


def execute(out,publish):
    panels,rows,transfer=[],[],[]
    for name in CASES:
        retry(out/name,name,panels,rows,transfer)
    table(publish/"t24-opportunity.tsv","case price samples distinct productive changed best",panels)
    table(publish/"t24-retry.tsv","case scale method orders tested hit gain tbr profile grammar",rows)
    table(publish/"t24-transfer.tsv","case draw source before physical chart count vote signal null "
          "uniform far expose transfer stable rotated",transfer)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path)
    args=cli.parse_args()
    execute(args.out,args.publish)
