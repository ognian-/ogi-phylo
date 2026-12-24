"""Reproduce the 106-point obstruction using only tracked data and a C++20 compiler.

--minimal switches to the terminal deletion survivor. --edits also checks
each of its single deletions. --case accepts any of the eight source names.
"""
from argparse import ArgumentParser
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from optimal import check
from u29_region import PUB
from u30_run import rows
from u31_check import ints
from u31_shrink import local
from u31_windows import HEAD, Local
from u32_inputs import synthetic
from u34_project import evaluate
from u34_shrink import test
from u34_walk import attempt

ROOT = PUB/"A34-B34"


def run(name,version,edits):
    steps = [v for v in rows(ROOT/"u34-shrink.tsv") if v["region"]==name]
    if not steps:
        raise ValueError("use a region in u34-shrink.tsv")
    z = steps[-1 if version=="minimal" else 0]
    row = synthetic(name,version,z["ua"],z["words"].split(","),z["start"])
    raw = dict(zip(HEAD.split(),row,strict=True))
    r = Local(raw)
    _,fee,tree,*_ = attempt(r,"PR-cover",None)
    cap = r.price(tree)
    check((fee,cap)==ints(z,"prefix price"),"prefix")
    print(name,version,r.size,"tips",r.width,"sites, cap",cap,"budget",216*r.quota,flush=True)
    env = os.environ
    env.pop("U34_CATALOG",None)
    with TemporaryDirectory() as work:
        dest = Path(work)
        build = [env.get("CXX","g++"),"-std=c++20","-O3","-march=native",str(Path(__file__).with_name("u34_native.cpp"))]
        subprocess.run([*build,"-o",dest/"native"],check=True)
        for factor in (216,4096):
            run,hist,*_ = attempt(r,"PR-cover",dest/"native",factor)
            print("cover",factor,"Q",run[-8],run[-10],"joins",flush=True)
            check(run[-8]==("refused" if factor==216 else "complete") and
                  run[-10]==int(z["total" if factor==216 else "reopened"]),"cover result")
        if edits:
            for i in range(r.size+r.width):
                tips = tuple(j for j in range(r.size) if j!=i)
                sites = tuple(j for j in range(r.width) if j+r.size!=i)
                check(not test(local(raw,tips,sites),dest/"native")[-1],"survived deletion")
            print("All",r.size+r.width,"one-step deletions fit.",flush=True)
        subprocess.run([*build,"-DU34_PROJECT","-o",dest/"project"],check=True)
        for depth in (6,7,8):
            row,times = evaluate(dest,r,z,depth,cap)
            ref, = (v for v in rows(ROOT/"u34-exterior.tsv") if v["region"]==name and v["version"]==version
                    and ints(v,"rows cap")== (depth,cap))
            check(ints(ref,"spent fits")==row[8:10] and row[-2]==ref["names"],"projected chart")
            print(depth,"rows",row[8],"joins","fits" if row[9] else "over limit",
                  "price",row[4],"names",row[5],"CPU ms",round(times[4]/1e6),flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("--case",default="hold-11-20-2")
    p.add_argument("--minimal",action="store_true")
    p.add_argument("--edits",action="store_true")
    a = p.parse_args()
    run(a.case,"minimal" if a.minimal or a.edits else "full",a.edits)
