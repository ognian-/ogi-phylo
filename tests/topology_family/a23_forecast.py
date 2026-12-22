"""Wave 14 matched signed d10 all-pairs and the common 16-slot prefix."""
from argparse import ArgumentParser
import csv
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank
from a20_crossprice import Atlas
from a21_forecast import CONTROL, key, offer_status
from a21_forecast_oracle import Domain, FIELDS, decode
from a21_forecast_after import prior
from a21_inputs import parents
from a22_forecast import atlas, group, jobs, pair_task, run_pairs
from a22_forecast_grade import read
from a23_inputs import predecessor


RESIDUAL = ("residual-direct","residual-modes","residual-shuffle")
METHODS = ("direct","matched",*RESIDUAL,"primal","shuffle","modes")


def first_task(item):
    n,k,region,control,prefix,r = item
    domain = Domain(atlas(),region)
    domain.pair_rows = decode(control["clauses"])
    point = prior(domain,control)[1]
    active = {q for q in prefix if offer_status(domain,point,q)[0]=="shared"}
    head = (n,*k,"first")
    if r is None:
        r = domain.solve(head,active)
    domain.verify(head,active,r)
    return r


def load_control(run,name):
    return {key(r):r for r in records(run/f"{name}-prices.tsv",FIELDS.split())}


def orders(problem,old,run):
    return read(run.parent/"modes/lock.tsv",dict(enumerate(parents(old),1)),METHODS,problem)


def views(old,wave):
    chosen,all_regions,rows = group(old,wave)
    representatives = {k:n for n,k in chosen.items()}
    secondary = sorted(all_regions.keys()-representatives.keys(),
                       key=lambda k:(all_regions[k],-wave[k][2],k))
    return representatives,{k:all_regions[k] for k in secondary},rows


def run_stage(problem,run,name,task,items,fit,workers):
    path = run/f"{name}-prices.tsv"
    if fit:
        handle = path.open("w",newline="",buffering=1)
        writer = csv.writer(handle,delimiter="\t",lineterminator="\n")
        writer.writerow(FIELDS.split())
        tasks = [(*item,None) for item in items]
    else:
        source = records(path,FIELDS.split())
        tasks = [(*item,r) for item,r in zip(items,source,strict=True)]
    result = {}
    for i,r in enumerate(jobs(problem,task,tasks,workers),1):
        if fit:
            writer.writerow(r.values())
        result[key(r)] = r
        if i%10==0 or i==len(tasks):
            print(name,i,"closed",sum(x["strict"]=="1" for x in result.values()),flush=True)
    if fit:
        handle.close()
    check(len(result)==len(items),"duplicate controls")
    table(run/f"{name}.tsv",CONTROL,((r["parent"],*k,r["strict"],r["witness"]) for k,r in result.items()))
    return result


def control(problem,run,old,fit,workers):
    wave = ledger(run.parent/"proof",14)
    main,other,rows = views(old,wave)
    table(run/"panel.tsv","parent box piece path children chosen incoming total mass",rows)
    closed_parents = {int(r["parent"]) for r in records(run/"parent-pairs.tsv",CONTROL.split())
                      if r["strict"]=="1"}
    inherit = {k for k,n in (main|other).items() if n in closed_parents}
    table(run/"ancestor-excluded.tsv","box piece path",sorted(inherit))
    menu = orders(problem,old,run)
    for project,first,selection in (("control","first",main),("siblings","siblings-first",other)):
        items = [(n,k,wave[k]) for k,n in selection.items()]
        result = run_stage(problem,run,project,pair_task,items,fit,workers)
        active = []
        for k,r in result.items():
            if r["strict"]=="0":
                check(k not in inherit,"ancestor contradiction")
                n = selection[k]
                active.append((n,k,wave[k],r,menu[n,"matched"][:16]))
        run_stage(problem,run,first,first_task,active,fit,workers)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("stage",choices=("pre","control","prices"))
    p.add_argument("run",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--workers",type=int,default=1)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    base = predecessor(args.data)
    problem = Atlas(Bank(args.data))
    check(len(problem.groups)==2578 and len(problem.b.rows)==6007,"unexpected menu")
    if args.stage=="pre":
        run_pairs(problem,args.run,base,"pre",args.fit,args.workers)
    elif args.stage=="control":
        control(problem,args.run,base,args.fit,args.workers)
    else:
        from a23_forecast_grade import grade
        grade(problem,args.run,base,args.fit,args.workers)
