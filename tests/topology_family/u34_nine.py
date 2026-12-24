"""Test the ninth-row extension only on observed eight-row misses.

Keep prefix and physical start fixed. Measure observed and ideal entry
prices apart. All nine-row floors also go through the literal oracle.
"""
from argparse import ArgumentParser
from math import comb
import os
from pathlib import Path
import subprocess

from campaign import table
from optimal import check
from u30_run import rows
from u30_suffix import expand
from u31_check import ints, digest
from u31_oracle import stream
from u32_center import orient
from u32_support import support, signature
from u34_cached import sources
from u34_project import EXTRA
from u34_walk import TRIPLES, CHARGES, NATIVE, CLOCKS, SCALAR

ID = "group region prefix entry cap"
BILL = "sets alternatives indexed trials comparisons stops"


def literal(binary,r,answers):
    projections,baseline = [],[]
    terms = [format(x,"x") for x in (*r.tips.values(),r.above)]
    check(len(answers)==comb(len(terms),9),"ninth-row coverage")
    for mask,excess in answers:
        chosen = [s for j,s in enumerate(terms) if mask>>j&1]
        lower = sum(len(set(col))-1 for col in zip(*chosen,strict=True))
        check(len(chosen)==9,"non-nine")
        projections.append(f"{mask} 8 {r.width} {lower+excess} {' '.join(chosen)}\n")
        baseline.append(lower)
    for (m,ex),low,(opt,*_) in zip(answers,baseline,stream(binary,projections),strict=True):
        check(opt-low==ex,"bad ninth-row floor")


def certify_follow(root,scores,checked):
    # Also cover every other input in the post-selection follow-up.
    # Ask for the same floor table with zero fill allowance and a
    # different entry price to test independence from the incumbent.
    selected = {(z["group"],z["region"]) for z in rows(root/"u34-cached.tsv")
                if z["prefix"]=="PR" and z["screen"]=="cover" and z["fits"]=="0"
                and not z["region"].endswith("-minimal")}
    for group,r,prefix,_,_,_ in sources(root):
        key = group,r.name
        if key not in selected or prefix!="PR":
            continue
        msg = " ".join(map(str,(r.size,r.width,2,r.score,0)))
        cols = " ".join(format(p,"x") for p in (*r.tips.values(),r.above))
        p = subprocess.run([root/"extended",TRIPLES],input=msg+" "+cols+"\n",
                           capture_output=True,encoding="ascii",
                           env={**os.environ,"U34_ROWS":"9","U34_CATALOG":str(root/"prices.bin")})
        check(not p.returncode and p.stdout.split()[:2]==["-1","0"],"no-budget chart")
        answers = [tuple(map(int,a.split())) for a in p.stderr.splitlines()[2:]]
        if key in checked:
            check(answers==checked[key],"incumbent affected table")
        else:
            literal(root/"centroid",r,answers)
            scores.extend((*key,m,c) for m,c in answers)
            checked[key] = answers
    check(selected==checked.keys() and len(selected)==23,"ninth-row coverage")


def run(root):
    misses = {(z["group"],z["region"],z["prefix"]) for z in rows(root/"u34-cached.tsv")
              if z["screen"]=="eight" and z["fits"]=="0"}
    verified = {("minimal",z["region"]):z for z in rows(root/"u34-survivors.tsv")}
    verified.update({(z["group"],z["region"]):z for z in rows(root/"u34-verification.tsv")})
    data,times,scores,checked = [],[],[],{}
    for group,r,prefix,fee,entry,_ in sources(root):
        if (group,r.name,prefix) not in misses:
            continue
        misses.remove((group,r.name,prefix))
        key = group,r.name
        ref = verified[key]
        best,count = ints(ref,"optimum count")
        for cap in sorted({best,entry},reverse=True):
            fields = *key,prefix,entry,cap
            msg = " ".join(map(str,(r.size,r.width,2,cap,4096*r.quota-fee)))
            cols = " ".join(format(p,"x") for p in (*r.tips.values(),r.above))
            p = subprocess.run([root/"extended",TRIPLES],input=msg+" "+cols+"\n",
                               capture_output=True,encoding="ascii",
                               env={**os.environ,"U34_ROWS":"9","U34_CATALOG":str(root/"prices.bin")})
            check(not p.returncode,p.stderr)
            header,*body = p.stdout.splitlines()
            meta = dict(zip(NATIVE.split(),map(int,header.split()),strict=True))
            first,second,*raw = p.stderr.splitlines()
            extra = dict(zip(EXTRA.split(),map(int,first.split()),strict=True))
            probes = dict(zip(BILL.split(),map(int,second.split()),strict=True))
            answers = [tuple(map(int,a.split())) for a in raw]
            check(meta["price"]==best and meta["count"]==count and len(answers)==probes["sets"]
                  and probes["indexed"]==r.width*probes["alternatives"],"ninth-row disagreement")
            lines = []
            for line in body:
                j,m,n,edges = line.split()
                lines.append((int(j),int(m),int(n),edges))
            family = {orient(t,r.all+1) for t in expand(lines,str(len(lines)),2*r.all+1)}
            stamp = digest(family)
            check(len(family)==count and all(r.price(t)==best for t in family)
                  and stamp==ref.get("sha256",stamp),"ninth-row names")
            if key not in checked:
                literal(root/"centroid",r,answers)
                scores.extend((*key,m,c) for m,c in answers)
            check(checked.setdefault(key,answers)==answers,"prefix-dependent lower")
            total = fee+sum(meta[k] for k in CHARGES.split())
            data.append((*fields,fee,best,count,216*r.quota,total,int(total<=216*r.quota),
                         *(meta[k] for k in (CHARGES+" "+SCALAR).split()),*extra.values(),*probes.values(),
                         stamp,signature(*support(lines,str(len(lines)),r.all+1))))
            times.append((*fields,*(meta[k] for k in CLOCKS.split())))
            print(*data[-1][:11],flush=True)
    check(not misses,"untested miss")
    table(root/"u34-nine.tsv",ID+" fee optimum count ceiling total fits "+CHARGES+" "+SCALAR+" "+
          EXTRA+" "+BILL+" names support",data)
    table(root/"u34-nine-time.tsv",ID+" "+CLOCKS,times)
    certify_follow(root,scores,checked)
    table(root/"u34-nine-floors.tsv","group region mask excess",scores)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    run(p.parse_args().root)
