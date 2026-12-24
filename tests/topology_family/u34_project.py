"""Post-selection diagnostic on eight stubborn calls and their terminal restrictions."""
from argparse import ArgumentParser
import os
from pathlib import Path
import subprocess

from campaign import table
from optimal import check
from u30_run import rows
from u30_suffix import expand
from u31_check import ints, digest
from u31_windows import Local, HEAD
from u32_center import orient
from u32_inputs import synthetic
from u32_support import support, signature
from u34_walk import TRIPLES, CHARGES, NATIVE, CLOCKS

EXTRA = "patterns joins writes subsets columns adds scans lifts queries better increase"
ID = "region version cap rows"


def evaluate(root,r,z,depth,cap):
    fee,price,best,count = ints(z,"prefix price optimum count")
    msg = " ".join(map(str,(r.size,r.width,2,cap,4096*r.quota-fee)))
    cols = " ".join(format(p,"x") for p in (*r.tips.values(),r.above))
    p = subprocess.run([root/"project",TRIPLES],input=msg+" "+cols+"\n",capture_output=True,encoding="ascii",
                       env={**os.environ,"U34_ROWS":str(depth)})
    check(not p.returncode,p.stderr)
    header,*body = p.stdout.splitlines()
    measured = dict(zip(NATIVE.split(),map(int,header.split()),strict=True))
    extra = dict(zip(EXTRA.split(),map(int,p.stderr.split()),strict=True))
    check((measured["price"],measured["count"])==(best,count),"wrong projected solution")
    lines = []
    for line in body:
        j,m,n,edges = line.split()
        lines.append((int(j),int(m),int(n),edges))
    ua = r.all+1
    family = {orient(t,ua) for t in expand(lines,str(len(lines)),2*ua-1)}
    check(len(family)==count and all(r.price(t)==best for t in family),"projected names")
    stamp = signature(*support(lines,str(len(lines)),ua))
    total = fee+sum(measured[k] for k in CHARGES.split())
    baseline = int(z["tight"] if cap==best else z["reopened"])
    result = (r.size,r.width,price,fee,best,count,216*r.quota,baseline,total,int(total<=216*r.quota),
              *(measured[k] for k in CHARGES.split()),*extra.values(),digest(family),stamp)
    return result,tuple(measured[k] for k in CLOCKS.split())


def problems(root):
    for src in rows(root/"u34-survivors.tsv"):
        name = src["region"]
        sequence = rows(root/(name+"-shrink.tsv"))
        for j,version in ((0,"full"),(-1,"minimal")):
            z = sequence[j]
            input_row = synthetic(name,version,z["ua"],z["words"].split(","),z["start"])
            yield name,version,Local(dict(zip(HEAD.split(),input_row,strict=True))),z


def run(root):
    results,clocks = [],[]
    for name,version,r,z in problems(root):
        previous = None
        for cap in sorted(set(ints(z,"optimum price")),reverse=True):
            for depth in (6,7,8):
                item,times = evaluate(root,r,z,depth,cap)
                check(previous is None or previous==item[-2:],"different families")
                previous = item[-2:]
                key = name,version,cap,depth
                results.append((*key,*item))
                clocks.append((*key,*times))
                print(*key,*item[:10],flush=True)
    table(root/"u34-exterior.tsv",ID+" n width entry prefix optimum count ceiling prior spent fits "+
          CHARGES+" "+EXTRA+" names support",results)
    table(root/"u34-exterior-time.tsv",ID+" "+CLOCKS,clocks)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    run(p.parse_args().root)
