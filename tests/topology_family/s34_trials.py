"""Independent S34 support, pricing, conditioned access and degree controls."""
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from math import prod
from pathlib import Path
from random import Random
from time import process_time_ns

from campaign import table
from optimal import brute, check
from s31_guard import fixtures
from s32_core_check import replay
from s32_cores import double
from s32_insert import masks
from s32_intersect import Intersection, Limit, mass
from s32_intersect_check import align
from s33_audit import allocation, exhaustive, reject
from s33_excess import Excess as Old
from s33_positive import Positive as Rebuild
from s34_excess import Excess
from s34_positive import Positive, SignedRanks
from u29_region import PUB
from u30_run import rows


def meter(g):
    return tuple(g.meter[k] for k in "vertices uniform variable peak masks intersections joins".split())


LOCAL = "vertices uniform variable peak masks intersections joins"


def fixtures_check(dest):
    report = []
    old = rows(PUB/"A33-B33/s33-fixtures.tsv")
    for j,((tag,n,cols),ref) in enumerate(zip(fixtures(),old,strict=True)):
        a,*tips = align(cols)
        f = Positive(a,tips)
        g = Excess(a,tips)
        best,winners = brute(a,tips)
        check(g.score==best==int(ref["score"]) and f.count==int(ref["at_floor"]) and
              g.count==len(winners) and g.ledger==Old(a,tips).ledger,"old search mismatch")
        stamp = exhaustive(g,winners)
        check(stamp==ref["digest"] and allocation(g,winners)==ref["excess"],"allocations")
        freq = Counter()
        if f.count:
            for t in winners:
                replay(a[0],"".join(x[0] for x in tips),t,freq)
        conditioned = 0
        reads = Counter()
        for k,q in enumerate(masks(n)):
            cuts = q if len(q)==1 else (*q,sum(q))
            h = f.section(*cuts)
            check(f.support(*cuts,meter=reads)==h.count==freq[q],"wrong support")
            if len(q)==2:
                second = f.section(q[0]).section(q[1],sum(q))
                check(second.count==h.count,"nonassociative condition")
            if h.count and (f.multistate>=2 or (k+j)%19==0):
                for i in sorted({0,h.count//2,h.count-1}):
                    tree = h.unrank(i)
                    check(h.rank(tree)==i and tree in winners and
                          all(x in tree or x.bit_count()==1 for x in cuts),"wrong restricted rank")
                    if len(q)==2:
                        check(second.unrank(second.rank(tree))==tree,"wrong nested rank")
                    conditioned += 1
        if j%31==0 and n>=3:
            sub,base = Excess(a,tips,iter((3,))),Old(a,tips,(3,))
            check(sub.score==base.score and sub.count==base.count,"conditioned score")
            exhaustive(sub,{base.unrank(i) for i in range(base.count)})
        if f.count and n<=5 and j%5==0:
            s = SignedRanks(Intersection(a,tips))
            named = set()
            for i in range(f.count):
                t = s.unrank(i)
                check(s.rank(t)==i,"signed inverse")
                named.add(t)
            check(named==winners,"signed membership")
        report.append((j,tag,n,f.count,k+1,conditioned,reads["hosts"],reads["units"],best,
                       g.count,ref["joins"],*meter(g),stamp))
        if j%500==0:
            print("fixtures",j,flush=True)
    table(dest/"s34-fixtures.tsv","id group n at_floor queries ranks hosts units optimum count prior "+LOCAL+
          " digest",report)


def large(dest):
    # Ancestor-first, all named copies stay distinct. Enforce each
    # clone group by marks or by heavier binary characters in the input.
    panel = [("pair",["AAACCC","AACACC"]),
             ("triangle",["AAACCC","AACACC","AACCAC"]),
             ("weighted",["AAACCC","AACACC","AAACCC"]),
             ("states",["AAACCCG","AACACCG","AACCACG"])]
    result = []
    for group,cols in panel:
        a,*tips = align(cols)
        cost,winners = brute(a,tips)
        fee = 1+cost-sum(len(set(c))-1 for c in cols)
        for n in (12,31,63,127,255,1024):
            sizes = [n//len(tips)+int(j<n%len(tips)) for j in range(len(tips))]
            masks = [(1<<k)-1<<sum(sizes[:j]) for j,k in enumerate(sizes)]
            copies = [v for v,k in zip(tips,sizes,strict=True) for _ in range(k)]
            for mode in ("marks","characters"):
                if mode=="marks":
                    ua,obs,required,add = a,copies,masks,0
                else:
                    add = fee*len(tips)
                    ua,required = a+"A"*add,[]
                    obs = [v+"".join(("C" if m>>j&1 else "A")*fee for m in masks)
                           for j,v in enumerate(copies)]
                g = Excess(ua,obs,iter(required))
                check(g.score==cost+add and g.count==len(winners)*prod(map(double,sizes)),
                      "amplification disagreement")
                check(g.meter["variable"] and g.meter["uniform"],"no live program")
                tried = sorted({0,g.count//2,g.count-1})
                for k in tried:
                    tree = g.unrank(k)
                    core = tuple(sorted(sum(1<<j for j,x in enumerate(masks) if x&m==x) for m in tree
                                        if sum(x&m==x for x in masks)>1))
                    check(core in winners and set(masks)<=set(tree) and g.rank(tree)==k,"lifted name")
                    if n<=127:
                        check(sum(replay(c[0],c[1:],tree) for c in align([ua,*obs]))==g.score,"price")
                result.append((group,n,mode,len(ua),fee,cost,len(winners),add,g.score,g.count,len(tried),*meter(g)))
            print(group,n,flush=True)
    reject(Limit,Excess,"AA",["AC","CA","CC"]*5,degree=2)
    reject(Limit,Excess,"AA",["AC","CA","CC"]*5,budget=2)
    reject(Limit,Excess,"AA",["AC","CA","CC"]*5,classes=1)
    table(dest/"s34-large.tsv","panel n mode width fee original names increase optimum count ranks "+LOCAL,result)


def probes(a,tips,g,j):
    n = len(tips)
    rng = Random(f"S34/query/{n}/{j}")
    rules = set()
    for _ in range(12):
        x,y = rng.sample(range(n),2)
        rules.add(tuple(sorted((1<<x,1<<y))))
    if g.count:
        for i in (0,g.count//2,g.count-1):
            freq = Counter()
            replay(a[0],"".join(v[0] for v in tips),g.unrank(i),freq)
            pairs = sorted(t for t in freq if len(t)==2)
            rules.update((pairs[0],pairs[len(pairs)//2],pairs[-1]))
    return sorted({(x|y,) for x,y in rules}),sorted(rules)


def grids(dest):
    results,times = [],[]
    rng = Random("S32/two-columns")
    for j,z in enumerate(rows(PUB/"A32-B32/s32-grids.tsv")):
        n = int(z["tips"])
        pairs = z["cells"].split(",")
        cells = pairs+rng.choices(pairs,k=n+1-len(pairs))
        rng.shuffle(cells)
        a,*tips = cells
        mass.cache_clear()

        def run(method,what,fn,number=1,rep=0):
            start = process_time_ns()
            answer = fn()
            times.append((j,n,method,what,rep,number,process_time_ns()-start))
            return answer

        methods = [("signed",Intersection),("rebuild",Rebuild),("local",Positive)]
        programs = {m:run(m,"build",lambda:cls(a,tips)) for m,cls in methods[j%3:]+methods[:j%3]}
        f,h,g = (programs[m] for m,_ in methods)
        check(f.count==g.count==h.count==int(z["at_floor"]),"grid mass")
        calls = 0
        meter = Counter()
        hits = 0
        stamp = sha256()
        for what,marks in zip(("clade","rule"),probes(a,tips,g,j),strict=True):
            required = [v if len(v)==1 else (*v,sum(v)) for v in marks]
            calls += len(required)
            answers = [g.support(*q,meter=meter) for q in required]
            hits += sum(v>0 for v in answers)
            stamp.update(repr((what,marks,answers)).encode())
            # The signed global refinement cache is empty for the first
            # batch. Keep it intact for an identical second batch.
            mass.cache_clear()
            for rep in (1,2):
                for m,program in programs.items():
                    values = run(m,what,lambda:[program.support(*q) for q in required],len(marks),rep)
                    check(values==answers,"query disagreement")
            for m,program in (("local",g),("rebuild",h)):
                sections = run(m,what+"-section",lambda:[program.section(*q) for q in required],len(marks))
                for q,v,b in zip(required,answers,sections,strict=True):
                    check(v==b.count,"section mass")
                    if v:
                        t = b.unrank(v//2)
                        check(b.rank(t)==v//2 and all(x in t or x.bit_count()==1 for x in q),"section")
        reads = 0
        if g.count:
            for m,program in (("local",g),("signed",SignedRanks(f))):
                if m=="signed" and n>12:
                    reject(Limit,program.unrank,0)
                    continue
                ids = sorted({0,g.count//2,g.count-1})
                names = run(m,"unrank",lambda:[program.unrank(i) for i in ids],len(ids))
                measured = run(m,"rank",lambda:[program.rank(t) for t in names],len(ids))
                check(ids==measured and all(g.unrank(g.rank(t))==t for t in names),"grid rank")
                if m=="signed":
                    reads = program.reads
        results.append((j,n,z["cells"],g.count,len(f.terms),len(g.cells),calls,hits,meter["hosts"],
                        meter["units"],reads,stamp.hexdigest()))
        print("grid",j,flush=True)
    table(dest/"s34-grids.tsv","id n cells count terms positive queries positive_answers hosts units signed_reads digest",results)
    table(dest/"s34-time.tsv","id n method operation pass calls cpu_ns",times)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("dest",type=Path)
    p.add_argument("part",choices=("fixtures","large","grids"))
    a = p.parse_args()
    dict(fixtures=fixtures_check,large=large,grids=grids)[a.part](a.dest)
