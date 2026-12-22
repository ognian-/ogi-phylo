"""Audit paired work, active uptake, forecast differences and acceptance."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from pathlib import Path

from a15_founder import table,check
from a15_founder_native import read
from t19_replan import MODES


def run(out,publish):
    schedules=defaultdict(Counter)
    purchased=defaultdict(Counter)
    for r in read(publish/"t19-steps.tsv"):
        c=schedules[r["panel"],r["group"],r["mode"]]
        for k in ("total","work","replay_work","gain","reserve_gain","accepted"):
            c[k]+=int(r[k])
        if r["step"]=="12":
            c["price"]=int(r["price"])
        else:
            c["preflight"]+=int(r["native"])
            c["tracework"]+=int(r["work"])
    data=[]
    for mode in MODES:
        values=[]
        for (panel,g,m),s in schedules.items():
            if m!=mode:
                continue
            d=schedules[panel,g,"direct"]
            # The fixed policy study prices all paid proposals, even if a
            # control ignores them. Remove the purchase chart from plain
            # direct at deployment. It needs no Pareto solve.
            gain=d["price"]-s["price"]
            work=s["work"]+s["replay_work"]
            dwork=d["work"]+d["replay_work"]
            measured=s["total"]<=d["total"] and work<=dwork
            lightweight=s["total"]-(0 if mode.startswith("reserve") else s["preflight"])
            lightwork=work-(0 if mode.startswith("reserve") else s["tracework"])
            light=lightweight<=d["total"]-d["preflight"] and lightwork<=dwork-d["tracework"]
            values.append([gain,int(gain>0),int(measured),int(measured and gain>0),int(light),
                           int(light and gain>0),d["total"]-s["total"],dwork-work,
                           d["total"]-d["preflight"]-lightweight,dwork-d["tracework"]-lightwork])
        data.append([mode,len(values),*map(sum,zip(*values,strict=True))])
    table(publish/"t19-bills.tsv",
          "mode groups gain wins within both lean lean_wins joins native lean_joins lean_native",data)

    def signs(k):
        return [sum(x>0 for x in k),sum(x==0 for x in k),sum(x<0 for x in k)]
    for r in read(out/"activation.tsv"):
        purchased[r["lineage"]][r["method"]]+=int(r["hit"])
    for r in read(out/"coverage.tsv"):
        if r["cap"]=="80" and r["exclude"]=="0":
            purchased[r["lineage"]][r["mode"]]=int(r["first_five"])
    check(len(purchased)==36,"missing lineages")
    pairs=[]
    for a,b in (("early","conditional"),("early","thirds"),("early","history"),
                ("residual","activation"),("activation","timing")):
        d=[c[a]-c[b] for c in purchased.values()]
        pairs.append([a,b,sum(d),*signs(d)])
    table(publish/"t19-contrasts.tsv","a b gain wins ties losses",pairs)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path)
    opt=cli.parse_args()
    run(opt.out,opt.publish)
