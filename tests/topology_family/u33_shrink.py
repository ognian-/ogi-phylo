"""Reduce the U32 failures under the *whole* paid PR plus BLOCKS test."""
from argparse import ArgumentParser
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode
from u30_run import rows
from u31_oracle import stream
from u31_shrink import local
from u33_walk import attempt, HEAD

FIELDS = "n width quota initial price prefix inside front probes total refuses"


def test(r):
    row,history,*_ = attempt(r,"BLOCKS")
    z = dict(zip(HEAD.split(),row,strict=True))
    inside = sum(z[k] for k in "outside context screen products checks unions".split())
    return (r.size,r.width,216*r.quota,r.score,history[-2][4],history[-2][3],inside,
            z["floor"]+z["front"],z["probes"]+z["exact"],z["total"],int(z["status"]=="refused"))


def run(root,idx):
    src = rows(root/"regression/inputs.tsv")[idx]
    name = src["region"]
    tips,sites = tuple(range(int(src["n"]))),tuple(range(int(src["width"])))
    stages,edits = [],[]
    def label(xs):
        return ",".join(str(k+1) for k in xs)

    state = test(local(src,tips,sites))
    while True:
        check(state[-1],"lost refusal")
        j = len(stages)
        stages.append((name,j,label(tips),label(sites),local(src,tips,sites),state))
        for axis,k in [("site",i) for i in reversed(sites)]+[("tip",i) for i in reversed(tips)]:
            x = tuple(i for i in tips if axis!="tip" or i!=k)
            y = tuple(i for i in sites if axis!="site" or i!=k)
            trial = test(local(src,x,y))
            print(name,j,axis,k+1,trial,flush=True)
            edits.append((name,j,axis,k+1,*trial))
            if trial[-1]:
                tips,sites,state = x,y,trial
                break
        else:
            break

    # Charge all work in the minimization, then re-open with a larger
    # allowance and label the surviving witnesses independently.
    table(root/(name+"-edits.tsv"),"region step axis index "+FIELDS,edits)
    report = []
    dna = str.maketrans("1248","ACGT")
    for _,j,kept,columns,r,state in stages:
        words = [format(v,"x") for v in (r.above,*r.tips.values())]
        line = f"{j} {r.size} {r.width} {state[4]} {' '.join(words)}\n"
        (best,count,*_), = stream(root/"centroid",[line])
        run,history,*_ = attempt(r,"BLOCKS",4096)
        answer = dict(zip(HEAD.split(),run,strict=True))
        check(answer["status"]=="complete" and answer["total"]>state[2]
              and history[-1][4]==best and history[-1][-2]==count,"reopened refusal")
        report.append((name,j,kept,columns,words[0].translate(dna),",".join(words[1:]).translate(dna),
                       encode(r.start),*state,answer["total"],best,count))
    table(root/(name+"-shrink.tsv"),"region step tips sites ua words start "+FIELDS+" reopened optimum count",report)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("index",type=int)
    a = p.parse_args()
    run(a.folder,a.index)
