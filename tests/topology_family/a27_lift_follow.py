"""Recover integer survivors and test their active supports at the exploratory addresses."""
from a19_repack import masks,crosses
from itertools import combinations
from independent import hierarchy
from functools import lru_cache
from a19_repack import records,table,check
from a19_repack_rows import terms,CAP,DEN
from a20_separate import UNIT,verify_primal
from a21_integral import bounds,split_box
from a26_lift_reserve import BRANCH
from a27_lift_reserve import compact


def target(run,s,n):
    s.setup(n)
    b,c = s.b,s.c
    box = bounds(b,c)
    rows = [(a,d+int(j in c.raised)) for j,(a,d) in enumerate(b.rows)]
    active = [s.cuts[j] for j in sorted(s.active)]
    rows.extend(active)
    model,_ = compact(b,rows,box)
    todo = {"0":box}
    for r in records(run/"branch-prices.tsv",BRANCH.split()):
        if int(r["rank"])!=n or r["bank"]!="prior":
            continue
        p = r["branch"]
        box = todo.pop(p)
        plan = model.choose(box,False)
        check(plan[3]==int(r["numerator"]),"changed affine price")
        i = int(r["split"])
        if i:
            todo[p+"L"],todo[p+"R"] = split_box(box,i,int(r["through"]))
        elif int(r["numerator"])+int(r["bonus"])<=CAP*DEN:
            sol = model.f.h.getSolution().col_value
            candidates = {j:round(x) for j,x in zip(model.f.sites,sol,strict=True) if round(x)}
            raw = terms({i:UNIT*v for i,v in candidates.items()})
            verify_primal(b,c,raw,active)
            print(n,p,len(raw),"checked integer",flush=True)
            return raw
    raise AssertionError("no integer endpoint")


@lru_cache(None)
def options(size):
    return [s for r in range(1,size+1) for s in combinations(range(size),r)]


def soft(parts,col):
    """Minimum over all binary refinements of a mandatory hierarchy for one site.

    Entries are conditional on the state outside the stem entering that node.
    Include that stem all the way up to the fixed reference at coordinate zero.
    """
    states = sorted(set(col))
    msg = {1<<i:tuple(int(y!=x) for y in states) for i,x in enumerate(col[1:])}
    for node,kids in parts.items():
        row = [len(col)]*len(states)
        for group in options(len(states)):
            cost = len(group)-1+sum(min(msg[k][u] for u in group) for k in kids)
            for u in group:
                row[u] = min(row[u],cost)
        msg[node] = row
    return msg[(1<<(len(col)-1))-1][states.index(col[0])]


def join(s,groups):
    """Force common clades to a fixed point before branching on a smallest residual group."""
    calls = 0
    def search(groups,done):
        nonlocal calls
        calls += 1
        check(calls<=2000,"uncertified support search")
        while True:
            mask = s.atlas.kills(done)
            reduced,add = set(),0
            for g in groups:
                live = tuple(x&~done for x in g if not (x&mask))
                if not live:
                    return None
                if 0 not in live:
                    common = live[0]
                    for x in live[1:]:
                        common &= x
                    add |= common
                    reduced.add(live)
            groups = sorted(reduced,key=lambda g:(len(g),g))
            if not add:
                break
            if add&s.atlas.kills(add):
                return None
            done |= add
        if not groups:
            return done
        for x in groups[0]:
            ans = search(groups,done|x)
            if ans is not None:
                return ans
        return None
    # Retain exactly the common terms before any choices. A contradiction
    # here applies to the whole point, unlike a failed single support.
    forced = 0
    while True:
        bad,add = s.atlas.kills(forced),0
        for g in groups:
            live = [x for x in g if not x&bad]
            check(live,"inconsistent event")
            core = live[0]
            for x in live[1:]:
                core &= x
            add |= core
        if not add&~forced:
            break
        forced |= add
    return forced,search(groups,forced)


