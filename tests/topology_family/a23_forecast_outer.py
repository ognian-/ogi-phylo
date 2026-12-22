"""Exploratory all-pair and shared triple transfer on untouched A22 addresses."""
from argparse import ArgumentParser
import csv
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a21_support import Supports
from a21_forecast_oracle import Domain, FIELDS, decode
from a23_inputs import predecessor


def acquire(run,data,fit,lo,hi):
    panel = predecessor(data)
    sequence = sorted(panel,key=lambda k:(-panel[k][2],k))
    problem = Atlas(Bank(data))
    search = Supports(problem)
    prices = run/f"extra-{lo}-prices.tsv"
    log = run/f"extra-{lo}-log.tsv"
    columns = "rank box piece path stage tests new"
    if fit:
        price = csv.writer(prices.open("w",buffering=1),delimiter="\t",lineterminator="\n")
        price.writerow(FIELDS.split())
        work = csv.writer(log.open("w",buffering=1),delimiter="\t",lineterminator="\n")
        work.writerow(columns.split())
    else:
        source = records(prices,FIELDS.split())
        effort = records(log,columns.split())
    closed,stats = [],[]
    for n in range(lo,hi+1):
        k = sequence[n-1]
        domain = Domain(problem,panel[k])
        offers = set()
        total = [0]*5
        status = "limit"
        stages = 0
        for stage in range(3):
            head = (n,*k,stage)
            tests = 0
            if fit:
                found = set()
                if stage:
                    visits = search.visits
                    rows = search.search(domain.cond,parse_terms(r["witness"]),"triple")
                    tests = search.visits-visits
                    found = {tuple(sorted((h,*ids))) for h,d,ids in rows if len(ids)==2}
                    check(not found & offers,"duplicate violation")
                offers.update(found)
                if stage and not found:
                    work.writerow((*head,tests,"empty"))
                    total[0] += tests
                    status = "empty"
                    break
                try:
                    r = domain.solve(head,offers)
                except AssertionError as error:
                    if not str(error).startswith("ambiguous LP endpoint"):
                        raise
                    work.writerow((*head,tests,"unknown"))
                    total[0] += tests
                    status = "unknown"
                    break
                work.writerow((*head,tests,len(found)))
                price.writerow(r.values())
            else:
                effort_row = next(effort)
                check(list(effort_row.values())[:5]==list(map(str,head)),"wrong effort address")
                tests = int(effort_row["tests"])
                if effort_row["new"] in ("unknown","empty"):
                    status = effort_row["new"]
                    total[0] += tests
                    break
                r = next(source)
                active = {q for q in decode(r["clauses"]) if len(q)==3}
                check(offers<=active and len(active-offers)==int(effort_row["new"]) and
                      (stage!=0 or not active),"wrong outer menu")
                offers = active
            strict,_ = domain.verify(head,offers,r)
            stages += 1
            total[0] += tests
            for i,f in enumerate(("rounds","pivots","comparisons","new_edges"),1):
                total[i] += int(r[f])
            if strict:
                closed.append(k)
                status = "pairs" if not stage else f"triple{stage}"
                break
            domain.pair_rows = [q for q in decode(r["clauses"]) if len(q)==2]
        stats.append((n,*k,status,stages,*total))
        if (n-lo+1)%10==0 or n==hi:
            print("outer",n,"closed",len(closed),flush=True)
    if not fit:
        check(next(source,None) is None and next(effort,None) is None,"unused outer evidence")
    table(run/f"extra-{lo}-excluded.tsv","box piece path",sorted(closed))
    table(run/f"extra-{lo}.tsv","rank box piece path status stages tests solves pivots comparisons new_edges",stats)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("lo",type=int)
    p.add_argument("hi",type=int)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    acquire(args.run,args.data,args.fit,args.lo,args.hi)
