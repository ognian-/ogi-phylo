"""Grade A22 signed d10 regions. Prior control information never enters the sealed ranker."""
from argparse import ArgumentParser
import csv
import multiprocessing
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank
from a20_crossprice import Atlas
from a21_forecast_oracle import Domain, FIELDS
from a21_forecast import CONTROL, choose, key
from a21_inputs import parents
from a22_inputs import predecessor


# All pools are forked before importing the optional LP solver. Workers fit
# separate problems. The ordered iterator is deterministic at 1 or 2 workers.
_ATLAS = None


def jobs(atlas, target, items, workers):
    global _ATLAS
    check(workers in (1,2),"use one or two workers")
    _ATLAS = atlas
    try:
        if workers==1:
            yield from map(target,items)
        else:
            with multiprocessing.get_context("fork").Pool(workers) as pool:
                yield from pool.imap(target,items,chunksize=1)
    finally:
        _ATLAS = None


def atlas():
    return _ATLAS


def pair_task(item):
    n,k,region,r = item
    domain = Domain(atlas(),region)
    head = (n,*k,"pairs")
    if r is None:
        r = domain.solve(head,frozenset())
    domain.verify(head,frozenset(),r)
    return r


def group(old, wave):
    selected, rows = choose(old,wave)
    roots = parents(old)
    by_address = {k:n for n,k in enumerate(roots,1)}
    groups = {}
    for k in wave:
        if k not in old:
            groups[k] = by_address[(*k[:2],k[2].rsplit(".",1)[0])]
        elif k in by_address:
            groups[k] = by_address[k]
    check(all(groups[k]==n for n,k in selected.items()),"wrong signed lineage")
    return selected,groups,rows


def run_pairs(problem, run, old, phase, fit, workers):
    if phase=="pre":
        panel = old
        chosen = dict(enumerate(parents(old),1))
        stem = "parent-pairs"
    else:
        panel = ledger(run.parent/"proof",12)
        chosen,groups,rows = group(old,panel)
        table(run/"panel.tsv","parent box piece path children chosen incoming total mass",rows)
        stem = "control"
    path = run/f"{stem}-prices.tsv"
    if fit:
        tasks = [(n,k,panel[k],None) for n,k in chosen.items()]
        handle = path.open("w",newline="",buffering=1)
        writer = csv.writer(handle,delimiter="\t",lineterminator="\n")
        writer.writerow(FIELDS.split())
    else:
        supplied = list(records(path,FIELDS.split()))
        check(len(supplied)==len(chosen),"wrong control size")
        tasks = [(n,k,panel[k],r) for (n,k),r in zip(chosen.items(),supplied)]
    result = []
    for i,r in enumerate(jobs(problem,pair_task,tasks,workers),1):
        if fit:
            writer.writerow(r.values())
        result.append((r["parent"],*key(r),r["strict"],r["witness"]))
        if i%8==0 or i==len(tasks):
            print(stem,i,"closed",sum(x[-2]=="1" for x in result),flush=True)
    if fit:
        handle.close()
    table(run/f"{stem}.tsv",CONTROL,result)
    if phase=="control":
        earlier = {int(r["parent"]) for r in records(run/"parent-pairs.tsv",CONTROL.split())
                   if r["strict"]=="1"}
        inherited = {k for k,n in groups.items() if n in earlier}
        table(run/"ancestor-excluded.tsv","box piece path",sorted(inherited))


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
    if args.stage=="prices":
        from a22_forecast_grade import grade
        grade(problem,args.run,base,args.fit,args.workers)
    else:
        run_pairs(problem,args.run,base,args.stage,args.fit,args.workers)