def endpoint(path,s,n,bank,point):
    """The recovered integral point must also lie in the recorded weak terminal box."""
    todo = {"0":bounds(s.b,s.c)}
    for r in records(path,BRANCH.split()):
        if int(r["rank"])!=n or r["bank"]!=bank:
            continue
        p = r["branch"]
        box = todo.pop(p)
        if int(r["split"]):
            todo[p+"L"],todo[p+"R"] = split_box(box,int(r["split"]),int(r["through"]))
        elif int(r["numerator"])+int(r["bonus"])<=CAP*DEN:
            check(all(a<=point.get(i,0)<=b for i,(a,b) in box.items()),"foreign terminal witness")
            return
    raise AssertionError("missing terminal")


def diagnose(run,s,fit):
    supports,points,comparison = [],[],[]
    for n in (264,1970):
        s.setup(n)
        b,c = s.b,s.c
        path = run/f"point-{n}.txt"
        if fit:
            path.write_text(target(run,s,n)+"\n")
        raw = path.read_text().strip()
        for j in sorted(s.active):
            s.license(len(b.rows)+j)
        point = verify_primal(b,c,raw,[s.cuts[j] for j in sorted(s.active)])
        check(all(v%UNIT==0 for v in point.values()),"fractional point")
        x = {i:v//UNIT for i,v in point.items()}
        score = b.base+sum(b.copies[i]*v for i,v in x.items())
        endpoint(run/"branch-prices.tsv",s,n,"prior",x)
        events,groups = [],{}
        for j,opts in s.atlas.groups.items():
            body,rhs = s.atlas.event(j)
            if sum(x.get(i,0)*v for i,v in body)==rhs:
                events.append(j)
                groups.setdefault(tuple(o for o in opts if not o&c.drop),j)
        forced,result = join(s,groups)
        check(result is not None and not forced&~result,"missing join")
        points.append((n,*s.k,score,terms(x)))
        for mode,mask in (("forced",forced),("selected",result)):
            support = frozenset(s.atlas.decode(mask))
            need = c.need|support
            check(not need&c.ban and not any(crosses(i,j) for i,j in combinations(need,2)),
                  "crossing or banned support")
            if mode=="selected":
                for j in events:
                    check(any(set(s.atlas.decode(o))<=need for o in s.atlas.groups[j]),"uncovered event")
            full = (1<<b.proof.n)-1
            parts = hierarchy(b.proof.n,sorted({m for m in need if m.bit_count()>1}|{full}))
            missing,too_low = [],[]
            for i in b.copies:
                value = x.get(i,0)
                displayed = any(g<=need for g in b.proof.single[i])
                minimum = soft(parts,b.proof.cols[i-1])-b.proof.floor[i]
                if value and displayed:
                    missing.append(i)
                if minimum>value:
                    too_low.append(i)
                comparison.append((n,mode,i,value,int(displayed),minimum))
            supports.append((n,*s.k,mode,len(events),len(groups),len(support),len(need),
                             ",".join(map(str,missing)) or "-",",".join(map(str,too_low)) or "-",masks(support)))
            print("support",*supports[-1][:-1],flush=True)
    table(run/"d10-modes-follow-vectors.tsv","rank box piece path score integral_excess",points)
    table(run/"d10-modes-follow-supports.tsv","rank box piece path mode tight groups clades combined "
          "positive_displayed insufficient support",supports)
    table(run/"d10-modes-follow-sites.tsv","rank mode site excess zero_displayed soft_excess",comparison)


def controls():
    """Compare with explicit binary split DP, preserving mandatory clades and the stem."""
    from itertools import product
    count = 0
    for need in ([15],[3,15],[3,12,15],[7,15]):
        parts = hierarchy(4,need)
        for col in product(range(3),repeat=5):
            @lru_cache(None)
            def binary(mask,parent):
                if mask.bit_count()==1:
                    return int(col[mask.bit_length()]!=parent)
                return min((state!=parent)+binary(sub,state)+binary(mask^sub,state)
                           for state in range(3) for sub in range(1,mask)
                           if sub&mask==sub and sub&(mask&-mask)
                           and not any(crosses(sub,x) or crosses(mask^sub,x) for x in need))
            check(soft(parts,col)==binary(15,col[0]),"incorrect soft minimum")
            count += 1
    print(count,"soft hierarchy minima checked",flush=True)
