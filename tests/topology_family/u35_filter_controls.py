"""Recheck indexed charts at the true residual budgets and at one join short."""
from argparse import ArgumentParser
from pathlib import Path
from campaign import table
from optimal import check
from u30_run import rows
from u31_check import ints
from u31_windows import Local
from u35_check import graph, records
from u35_filter import trial
from u35_inputs import GROUPS
from u35_walk import solve


def run(root,dest):
    random={(z["region"],z["arm"]):z for z in rows(root/"u35-filter.tsv")}
    results=[]
    for group in GROUPS:
        for raw in rows(root/group/"inputs.tsv"):
            r=Local(raw)
            for arm in ("follow","restart","select"):
                z,_,_,data,_=records(root,group,r,arm)
                depth,entry,prefix,extra=ints(z,"depth cap prefix extra")
                paid=prefix+extra
                available=216*r.quota-paid
                info,bill,lines,stats=trial(root,r,depth,entry,available)
                if z["complete"]=="1":
                    reference=int(z["spent"])
                    check(tuple(lines)==graph(data) and info["count"]==int(z["count"]) and
                          info["price"]+r.offset==int(z["score"]),"different graph")
                elif lines:
                    prior,work,dag,_=solve(root,r,depth,entry,4096*r.quota)
                    reference=paid+work
                    check(reference>216*r.quota and lines==dag and
                          (info["count"],info["price"])==(prior["count"],prior["price"]),"missed recovery")
                if group=="random":
                    row=random.pop((r.name,arm))
                    check(int(row["after"])==bool(lines) and
                          (not lines or int(row["filtered"])==paid+bill),"inconsistent allowance")
                if lines:
                    check(paid+bill==reference+stats["rows"]+stats["queries"]-stats["excluded"],
                          "unbilled index work")
                    stop,bound,partial,_=trial(root,r,depth,entry,bill-1)
                    check(bound<bill and not partial and stop["price"]==-1 and not stop["count"],
                          "published incomplete count")
                results.append((group,r.name,arm,216*r.quota,paid,entry,z["spent"],paid+bill,z["complete"],
                                int(bool(lines)),info["price"]+r.offset if lines else entry,info["count"],
                                stats["rows"],stats["queries"],stats["offered"],stats["excluded"],
                                stats["inserts"],stats["columns"],stats["lookups"],stats["steps"]))
        print(group,len(results),sum(z[9] for z in results),flush=True)
    check(not random and len(results)==252,"filter comparison")
    table(dest/"u35-filter-controls.tsv","group region arm ceiling paid entry original spent before after score count "
          "rows probes offered excluded inserts columns lookups steps",results)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    a=p.parse_args()
    run(a.root,a.dest)
