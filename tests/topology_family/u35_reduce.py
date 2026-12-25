"""Delete only if both a paid and a perfect entry price still fail.

These are deliberately retrospective diagnostic cases. The perfect price
is labeled after running the original prefix. Keep the physical fee even
for that counterfactual. No U35 panel information enters selection.
"""
from argparse import ArgumentParser
from pathlib import Path
from campaign import table
from optimal import check
from u29_region import encode
from u30_run import rows
from u31_oracle import stream
from u31_shrink import local
from u34_walk import attempt, native, CHARGES
from u35_inputs import A34

FIELDS = "n width initial budget fee entry paid optimum winners tight holds"
LABELS = "region step tips sites ua words start "+FIELDS


def measure(r,binary):
    paid,fee,champion,_,_ = attempt(r,"PR-cover",None)
    cap = paid[champion]
    ceiling = 216*r.quota
    def fill(price,limit):
        info,lines = native(binary,r,"cover",price,limit-fee)
        work = fee+sum(info[k] for k in CHARGES.split())
        check(work<=limit and bool(lines)==bool(info["count"]),"bad payment")
        return (work,info["price"],info["count"])
    under = fill(cap,ceiling)
    start = r.size,r.width,r.score,ceiling,fee,cap
    if under[2]:
        return (*start,*under,"-",0)
    full = fill(cap,4096*r.quota)
    spent,price,winners = full
    check(spent>ceiling and winners and price<=cap,"unresolved diagnostic")
    tight = full if cap==price else fill(price,4096*r.quota)
    check(tight[1:]==full[1:],"changed family at perfect entry")
    return (*start,*full,tight[0],int(tight[0]>ceiling))


def label(indices):
    return ",".join(str(k+1) for k in indices)


def reduced(name,step,tips,sites,r,info):
    code = str.maketrans("1248","ACGT")
    dna = [format(x,"x").translate(code) for x in [r.above,*r.tips.values()]]
    return (name,step,label(tips),label(sites),dna[0],",".join(dna[1:]),encode(r.start),*info)


def sweep(tips,sites):
    for j in reversed(sites):
        yield "site",j,tips,tuple(k for k in sites if k!=j)
    for j in reversed(tips):
        yield "tip",j,tuple(k for k in tips if k!=j),sites


def run(root,run):
    prev = root/A34/"unified"
    labels = {z["region"]:z for z in rows(prev/"u34-shrink.tsv") if z["step"]=="0"}
    cases = {z["region"]:z for z in rows(prev/"regression/inputs.tsv") if z["region"] in labels}
    check(len(labels)==len(cases)==8,"U34 cohort")
    history,trials,confirm = [],[],[]
    for name,row in cases.items():
        tips,sites = tuple(range(int(row["n"]))),tuple(range(int(row["width"])))
        report = measure(local(row,tips,sites),run/"native")
        z = labels[name]
        check(report[6:10]==tuple(int(z[k]) for k in ("reopened","optimum","count","tight")),
              "different U34 baseline")
        step = 0
        while True:
            r = local(row,tips,sites)
            history.append(reduced(name,step,tips,sites,r,report))
            print(name,step,*report,flush=True)
            if not report[-1]:
                check(step==0 and name=="test-11-20-2","unexpected loss of refusal")
                break
            for axis,j,x,y in sweep(tips,sites):
                result = measure(local(row,x,y),run/"native")
                trials.append((name,step,axis,j+1,*result))
                if result[-1]:
                    step += 1
                    tips,sites,report = x,y,result
                    break
            else:
                message = " ".join(format(v,"x") for v in [r.above,*r.tips.values()])
                line = f"{name} {r.size} {r.width} {report[7]} {message}\n"
                truth, = stream(run/"centroid",[line])
                check(truth[:2]==report[7:9],"oracle did not reproduce survivor")
                confirm.append((name,*truth))
                break
    table(run/"u35-intrinsic.tsv",LABELS,history)
    table(run/"u35-edits.tsv","region step axis index "+FIELDS,trials)
    table(run/"u35-oracles.tsv","region price winners candidates kept tested",confirm)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("data",type=Path)
    p.add_argument("run",type=Path)
    a=p.parse_args()
    run(a.data,a.run)
