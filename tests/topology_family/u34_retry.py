"""Reopen refused calls with their own sources, then measure an ideal entry price."""
from argparse import ArgumentParser
from pathlib import Path

from campaign import table
from optimal import check
from u30_run import rows
from u31_check import ints, collect
from u31_windows import Local
from u34_walk import attempt, save_case, native, CHARGES

HEAD = ("group region arm route ceiling prefix entry optimum count reopening tightened fits "+
        " ".join("tight_"+k for k in CHARGES.split()))


def replay(root,group):
    report = []
    folder = root/group
    out = root/"recovery"/group
    out.mkdir(parents=True)
    for raw,truth in zip(rows(folder/"inputs.tsv"),rows(folder/"oracle.tsv"),strict=True):
        r = Local(raw)
        best,count = ints(truth,"optimum count")
        original = folder/r.name
        ledgers = collect(original/"ledger.tsv",lambda z:z["arm"])
        calls = {z["arm"]:z["route"] for z in rows(original/"native.tsv")}
        results = []
        for z in rows(original/"runs.tsv"):
            if z["status"]=="complete":
                continue
            policy = z["arm"]
            entry = ledgers[policy][-2]
            fee,cap = ints(entry,"work score")
            method = calls[policy].split("-")[1]
            response = attempt(r,policy,root/"native",4096)
            run,log,_,_,_,meta = response
            check(run[-8]=="complete" and run[-10]>216*r.quota
                  and log[-1][4]==best and log[-1][-2]==count and meta[2]==calls[policy]
                  and log[-2][3:5]==(fee,cap),"reopen failed")
            tight,_ = native(root/"native",r,method,best,4096*r.quota-fee)
            check(tight["price"]+r.offset==best and tight["count"]==count,"lost tight solution")
            bill = [tight[k] for k in CHARGES.split()]
            charge = fee+sum(bill)
            report.append((group,r.name,policy,calls[policy],216*r.quota,fee,cap,best,count,
                           run[-10],charge,int(charge<=216*r.quota),*bill))
            print(*report[-1][:12],flush=True)
            results.append(response)
        if results:
            save_case(out/r.name,results)
    table(root/("retry-"+group+".tsv"),HEAD,report)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("group")
    a = p.parse_args()
    replay(a.root,a.group)
