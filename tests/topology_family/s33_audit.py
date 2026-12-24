"""Independent optimization, allocation, occurrence, support and rank checks."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path
from random import Random
from time import process_time_ns

from campaign import table
from optimal import brute, check, clades, trees
from s31_guard import fixtures
from s32_core_check import replay
from s32_cores import double
from s32_insert import masks
from s32_intersect import Intersection, Limit
from s32_intersect_check import align, forest
from s33_excess import Excess
from s33_positive import Positive
from u29_region import PUB, encode, nodes
from u30_run import rows
from u30_suffix import expand, trace
from u31_windows import Local, shuffle
from u32_blocks import Screened
from u32_center import orient
from u32_inputs import HEAD, synthetic


def via_chart(ua,tips,score,truth):
    n = len(tips)
    raw = synthetic("cross","cross",ua,tips,encode(shuffle(n,"S33/cross")))
    r = Local(dict(zip(HEAD.split(),raw,strict=True)))
    engine = Screened(r,score,216*r.quota)
    root, = engine.solve_center()
    lines,heads = trace([root])
    seen = {tuple(sorted(v[0] for v in nodes(orient(t,engine.ua)) if len(v)>1))
            for t in expand(lines,heads,engine.r.all)}
    check(root.cost==score and root.count==len(truth) and seen==truth,"centroid comparison")
    return engine.meter.total()


def reject(exception,fn,*args,**kw):
    try:
        fn(*args,**kw)
    except exception:
        return
    raise AssertionError("invalid input accepted")


def allocation(g,truth):
    costs = Counter(tuple(replay(x[0],x[1:],key)-len(set(x))+1 for x in g.columns) for key in truth)
    check(costs==g.allocations,"overlapping or incomplete allocations")
    return ",".join(".".join(map(str,k))+"="+str(v) for k,v in sorted(costs.items())) or "-"


def exhaustive(g,truth):
    check(len(truth)==g.count,"mass")
    names = set()
    for i in range(g.count):
        t = g.unrank(i)
        check(g.rank(t)==i,"rank roundtrip")
        names.add(t)
    check(names==truth,"named family")
    reject(ValueError,g.unrank,-1)
    reject(ValueError,g.unrank,g.count)
    reject(ValueError,g.rank,())
    return sha256(repr(sorted(truth)).encode()).hexdigest()


def triples(dest):
    report = []
    for z in rows(PUB/"A32-B32/s32-triples.tsv"):
        cols = [z[k] for k in "xyz"]
        a,*t = align(cols)
        f = Positive(a,t)
        best,names = brute(a,t)
        g = Excess(a,t)
        check(f.count==0 and g.floor==int(z["floor"]) and best==g.score==g.floor+1==int(z["optimum"])
              and g.count==int(z["trees"]) and g.meter["joins"]==0 and len(g.allocations)==3,
              "unpaid obstruction")
        stamp = exhaustive(g,names)
        parts = []
        for j,k in enumerate(("yz","xz","xy")):
            key = tuple(int(i==j) for i in range(3))
            check(int(z[k])==g.allocations[key],"pair mass")
            parts.append(g.allocations[key])
        # Every clade and whole-rule conditioning, including zero support.
        queries = 0
        freq = Counter()
        for key in names:
            replay(cols[0][0],cols[0][1:],key,freq)
        for xs in masks(4):
            marks = xs if len(xs)==1 else (*xs,sum(xs))
            sections = [v.section(*marks) for v in g.blocks]
            need = {x for x in names if all(m.bit_count()==1 or m in x for m in marks)}
            got = set()
            for v in sections:
                for r in range(v.count):
                    m = v.unrank(r)
                    check(v.rank(m)==r,"conditioned inverse")
                    got.add(m)
            check(got==need and len(got)==freq[xs]==sum(v.count for v in sections),"triple support")
            queries += 1
        joins = via_chart(a,t,best,names)
        report.append((z["index"],*cols,g.floor,best,g.count,*parts,allocation(g,names),
                       g.meter["products"],g.meter["joins"],joins,queries,stamp))
    check(len(report)==200,"triple coverage")
    table(dest/"s33-triples.tsv","id x y z floor score count miss_x miss_y miss_z allocations products joins center queries digest",report)


def panel(dest,times):
    data = []
    for i,(tag,n,cols) in enumerate(fixtures()):
        a,*t = align(cols)
        start = process_time_ns()
        f = Intersection(a,t)
        stop = process_time_ns()
        g = Positive(a,t)
        built = process_time_ns()
        h = Excess(a,t)
        times.append(("small",i,n,stop-start,built-stop,process_time_ns()-built))
        best,truth = brute(a,t)
        check(f.count==g.count==(len(truth) if best==f.score else 0) and f.score==g.score==h.floor
              and h.score==best,"optimization disagreement")
        stamp = exhaustive(h,truth)
        exhaustive(g,truth if g.count else set())
        freq = Counter()
        if g.count:
            for m in truth:
                replay(a[0],"".join(x[0] for x in t),m,freq)
        queries = ranked = 0
        for marks in masks(n):
            xs = marks if len(marks)==1 else (*marks,sum(marks))
            q = g.section(*xs)
            check(q.count==freq[marks],"positive support")
            queries += 1
            if q.count and (g.multistate>=2 or (queries+i)%19==0):
                for j in sorted({0,q.count//2,q.count-1}):
                    m = q.unrank(j)
                    check(m in truth and q.rank(m)==j and all(x.bit_count()==1 or x in m for x in xs),
                          "conditioned rank")
                    ranked += 1
        # Independently solve the exact paid case when the first
        # unconstrained solution need not survive the condition.
        if i%31==0 and n>=3:
            need = 3
            sub = Excess(a,t,iter((need,)))
            pool = [clades(x)[1] for x in trees(n) if need in clades(x)[1]]
            cost = {k:sum(replay(c[0],c[1:],k) for c in cols) for k in pool}
            check(sub.score==min(cost.values()),"conditioned score")
            exhaustive(sub,{k for k in pool if cost[k]==sub.score})
        cross = via_chart(a,t,best,truth) if not g.count else 0
        data.append((i,tag,n,len(cols),g.multistate,f.score,g.count,f.products,f.peak,len(f.terms),
                     g.products,g.peak,len(g.cells),queries,ranked,h.score,h.count,len(h.allocations),
                     h.meter["subsets"],h.meter["products"],h.meter["joins"],cross,
                     allocation(h,truth),stamp))
        if i%500==0:
            print("small",i,flush=True)
    check(len(data)==2137,"fixture coverage")
    table(dest/"s33-fixtures.tsv",("id group n width multistate floor at_floor signed_products signed_peak terms "+
          "positive_products positive_peak cells queries conditioned score count allocations subsets products "+
          "joins center excess digest"),data)


def stress(dest,times):
    rng = Random("S32/two-columns")
    results = []
    for old in rows(PUB/"A32-B32/s32-grids.tsv"):
        n,j = int(old["tips"]),int(old["id"])
        pairs = old["cells"].split(",")
        cells = pairs+rng.choices(pairs,k=n+1-len(pairs))
        rng.shuffle(cells)
        a,*tips = cells
        start = process_time_ns()
        f = Intersection(a,tips)
        stop = process_time_ns()
        g = Positive(a,tips)
        built = process_time_ns()
        times.append(("grid",j,n,stop-start,built-stop,0))
        check(g.count==f.count==int(old["at_floor"]) and (g.count>0)==forest(cells),"grid mass")
        count = ranks = 0
        for k in sorted({0,g.count//2,g.count-1}) if g.count else ():
            m = g.unrank(k)
            check(g.rank(m)==k and sum(replay(c[0],c[1:],m) for c in align(cells))==g.score,"price")
            freq = Counter()
            replay(a[0],"".join(t[0] for t in tips),m,freq)
            # Sample three rules in order of their mask labels.
            pairs = sorted(t for t in freq if len(t)==2)
            for x,y in (pairs[0],pairs[len(pairs)//2],pairs[-1]):
                q = g.section(x,y,x|y)
                check(q.count==f.rule(x,y)>0 and q.unrank(q.rank(m))==m,"grid rule conditioning")
                count += 1
            ranks += 1
        visits = sum(len(v.choices) for c in g.cells for v in c.plan)
        results.append((n,j,old["cells"],f.score,g.count,f.products,f.peak,len(f.terms),g.products,
                        g.peak,len(g.cells),visits,ranks,count))
        print("grid",n,j,len(g.cells),flush=True)
    table(dest/"s33-grids.tsv",("n id pairs floor at_floor signed_products signed_peak terms "+
          "positive_products positive_peak cells bases ranks conditioned"),results)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("dest",type=Path)
    folder = p.parse_args().dest
    times = []
    reject(Limit,Positive,"AA",["AC","CG","GA","GC","CG"],limit=0)
    reject(Limit,Excess,"AA",["AC","CA","CC"],classes=0)
    reject(ValueError,Positive,"A",["C","?"])
    reject(ValueError,Positive("A",["A","C"]).support,4)
    test = Excess("A",["C","C","A"],marks=iter([5]))
    check((test.score,test.count,test.unrank(0))==(2,1,(5,7)),"lost condition between layers")
    large = Positive("A",["A"]*1024)
    check(large.count==double(1024) and large.rank(large.unrank(0))==0,"high-degree junction")
    triples(folder)
    panel(folder,times)
    stress(folder,times)
    table(folder/"s33-positive-clocks.tsv","group id n signed_ns positive_ns excess_ns",times)
