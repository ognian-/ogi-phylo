"""Audit neutral supersets on the two observed T23 graft chains."""
from argparse import ArgumentParser
from pathlib import Path

from a15_founder import Experiment,check,table
from a15_founder_native import read
from t18_policy import price
from t20_menu import encode
from t21_menu import uncode
from t22_audit import physical
from t23_live import frames
from t23_replication import cohort_path,configure


def study(e,root,case):
    folder=root/case
    observed={r["key"]:r for r in read(folder/"witnesses.tsv")}
    bought={(r["method"],r["wave"]):uncode(r["bought"])for r in read(folder/"events.tsv")}
    gate=bought["gate","1"]
    local=bought["local","1"]
    check(gate<local and len(local-gate)<=4,"changed nested purchase")
    extra=sorted(local-gate)
    check(all(first[0]in second[1] for first,second in zip(extra,extra[1:])),"broken chain")
    for m in ("local","gate"):
        menu=frames(e,root,case)[0]
        for r in read(folder/"runs.tsv"):
            if r["method"]!=m:
                continue
            if r["wave"]!="0":
                menu|=physical(e,observed[r["donor"]])
            menu|=bought[m,r["wave"]]
            if r["wave"]!="1"and r["done"]!="1":
                continue
            base=menu-set(extra)
            check(len(menu-base)==(len(extra)if m=="local"else 0),"unexpected transfer")
            # At the terminal checkpoint hold this path's actual donations
            # fixed. Changing their past causal history would be another test.
            scores=[]
            for j in range(1<<len(extra)):
                chosen=frozenset(v for i,v in enumerate(extra)if j>>i&1)
                v,n,work=price(e,base|chosen)
                scores.append((v,n))
                yield [case,m,r["wave"],len(extra),j,len(chosen),v,n,work,encode(chosen)or"-"]
            v,n=scores[0]
            check(all(x==(v,n)for x in scores[:-1]) and scores[-1]==(v,n*2),
                  "partial replacement or unexpected gain")
            check(scores[-1 if m=="local"else 0]==(int(r["price"]),int(r["count"])),
                  "original checkpoint changed")


def execute(root,out,publish):
    configure()
    e=Experiment(root)
    rows=[]
    for group,case in (("initial","early-2"),("replication","early-10")):
        rows.extend(study(e,cohort_path(out,group),case))
    table(publish/"t23-subsets.tsv","case method wave extra mask chosen price count joins packet",rows)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","out","publish"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    execute(a.root,a.out,a.publish)
