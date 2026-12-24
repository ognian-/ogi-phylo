"""Reprice with the complete alignment-independent 6, 7 and 8 row catalogues.

Post-selection only. Rotate the two native screens at a fixed paid
prefix. Include catalogue input and preprocessing in native time.
"""
from argparse import ArgumentParser
import os
from pathlib import Path
import subprocess

from campaign import table
from optimal import check
from u30_run import rows
from u30_suffix import expand
from u31_check import ints, digest, collect
from u31_windows import Local
from u32_center import orient
from u32_support import support, signature
from u34_project import EXTRA, problems
from u34_walk import TRIPLES, CHARGES, NATIVE, CLOCKS, SCALAR

ID = "group region prefix screen"


def call(root,r,cap,fee,cached):
    msg = " ".join(map(str,(r.size,r.width,2,cap,216*r.quota-fee)))
    cols = " ".join(format(p,"x") for p in (*r.tips.values(),r.above))
    p = subprocess.run([root/("cached" if cached else "native"),TRIPLES],input=msg+" "+cols+"\n",
                       capture_output=True,encoding="ascii",
                       env={**os.environ,"U34_ROWS":"8","U34_CATALOG":str(root/"prices.bin")})
    check(not p.returncode,p.stderr)
    header,*body = p.stdout.splitlines()
    measured = dict(zip(NATIVE.split(),map(int,header.split()),strict=True))
    extra = dict(zip(EXTRA.split(),map(int,p.stderr.split()) if cached else [0]*len(EXTRA.split()),strict=True))
    check(extra["joins"]==extra["writes"]==extra["patterns"]==0,"catalogue miss")
    lines = []
    for line in body:
        j,m,n,edges = line.split()
        lines.append((int(j),int(m),int(n),edges))
    return measured,extra,lines


def sources(root):
    for group in ("regression","random"):
        for z in rows(root/group/"inputs.tsv"):
            r = Local(z)
            folder = root/group/r.name
            histories = collect(folder/"ledger.tsv",lambda x:x["arm"])
            runs = {v["arm"]:v for v in rows(folder/"runs.tsv")}
            for prefix in ("PR","BOTH"):
                arm = prefix+"-cover"
                fee,cap = ints(histories[arm][-2],"work score")
                yield group,r,prefix,fee,cap,runs[arm]
    for name,version,r,z in problems(root):
        if version=="minimal":
            fee,cap = ints(z,"prefix price")
            yield version,r,"PR",fee,cap,None


def run(root):
    results,clocks = [],[]
    witness = {(x["region"],x["version"],int(x["cap"])):x for x in rows(root/"u34-exterior.tsv")
               if x["rows"]=="8"}
    for i,(group,r,prefix,fee,cap,original) in enumerate(sources(root)):
        for cached in (i%2,1-i%2):
            key = group,r.name,prefix,"eight" if cached else "cover"
            measured,extra,lines = call(root,r,cap,fee,cached)
            spent = fee+sum(measured[k] for k in CHARGES.split())
            ok = int(bool(lines))
            check(spent<=216*r.quota and ok==int(measured["price"]>=0),"cut drift")
            names = stamp = "-"
            if ok:
                ua = r.all+1
                family = {orient(t,ua) for t in expand(lines,str(len(lines)),2*ua-1)}
                check(len(family)==measured["count"] and all(r.price(t)==measured["price"] for t in family),
                      "bad physical names")
                names = digest(family)
                stamp = signature(*support(lines,str(len(lines)),ua))
            if not cached and original:
                check(int(original["total"])==spent and ints(original,CHARGES)==tuple(measured[k]
                      for k in CHARGES.split()) and original["signature"]==stamp,"prior cover mismatch")
            if cached and (r.name,"minimal" if group=="minimal" else "full",cap) in witness and prefix=="PR":
                old = witness[r.name,"minimal" if group=="minimal" else "full",cap]
                check(ok==int(old["fits"]) and (not ok or (spent==int(old["spent"])
                      and names==old["names"] and stamp==old["support"])),"cold table mismatch")
            result = (*key,r.size,r.width,fee,cap,216*r.quota,spent,ok,measured["price"],measured["count"],
                      names,stamp,*(measured[k] for k in (CHARGES+" "+SCALAR).split()),*extra.values())
            results.append(result)
            clocks.append((*key,*(measured[k] for k in CLOCKS.split())))
            print(*result[:13],flush=True)
    table(root/"u34-cached.tsv",ID+" n width fee cap ceiling spent fits price count names support "+
          CHARGES+" "+SCALAR+" "+EXTRA,results)
    table(root/"u34-cached-time.tsv",ID+" "+CLOCKS,clocks)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    run(p.parse_args().root)
