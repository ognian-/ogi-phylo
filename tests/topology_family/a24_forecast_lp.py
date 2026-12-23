"""All-pairs and a single adaptive disjoint-hub round on A23 signed roots."""
from argparse import ArgumentParser
import csv
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a21_support import Supports
from a21_forecast_oracle import Domain, FIELDS, decode
from a23_priority import load


def population(data):
    return load(data/"larch3-A23-B23.7YViPMG3"/"proof",15)


def order(pool):
    return sorted(pool,key=lambda k:(-pool[k][-1],k))


def acquire(run,data,fit,lo,hi):
    panel = population(data)
    sequence = order(panel)
    problem = Atlas(Bank(data))
    search = Supports(problem)
    prices = run/f"lp-{lo}-prices.tsv"
    log = run/f"lp-{lo}-log.tsv"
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
        domain = Domain(problem,panel[k][0])
        offers = set()
        total = [0]*5
        status = "limit"
        stages = 0
        for stage in range(2):
            head = (n,*k,stage)
            tests = 0
            found = set()
            if stage:
                visits = search.visits
                rows = search.search(domain.cond,parse_terms(r["witness"]),"triple")
                tests = search.visits-visits
                found = {tuple(sorted((h,*ids))) for h,d,ids in rows if len(ids)==2}
                check(not found & offers,"duplicate violation")
            offers.update(found)
            count = "empty" if stage and not found else len(found)
            if fit:
                work.writerow((*head,tests,count))
            else:
                effort_row = next(effort)
                check(list(effort_row.values())==list(map(str,(*head,tests,count))),"wrong menu effort")
            if count=="empty":
                total[0] += tests
                status = "empty"
                break
            if fit:
                r = domain.solve(head,offers)
                price.writerow(r.values())
            else:
                r = next(source)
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
            print("panel",n,"closed",len(closed),flush=True)
    if not fit:
        check(next(source,None) is None and next(effort,None) is None,"unused outer evidence")
    table(run/f"lp-{lo}-excluded.tsv","box piece path",sorted(closed))
    table(run/f"lp-{lo}.tsv","rank box piece path status stages tests solves pivots comparisons new_edges",stats)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("lo",type=int)
    p.add_argument("hi",type=int)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    acquire(args.run,args.data,args.fit,args.lo,args.hi)
