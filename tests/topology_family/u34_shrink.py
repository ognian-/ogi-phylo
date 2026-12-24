"""Reduce the U33 failures under the *whole* paid PR plus COVER test."""
from argparse import ArgumentParser
from pathlib import Path

from campaign import table
from optimal import check
from u29_region import encode
from u30_run import rows
from u31_oracle import stream
from u31_shrink import local
from u34_walk import attempt, HEAD, native, CHARGES

FIELDS = "n width quota initial price prefix inside front probes total refuses"


def test(r,binary):
    row,history,*_ = attempt(r,"PR-cover",binary)
    z = dict(zip(HEAD.split(),row,strict=True))
    inside = sum(z[k] for k in "outside context screen products checks unions".split())
    return (r.size,r.width,216*r.quota,r.score,history[-2][4],history[-2][3],inside,
            z["floor"]+z["front"],z["probes"]+z["exact"],z["total"],int(z["status"]=="refused"))


def run(root,idx):
    src = rows(root/"regression/inputs.tsv")[idx]
    name = src["region"]
    check(name=="hold-11-20-2" or name.startswith("test-"),"unexpected source")
    tips,sites = tuple(range(int(src["n"]))),tuple(range(int(src["width"])))
    stages,edits = [],[]
    def label(xs):
        return ",".join(str(k+1) for k in xs)

    state = test(local(src,tips,sites),root/"native")
    while True:
        check(state[-1],"lost refusal")
        j = len(stages)
        stages.append((name,j,label(tips),label(sites),local(src,tips,sites),state))
        for axis,k in [("site",i) for i in reversed(sites)]+[("tip",i) for i in reversed(tips)]:
            x = tuple(i for i in tips if axis!="tip" or i!=k)
            y = tuple(i for i in sites if axis!="site" or i!=k)
            trial = test(local(src,x,y),root/"native")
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
        row,history,*_ = attempt(r,"PR-cover",root/"native",4096)
        answer = dict(zip(HEAD.split(),row,strict=True))
        best,count = history[-1][4],history[-1][-2]
        check(answer["status"]=="complete" and answer["total"]>state[2],"reopened refusal")
        # A retrospective exact entry cap retains the original prefix fee.
        meta,_ = native(root/"native",r,"cover",best,4096*r.quota-state[5])
        check((meta["price"],meta["count"])==(best,count),"inconsistent tightening")
        tight = state[5]+sum(meta[k] for k in CHARGES.split())
        report.append((name,j,kept,columns,words[0].translate(dna),",".join(words[1:]).translate(dna),
                       encode(r.start),*state,answer["total"],best,count,tight,int(tight<=state[2])))
    table(root/(name+"-shrink.tsv"),"region step tips sites ua words start "+FIELDS+
          " reopened optimum count tight fits",report)


def certify(root,name):
    # Literal enumeration of the terminal survivor with a witnessed cap.
    z = rows(root/(name+"-shrink.tsv"))[-1]
    obs = (z["ua"]+" "+z["words"].replace(","," ")).translate(str.maketrans("ACGT","1248"))
    msg = f'{name} {z["n"]} {z["width"]} {z["optimum"]} {obs}\n'
    (result,) = stream(root/"centroid",[msg])
    check(result[:2]==(int(z["optimum"]),int(z["count"])),"independent oracle")
    return (name,*result)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--certify",action="store_true")
    p.add_argument("--start",type=int,default=0)
    a = p.parse_args()
    if a.certify:
        table(a.folder/"u34-survivors.tsv","region optimum count candidates kept tested",
              (certify(a.folder,v["region"]) for v in rows(a.folder/"regression/inputs.tsv")
               if v["region"].startswith("test-") or v["region"]=="hold-11-20-2"))
    else:
        for i in [8,0,1,2,3,4,5,6][a.start:]:
            run(a.folder,i)
