"""Wide-junction trials, separate physical prices, mass and access checks."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path
from time import process_time_ns

from campaign import table
from optimal import brute, check
from s31_guard import fixtures
from s32_core_check import replay
from s32_cores import double
from s32_intersect import Limit
from s32_intersect_check import align
from s32_separator_cases import data
from s33_audit import exhaustive, allocation, reject
from s33_positive import Cell
from s34_excess import LocalFilter, Excess as Previous
from s34_separator_oracle import Signed
from s35_positive import Excess, Wide


MEASURES = "wide peak_degree exceptional multiple ambiguous banned reduced_masks joins productions coefficients"


def stats(meter):
    return [meter[k] for k in MEASURES.split()]


def small(dest):
    report = []
    for j,(tag,n,cols) in enumerate(fixtures()):
        ua,*tips = align(cols)
        f = Excess(ua,tips,force=True)
        reference = Previous(ua,tips)
        score,names = brute(ua,tips)
        check(f.score==reference.score==score and f.ledger==reference.ledger and
              f.allocations==reference.allocations,"price, ledger or allocation")
        digest = exhaustive(f,names)
        report.append((j,tag,n,score,len(names),allocation(f,names),*stats(f.meter),digest))
    table(dest/"s35-positive-fixtures.tsv","id panel n score names allocations "+MEASURES+" digest",report)


def junction(k, mode, wrapped):
    # Both orientations of the banned pair. Constrain the endpoints so
    # the ordinary group has k-3 branches (k-2 in the unbanned case).
    u,tips = [],[]
    must = set()
    for j in range(k):
        start = len(tips)
        if j==0:
            tips.extend(["GG","TT","AG"] if wrapped else ["GG"])
        elif j==1:
            tips.append("GG")
        elif wrapped:
            tips.extend(["AA","CC"]*(1+j%2))
            if j%2:
                must.update([3<<start,12<<start])
        else:
            tips.append("AA")
        m = ((1<<len(tips))-1)^((1<<start)-1)
        if m.bit_count()>1:
            must.add(m)
        u.append(m)
    ua = 1<<len(tips)
    must.add(ua-1)
    pairs = []
    if mode&1:
        pairs.append((u[0],u[1]))
    if mode&2:
        pairs.append((u[2],ua))
    if mode==3:
        pairs.append((u[1],u[2]))
    cell = Cell(ua,frozenset(must),frozenset(pairs))
    return cell,["".join(v) for v in zip("AT",*tips,strict=True)]


def spectrum(solver, all_names):
    charge = Counter()
    physical = {}
    for value,group in solver.solve():
        charge[value] += group.count
        if all_names:
            for i in range(group.count):
                t = group.unrank(i)
                check(t not in physical and group.rank(t)==i,"junction rank")
                physical[t] = value
    return charge,physical


def controls(dest):
    records = []
    for wrapped in (False,True):
        for k in (4,5,6,7,8,9):
            for mode in range(4):
                cell,cols = junction(k,mode,wrapped)
                n = len(cols[0])-1
                check(cell.count>0,"empty base")
                expand = k<=6
                def run(solver):
                    return spectrum(solver,expand)
                meter,old = Counter(),Counter()
                prior,names = run(LocalFilter(n,cell,cols,old,1_000_000,10))
                hist,same = run(Wide(n,cell,cols,meter,1_000_000,force=True))
                check(hist==prior and same==names and sum(hist.values())==cell.count,"junction charges")
                for t,value in names.items():
                    check(tuple(replay(c[0],c[1:],t) for c in cols)==value,"literal price")
                    check(cell.required<=set(t) and not cell.bans.intersection(t),"wrong cell")
                digest = sha256(repr(sorted(hist.items())).encode()).hexdigest()
                records.append((int(wrapped),k,n,mode,len(hist),cell.count,len(names),old["joins"],
                                *stats(meter),digest))
    table(dest/"s35-positive-junctions.tsv","clusters degree n bans costs names physical prior_joins "+
          MEASURES+" spectrum_sha256",records)


def copies(k,r,n):
    h = n-k-r
    ua = "A"*k
    tips = [ua]*h+["A"*i+"C"+"A"*(k-1-i) for i in range(k)]+["C"*k]*r
    if k==2:
        count = 2*double(r)*double(h+1)*(2*h+2*r-1)
    else:
        count = k*double(r)*double(h+k)
    return ua,tips,2*k-1,count


def ordered(k,n):
    ua,*tips = data([0]*k,copies=k+1,extras=[(0,"A")]*(n-2-3*k)+
                     [(i,"C") for i in range(1,k+1)])
    signed = Signed([ua,*tips],0)
    return ua,tips,signed.score,signed.calculate()[0]


def verify_tree(ua,tips,tree):
    # Traverse clades by increasing integer mask. Maintain the child
    # with each least bit, so even long spines need no recursive scan.
    edges = {}
    for j,word in enumerate(tips):
        edges[1<<j] = 1<<j,[{x} for x in word]
    steps = 0
    for m in tree:
        x,a = edges.pop(m&-m)
        rest = m^x
        y,b = edges.pop(rest&-rest)
        check(not x&y and x|y==m,"wrong binary join")
        steps += sum(not l&r for l,r in zip(a,b,strict=True))
        edges[m&-m] = m,[l&r or l|r for l,r in zip(a,b,strict=True)]
    ((mask,root),) = edges.values()
    check(mask==(1<<len(tips))-1,"lost physical leaf")
    return steps+sum(x not in y for x,y in zip(ua,root,strict=True))


def large(dest):
    cases = []
    for n in (16,32,64,128,256,512,1024):
        for k,r in ((2,2),(2,3),(3,2),(4,2)):
            cases.append(("crossed",k,r,n))
        for k in range(1,5):
            if n-2*k>=11:
                cases.append(("marker",k,0,n))
    records = []
    clock = []
    for group,k,r,n in cases:
        ua,tips,score,count = copies(k,r,n) if r else ordered(k,n)
        reject(Limit,Previous,ua,tips)
        tic = process_time_ns()
        g = Excess(ua,tips)
        tock = process_time_ns()
        check((score,count)==(g.score,g.count) and g.meter["wide"],"wrong family")
        probes = sorted({0,count//2,count-1}) if n<=128 or n==1024 else [count//2]
        stamp = sha256()
        for i in probes:
            name = g.unrank(i)
            check(g.rank(name)==i and verify_tree(ua,tips,name)==score,"wide name")
            stamp.update((str(name)+"\n").encode())
        clock.append((group,k,r,n,tock-tic,process_time_ns()-tock))
        records.append((group,k,r,n,len(ua),score,count,len(str(count)),len(g.allocations),
                        len(probes),*stats(g.meter),stamp.hexdigest()))
        print(group,k,r,n,g.meter["joins"],flush=True)
    table(dest/"s35-positive-large.tsv","panel k r n width score count digits allocations probes "+
          MEASURES+" sample_sha256",records)
    table(dest/"s35-positive-time.tsv","panel k r n build_ns access_and_score_ns",clock)


def blocked(dest):
    records = []
    for label,k,n,params in (("exceptions",4,32,dict(exceptions=4)),
                             ("degree",6,32,{}),
                             ("tiny",2,32,dict(budget=100)),
                             ("budget",5,64,{})):
        ua,tips,score,count = ordered(k,n)
        try:
            Excess(ua,tips,**params)
        except Limit as e:
            records.append((label,k,n,n-2*k,k+1,params.get("budget",1000000),str(e),score,count))
        else:
            raise ValueError("unrefused guard")
    table(dest/"s35-positive-refusals.tsv","test k n degree exceptional budget reason score reference_count",
          records)


if __name__=="__main__":
    p = ArgumentParser()
    p.add_argument("out",type=Path)
    p.add_argument("jobs",nargs="*",choices=["small","controls","large","blocked"])
    cli = p.parse_args()
    for job in cli.jobs:
        print(job,flush=True)
        globals()[job](cli.out)
