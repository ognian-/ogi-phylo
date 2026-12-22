"""A matched representation study independent of live policy cost.

Reprice every absent right at once after four external updates. This is
a forecast of latent use in the full menu, not a payoff for storing one
rule. Fit on other whole alignments, or earlier disjoint founder groups.
"""
from argparse import ArgumentParser
from collections import defaultdict
from math import log2
from pathlib import Path
from random import Random

from a15_founder import check,table
from a15_founder_native import read
from t18_policy import decode, propagate, usage, viable
from t19_replan import Projection, solve, frames, merged
from t19_streams import PANELS, PILOTS
from t18_walk import Alignment

MODELS = ("volume", "geometry", "history", "projection", "spectral", "scrambled")


def fit(train, size):
    """Solve (X'X + I) beta = X'y. Equal total weight per donor group."""
    matrix = [[float(i==j) for j in range(size+1)] for i in range(size)]
    for group in train:
        weight = 100/len(group)
        for x,y in group:
            for i,a in enumerate(x):
                if a:
                    row = matrix[i]
                    for j,b in enumerate(x):
                        row[j] += weight*a*b
                    row[-1] += weight*a*y
    for i in range(size):
        head = matrix[i]
        pivot = head[i]
        check(pivot>0,"invalid ridge")
        for j in range(i,size+1):
            head[j] /= pivot
        for k,r in enumerate(matrix):
            if k!=i:
                t=r[i]
                for j in range(i,size+1):
                    r[j]-=t*head[j]
    return [r[-1] for r in matrix]


def signals(root,out,panel,ledger,bill):
    e=Alignment(root,panel)
    project=Projection(e)
    groups=defaultdict(list)
    for r in read(out/panel/"rights.tsv"):
        groups[r["version"]].append(r)
    results={}
    for i in range(6):
        label=f"{panel}-{i}-0-0"
        rows=groups[label]
        tape=dict(frames(e,out,panel,i))
        rights=[next(iter(decode(e,bytes.fromhex(r["id"])))) for r in rows]
        snapshots=[solve(e,merged(tape[t])) for t in (-4,-2,0)]
        bank=frozenset(rights)
        check(bank==frozenset.union(*(merged(tape[t]) for t in (-4,-2,0)))-merged(tape[0][:3]),
              "missing offer")
        pre=[usage(s)[0] for s in snapshots]
        volumes=[[c[t]/s.count for c,s in zip(pre,snapshots,strict=True)] for t in rights]
        boundaries=[set((m,a,b)) for m,(a,b) in rights]
        v=[z[2] for z in volumes]
        trend=[z[2]-z[0] for z in volumes]
        rv=v.copy()
        rt=trend.copy()
        Random(label+":usage").shuffle(rv)
        Random(label+":trend").shuffle(rt)
        d,dv,r,dr=[propagate(boundaries,w) for w in (v,trend,rv,rt)]
        features=[]
        for j,(row,split,z) in enumerate(zip(rows,rights,volumes,strict=True)):
            m,(a,b)=split
            check([int(row[f"v{t}"]) for t in (0,2,4)]==[c[split] for c in pre],"volume drift")
            direct=[1.,z[-1],float(z[-1]>0),m.bit_count()/e.n,
                    min(a.bit_count(),b.bit_count())/m.bit_count(),float(int(row["separation"])>0)]
            past=direct+[z[0],z[1],sum(x>0 for x in z)/3,float(z[-1]>0 and not z[0])]
            block=past+[int(row["fixed"])/project.sites,
                        log2(1+int(row["floor"])-project.base)/10,
                        (int(row["pooled"])-int(row["floor"]))/project.sites]
            features.append(([z[-1]],direct,past,block,
                             block+[d[j]-v[j],dv[j]-trend[j]],block+[r[j]-rv[j],dr[j]-rt[j]]))
        # Never use the intervened paths to define the common opportunity.
        future=merged(tape[4][:3])
        chart=solve(e,viable(e,future|bank))
        after=usage(chart)[0]
        examples=[]
        for row,split,values in zip(rows,rights,features,strict=True):
            target=int(split not in future and after[split]>0)
            examples.append((values,target))
            ledger.append([label,row["id"],values[0][0],int(split in future),after[split],chart.count,target])
        results[panel,i]=examples
        bill.append([label,len(rows),sum(x.joins for x in snapshots),chart.joins,
                     24*sum(len(b) for b in boundaries)])
    return results


def main(root,out,publish):
    examples={}
    labels,bill,grades=[],[],[]
    for panel in PILOTS+PANELS:
        examples.update(signals(root,out,panel,labels,bill))
    fitted={}
    for k,target in examples.items():
        panel,g=k
        # The earlier panel of the same acquisition process can contribute
        # to a later group only when its six source histories are disjoint.
        training=[u for u in examples if (u[0] in ("d2","d5","d6") if panel in PILOTS+("d10",)
                  else u[0] in PILOTS+("d10",))]
        splits=[("transfer",training)]
        if panel=="step20":
            splits.append(("forward",[("step8",i) for i in range(6) if i!=g]))
        for source,keys in splits:
            for mode,name in enumerate(MODELS):
                key=(mode,tuple(keys))
                if key not in fitted:
                    rows=[[(v[mode],y) for v,y in examples[u]] for u in keys]
                    fitted[key]=fit(rows,len(rows[0][0][0])) if mode else [1.]
                beta=fitted[key]
                scored=[(max(0.,min(1.,sum(x*b for x,b in zip(v[mode],beta,strict=True)))),y,v[0][0])
                        for v,y in target]
                eligible=sorted(scored,key=lambda r:-round(r[0],11))
                selected=eligible[:16]
                zero=[r for r in eligible if not r[2]]
                grades.append([panel,g,source,name,len(keys),len(scored),sum(y for _,y,_ in scored),
                               len(selected),sum(y for _,y,_ in selected),len(zero),sum(y for _,y,_ in zero),
                               sum(y for _,y,_ in zero[:16]),
                               round(sum((p-y)**2 for p,y,_ in scored)/len(scored),9)])
    table(out/"signal-labels.tsv","source id baseline available use total target",labels)
    table(out/"signal-cost.tsv","source examples training future diffusion",bill)
    fields="panel group transfer mode training offers positive kept hits inactive new predicted brier"
    table(out/"signal-grade.tsv",fields,grades)
    reports=[]
    for src,pop in (("transfer",PILOTS),("transfer",PANELS[:-1]),("transfer",("d10",)),
                    ("forward",("step20",))):
        for name in MODELS:
            cases=[r for r in grades if r[2]==src and r[0] in pop and r[3]==name]
            reports.append([src,"+".join(pop),name,len(cases),*(sum(r[i] for r in cases) for i in range(5,12)),
                            round(sum(r[-1] for r in cases)/len(cases),8)])
    table(publish/"t19-signals.tsv","transfer panels mode groups offers positive kept hits inactive new predicted brier",reports)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("source","out","publish"):
        cli.add_argument(x,type=Path)
    opt=cli.parse_args()
    main(opt.source,opt.out,opt.publish)
