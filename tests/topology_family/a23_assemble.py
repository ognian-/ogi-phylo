"""Audit signed carry, charge exclusions at their original scope, and export the next ledger."""
from argparse import ArgumentParser
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import ledger
from a20_allpairs import key
from a20_continue import excluded
from a22_search import first
from a23_extend import start, NAMES
from a23_inputs import predecessor
from a23_outer import CHUNKS
from a23_overlay import FILTER, OLD, inherited, read_polynomials, restrict, term_rows
from a23_priority import load, save, overlays

PATH = "stage domains boxes max_cells explicit effective"


def describe(stage, pool):
    return (stage, len(pool), len({k[0] for k in pool}), max((r[0][3] for r in pool.values()), default=0),
            sum(r[0][2] for r in pool.values()),sum(r[-1] for r in pool.values()))


def costs(root):
    result = []
    for mode in ("outer", "more", "priority"):
        for j in range(CHUNKS):
            name = f"{mode}{j}"
            rows = list(records(root/f"trials-{name}.tsv"))
            visits = sum(x["question"]=="full" for x in rows) if mode=="outer" else len(list(
                records(root/f"trace-{name}.tsv")))
            result.append((name,visits,len(rows),sum(int(x["strict"]) for x in rows),
                           sum(int(x["pivots"]) for x in rows)))
    table(root/"d10-branch-work.tsv", "stage visits queries strict pivots", result)


def drops(root, previous, focus):
    folder, modes = root.parent/"forecast", root.parent/"modes"
    children = {x for group in focus.values() for x in group}
    sources = [("base", {key(r) for r in records(root/"parent-strict.tsv")}, False),
               ("ancestor", excluded(folder/"ancestor-excluded.tsv"), True),
               ("primary", excluded(folder/"excluded.tsv"), True),
               ("aux", excluded(modes/"aux-excluded.tsv") | excluded(modes/"aux-siblings-excluded.tsv"), True),
               ("fresh", excluded(modes/"fresh-excluded.tsv"), True),
               ("hidden", excluded(modes/"hidden-excluded.tsv"), True),
               ("outer_prices", excluded(folder/"extra-excluded.tsv"), False),
               ("reserve", excluded(folder/"reserve-excluded.tsv"), False)]
    for name, keys, child in sources:
        check(keys <= (children if child else previous.keys()), "foreign exclusions")
        if name=="outer_prices":
            check(not keys & focus.keys(), "outer overlap")
    return sources


def apply(pool, sources):
    result = dict(pool)
    rows = []
    for name, keys, child in sources:
        prior = describe(name,result)
        result = {k:v for k,v in result.items() if v[2 if child else 1] not in keys}
        after = describe(name,result)
        rows.append((name,len(keys),prior[1]-after[1],prior[-1]-after[-1],*after[1:]))
    return rows,result


def assemble(root,data):
    prior = predecessor(data)
    common = first(ledger(root,14),prior)
    filters = overlays(root,data)
    cache = {key(r): int(r["mass"]) for r in records(root/"prior-effective.tsv", OLD.split())}
    def inherited_cell(x,v,k):
        group = inherited(k)
        if x==k and x in cache and prior[k]==v:
            size = cache[k]
        else:
            size = restrict(v,filters.get(group))
        return v,k,None,group,size

    current = {x:inherited_cell(x,v,x) for x,v in prior.items()}
    path = [describe("A22",current)]
    parents = {x:(v,k,x,None,v[2]) for k,d in common.items() for x,v in d.items()}
    for k in common:
        del current[k]
    check(not current.keys() & parents.keys(),"focus collision")
    current.update(parents)
    path.append(describe("wave14",current))
    outside = start(root,prior)
    current = {x:inherited_cell(x,v,k) for x,(v,k,_) in outside.items()}
    check(not current.keys() & parents.keys(), "outer collision")
    current.update(parents)
    path.append(describe("outer",current))
    current = dict(parents)
    for j in range(CHUNKS):
        parts = ledger(root,f"more{j}")
        check(not parts.keys() & current.keys(), "more collision")
        for r in records(root/f"source-more{j}.tsv",NAMES.split()):
            x = key(r)
            current[x] = inherited_cell(x,parts.pop(x),(*x[:2],r["origin"]))
        check(not parts, "lost branch")
    path.append(describe("repeated",current))
    sources = drops(root,prior,common)
    early,_ = apply(current,sources)
    active = load(root,"active")
    path.append(describe("orders",active))
    check(active.keys() <= current.keys() and all(v[0]==current[k][0] and v[-1]<=current[k][-1]
                                                for k,v in active.items()), "bad active set")
    mid,_ = apply(active,sources)
    pool = {}
    for j in range(CHUNKS):
        part = load(root,f"priority{j}")
        check(not pool.keys() & part.keys(), "overlapping slices")
        pool.update(part)
    path.append(describe("priority",pool))
    late,final = apply(pool,sources)
    path.append(describe("combined",final))
    check(all(x[-1] >= y[-1] for x,y in zip(path,path[1:])), "upper increased")
    table(root/"d10-frontier.tsv", PATH,path)
    table(root/"d10-exclusions.tsv","stage source keys removed reduction domains boxes max_cells explicit effective",
          ((stage,*row) for stage,rows in [("repeated",early),("orders",mid),("priority",late)] for row in rows))
    costs(root)
    save(root,15,final)
    used = sorted({z[-2] for z in final.values() if z[-2] is not None})
    table(root/"filters.tsv", FILTER, (row for k in used for row in term_rows(k,filters[k])))
    saved = load(root,15)
    check(saved == final, "lost final entries")
    clauses = read_polynomials(root/"filters.tsv")
    check(set(clauses)==set(used), "missing filter")
    for n,(x,(v,source,child,label,size)) in enumerate(saved.items(),1):
        need,ban = (parents[child] if child else (prior[source],))[0][:2]
        check(need <= v[0] and ban <= v[1] and independent(297,*v[:2]) == v[2], "final count")
        check(0 < size == restrict(v,clauses.get(label)), "partial count")
        if n%500==0:
            print("audited",n,flush=True)
    print("relative to A22",path[-1][-1]/path[0][-1],flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    args = p.parse_args()
    assemble(args.work,args.data)
