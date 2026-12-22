"""Price sealed A23 menus and both pooled comparisons on exactly the same child."""
from collections import defaultdict
from fractions import Fraction
from a19_repack import check, records, table
from a19_repack_branch import ledger
from a21_forecast import key, offer_status, work
from a21_forecast_after import prior
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a22_forecast import atlas, jobs
from a22_forecast_grade import CASES
from a22_forecast_reuse import Library
from a23_forecast import load_control, orders, views, METHODS, RESIDUAL


STAGES = ("first","union","direct-union",*METHODS)


def proposals(n,locked):
    menus = {m:locked[n,m] for m in METHODS}
    prefix = menus["matched"][:16]
    check(all(menus[m][:len(prefix)]==prefix for m in RESIDUAL),"changed prefix")
    menus["first"] = prefix
    menus["direct-union"] = tuple(sorted(set(menus["direct"])|set(menus["matched"])))
    menus["union"] = tuple(sorted(set().union(*menus.values())))
    return menus


def task(item):
    n,k,region,control,first,menus,cached = item
    domain = Domain(atlas(),region)
    domain.pair_rows = decode(control["clauses"])
    point = prior(domain,control)[1]
    bank = {q:offer_status(domain,point,q) for q in menus["union"]}
    library = Library(domain,bank)
    library.add("pairs",control)
    library.add("first",first)
    output,receipts = [],[]
    if cached is not None:
        source = iter(cached)
    for stage in STAGES:
        seq = menus[stage]
        legal = frozenset(q for q in seq if bank[q][0]=="shared")
        dead = sum(bank[q][0]=="dead" for q in seq)
        pair = sum(bank[q][0]=="pair" for q in seq)
        hit = sum(bank[q][1]>0 for q in legal)
        check(len(legal)+dead+pair==len(seq),"missing slot")
        result = library.find(legal)
        cost = (0,0,0,0)
        if stage=="first":
            clauses = decode(first["clauses"])
            check({q for q in clauses if len(q)==3}==legal,"changed prefix")
            result = ("solve","first","-",Fraction(0))
            cost = work(first)
        elif result is None:
            head = (n,*k,stage)
            r = domain.solve(head,legal) if cached is None else next(source)
            domain.verify(head,legal,r)
            library.add(stage,r)
            receipts.append(tuple(r.values()))
            cost = work(r)
            result = ("solve",stage,"-",Fraction(0))
        strict,paid,discount,value,scale = library.certify(legal,result)
        kind,left,right,ratio = result
        output.append((n,*k,stage,len(seq),len(legal),dead,pair,hit,int(strict),left,kind,
                       encode(sorted(paid)),right,ratio.numerator,ratio.denominator,discount,
                       value,scale,*cost))
    if cached is not None:
        check(next(source,None) is None,"unused fit")
    status = {r[4]:r[10] for r in output}
    check(status["union"]==max(status.values()) and
          status["direct-union"]>=max(status[m] for m in ("direct","matched")) and
          status["first"]<=min(status[m] for m in ("matched",*RESIDUAL)),"nonmonotone grades")
    return receipts,output,[(n,*k,*q,kind,d) for q,(kind,d) in bank.items()]


def grade(problem,run,old,fit,workers):
    wave = ledger(run.parent/"proof",14)
    main,other,_ = views(old,wave)
    locked = orders(problem,old,run)
    excluded = set()
    for prefix,control,selection in (("","control",main),("siblings-","siblings",other)):
        controls = load_control(run,control)
        first = load_control(run,prefix+"first")
        active = {k:n for k,n in selection.items() if controls[k]["strict"]=="0"}
        check(controls.keys()==selection.keys() and first.keys()==active.keys() and
              all(int(r["parent"])==selection[k] for k,r in (controls|first).items()),
              "wrong matched prices")
        excluded.update(selection.keys()-active.keys())
        saved = defaultdict(list)
        path = run/(prefix+"menu-prices.tsv")
        if not fit:
            for r in records(path,FIELDS.split()):
                k = key(r)
                check(k in active and int(r["parent"])==active[k],"foreign menu")
                saved[k].append(r)
        jobs_in = [(n,k,wave[k],controls[k],first[k],proposals(n,locked),None if fit else saved[k])
                   for k,n in active.items()]
        history,rows,candidates = [],[],[]
        for i,(new,results,bank) in enumerate(jobs(problem,task,jobs_in,workers),1):
            history.extend(new)
            rows.extend(results)
            candidates.extend(bank)
            if results[1][10]:
                excluded.add(results[1][1:4])
            if i%10==0 or i==len(jobs_in):
                print(prefix+"priced",i,"fits",len(history),"closed",len(excluded),flush=True)
        if fit:
            table(path,FIELDS,history)
        table(run/(prefix+"cases.tsv"),CASES,rows)
        table(run/(prefix+"candidates.tsv"),"parent box piece path i j k status deficit",candidates)
    table(run/"excluded.tsv","box piece path",sorted(excluded))
