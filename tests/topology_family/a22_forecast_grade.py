"""Common menu budget, exact all-pairs closure and transfer tests for d10."""
from collections import defaultdict
from fractions import Fraction
from hashlib import sha256
from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a21_inputs import parents
from a21_forecast import LOCK_FIELDS, METHODS, key, offer_status, work
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a21_forecast_after import prior
from a22_forecast import atlas, group, jobs
from a22_forecast_reuse import Library
from a22_wave import LOCK

CHILD = ("direct","modes","mix4","mix7","rand4")
# Evaluate the primary comparison first after the common upper comparison.
ARMS = ("parent-direct","child-direct","mix4","child-modes","parent-modes",
        "mix7","rand4","parent-primal","parent-shuffle")
PROBES = ("kept4","fill28")
CAPACITY = 32
CASES = ("parent box piece path method offered shared dead pair violated strict reference type "
         "paid right num den discount margin scale solves pivots comparisons new_edges")


def read(path, population, methods, problem):
    choices = {}
    for r in records(path,LOCK_FIELDS.split()):
        n,m,rank = int(r["parent"]),r["method"],int(r["rank"])
        check(n in population and key(r)==population[n] and m in methods,"foreign offer")
        raw = tuple(r[f"event{i}"] for i in range(1,4))
        if rank==0:
            check((n,m) not in choices and raw==("-","-","-"),"bad empty offer")
            choices[n,m] = ()
            continue
        ids = tuple(map(int,raw))
        offers = choices.setdefault((n,m),[])
        check(isinstance(offers,list) and rank==len(offers)+1<=CAPACITY and
              ids not in offers and ids==tuple(sorted(set(ids))) and
              set(ids)<=problem.groups.keys(),"bad address, rank or triple")
        offers.append(ids)
    check(len(choices)==len(population)*len(methods),"incomplete offers")
    return {k:tuple(v) for k,v in choices.items()}


def fill(kept, current):
    return tuple(dict.fromkeys((*kept,*current)))[:CAPACITY]


def offers(n, before, after):
    early = before[n,"direct"]
    latest = after[n,"direct"]
    random = tuple(sorted(early,key=lambda q:(sha256(f"A22/{n}/0/{q}".encode()).digest(),q)))[:4]
    check(after[n,"mix4"]==fill(early[:4],latest) and
          after[n,"mix7"]==fill(early[:7],latest) and
          after[n,"rand4"]==fill(random,latest),"changed retention policy")
    menus = {"parent-"+m:before[n,m] for m in METHODS}
    for m in CHILD:
        menus["child-"+m if m in ("direct","modes") else m] = after[n,m]
    check(set(menus)==set(ARMS),"changed primary arms")
    menus["kept4"] = early[:4]
    menus["fill28"] = after[n,"mix4"][len(early[:4]):]
    check(not set(menus["kept4"]) & set(menus["fill28"]),"double charged offer")
    menus["union"] = tuple(sorted({q for m in ARMS for q in menus[m]}))
    return menus


def task(item):
    n,k,region,control,menus,cached = item
    domain = Domain(atlas(),region)
    domain.pair_rows = decode(control["clauses"])
    # The control point has already passed every indexed pair row in stage control.
    gap = prior(domain,control)[1]
    bank = {q:offer_status(domain,gap,q) for q in menus["union"]}
    for m in ("child-direct","child-modes"):
        check(all(bank[q][0]=="shared" and bank[q][1]>0 for q in menus[m]),
              "child refresh was not a current violated triple")
    lib = Library(domain,bank)
    lib.add("pairs",control)
    proposals,output,rows = [],[],[]
    if cached is not None:
        source = iter(cached)
    for method in ("union",*ARMS,*PROBES):
        ids = menus[method]
        valid = frozenset(q for q in ids if bank[q][0]=="shared")
        hit = sum(bank[q][1]>0 for q in valid)
        dead = sum(bank[q][0]=="dead" for q in ids)
        other = sum(bank[q][0]=="pair" for q in ids)
        check(len(valid)+dead+other==len(ids),"hidden slot")
        result = lib.find(valid)
        work_done = (0,0,0,0)
        if result is None:
            head = (n,*k,method)
            r = domain.solve(head,valid) if cached is None else next(source)
            domain.verify(head,valid,r)
            proposals.append(tuple(r.values()))
            lib.add(method,r)
            work_done = work(r)
            result = ("solve",method,"-",Fraction(0))
        strict,paid,discount,value,scale = lib.certify(valid,result)
        kind,left,right,ratio = result
        output.append((n,*k,method,len(ids),len(valid),dead,other,hit,int(strict),left,kind,
                       encode(sorted(paid)),right,ratio.numerator,ratio.denominator,discount,
                       value,scale,*work_done))
    if cached is not None:
        check(next(source,None) is None,"unused fit")
    status = {r[4]:r[10] for r in output}
    check(status["union"]>=max(status.values()) and
          status["mix4"]>=max(status[m] for m in PROBES) and
          status["child-direct"]>=status["fill28"] and status["parent-direct"]>=status["kept4"],
          "inconsistent nesting")
    rows.extend((n,*q,kind,d) for q,(kind,d) in bank.items())
    return proposals,output,rows


def grade(problem,run,old,fit,workers):
    wave = ledger(run.parent/"proof",12)
    chosen,_,_ = group(old,wave)
    controls = {int(r["parent"]):r for r in records(run/"control-prices.tsv",FIELDS.split())}
    check(controls.keys()==chosen.keys() and all(key(r)==chosen[n] for n,r in controls.items()),
          "wrong signed controls")
    eligible = {n:k for n,k in chosen.items() if controls[n]["strict"]=="0"}
    closed = set(chosen.values()) - set(eligible.values())
    modes = run.parent/"modes"
    pin(modes/"lock.tsv",LOCK)
    before = read(modes/"lock.tsv",dict(enumerate(parents(old),1)),METHODS,problem)
    after = read(modes/"after.tsv",eligible,CHILD,problem)
    saved = defaultdict(list)
    if not fit:
        for r in records(run/"menu-prices.tsv",FIELDS.split()):
            n = int(r["parent"])
            check(n in eligible and key(r)==eligible[n],"unpriced representative")
            saved[n].append(r)
    tasks = [(n,k,wave[k],controls[n],offers(n,before,after),None if fit else saved[n])
             for n,k in eligible.items()]
    history,all_rows,all_candidates = [],[],[]
    for i,(proposals,rows,candidates) in enumerate(jobs(problem,task,tasks,workers),1):
        history.extend(proposals)
        all_rows.extend(rows)
        all_candidates.extend(candidates)
        if rows[0][10]:
            closed.add(rows[0][1:4])
        if i%8==0 or i==len(tasks):
            print("priced",i,"models",len(history),"closed",len(closed),flush=True)
    if fit:
        table(run/"menu-prices.tsv",FIELDS,history)
    table(run/"cases.tsv",CASES,all_rows)
    table(run/"candidates.tsv","parent i j k status deficit",all_candidates)
    table(run/"excluded.tsv","box piece path",sorted(closed))
