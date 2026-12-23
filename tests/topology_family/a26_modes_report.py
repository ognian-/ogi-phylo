"""Reconcile A26 d10 signed actions, chronological forecasts and price receipts."""
from argparse import ArgumentParser
from collections import defaultdict
from fractions import Fraction
from pathlib import Path
from a19_repack import check,table,records
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a24_search import rank
from a25_modes_base import BASE
from a26_modes_base import population, ADDRESS, WIDTH
from a26_lift import DISCOVERY
from a26_modes import PRICE,DETAIL,PREDICT,MOTION,order
from a26_cover import ARMS,LIMIT
from a26_lift_chain import TRIAL,RESULT,BILL
from a26_cover_min import COVER
from a26_cover_finish import EXTRA
from a26_modes_arrivals import arrivals
from a26_lift_reserve import RESULT as TREE, BANKS

KEY = "box piece path"
STAGE = "base lift chain reserve".split()


def summation(group,name):
    return sum(int(r[name]) for r in group)


def key(r):
    return int(r["box"]),int(r["piece"]),r["path"]


def merge(run,data):
    panel = population(data)
    sequence = rank(panel)[:WIDTH]
    occupied = set()
    groups = []
    for label in STAGE:
        rows = [key(r) for r in records(run/f"{label}-excluded.tsv",KEY.split())]
        here = set(rows)
        check(rows==sorted(here) and here<=set(sequence) and not occupied&here,"bad stage join")
        groups.append(here)
        occupied.update(here)
    table(run/"excluded.tsv",ADDRESS,sorted(occupied))
    return panel,sequence,groups


def report(run,data,s):
    panel,sequence,group = merge(run,data)
    def read(name,header):
        return list(records(run/f"{name}.tsv",header.split()))
    def mass(ids):
        return sum(panel[sequence[i-1]][-1] for i in ids)
    total = sum(v[-1] for v in panel.values())
    def fraction(ids):
        return f"{mass(ids)/total:.12g}"
    def lookup(r):
        n = int(r["rank"])
        check(sequence[n-1]==key(r),"incorrect A25 key")
        return n

    base = read("base",BASE)
    prices = read("prices",PRICE)
    details = read("trajectory",DETAIL)
    steps = read("chain-prices",TRIAL)
    checks = read("cover-prices",COVER)
    extra = read("extra-prices",EXTRA)
    integer = read("reserve-results",TREE)
    chosen = [r for r in steps if not int(r["bound"])]
    controls = [r for r in steps if int(r["bound"])]
    for ledger,closed in zip((base,prices,chosen,integer),group,strict=True):
        check({sequence[lookup(r)-1] for r in ledger if int(r["strict"])}==closed,"unlicensed exclusion set")
    by_arm = defaultdict(list)
    for r,e in zip(prices,details,strict=True):
        check(all(r[k]==e[k] for k in ("rank","arm","step","strict","pivots")),"wrong event")
        by_arm[r["arm"]].append({**r,**e})
    def statuses(arm,k):
        return {int(t["rank"]) for t in by_arm[arm] if int(t["step"])<=k and int(t["strict"])}
    def intervals(records):
        lower,upper = defaultdict(Fraction),defaultdict(Fraction)
        ambiguous = set()
        for r in records:
            n = int(r["rank"])
            lower[n] = max(lower[n],Fraction(int(r["numerator"]),int(r["denominator"])))
            if r["witness"]=="-":
                ambiguous.add(n)
            else:
                x = parse_terms(r["witness"])
                upper[n] = max(upper[n],s.b.base+Fraction(sum(s.b.copies[i]*z for i,z in x.items()),UNIT))
        return lower,{n:u for n,u in upper.items() if n not in ambiguous}

    active = [a for a,(bank,m) in ARMS.items() if m!="pool"]
    pool = [a for a in ARMS if a not in active]
    arrivals(run,s.b,base,prices,details,active)
    def emit(a,k,ref):
        records = [r for r in by_arm[a] if int(r["step"])<=k]
        x,z = statuses(a,k),statuses(ref,k)
        l,u = intervals(records)
        q,t = intervals([r for r in by_arm[ref] if int(r["step"])<=k])
        check(x<=statuses("union",1),"strict result escaped the full pool")
        return (a,k,ref,len(records),summation(records,"paid"),summation(records,"imported"),
                summation(records,"visits"),summation(records,"pivots"),len(x),len(x-z),len(z-x),
                sum(l[n]>t[n] for n in l.keys()&t.keys()),sum(q[n]>u[n] for n in q.keys()&u.keys()),
                fraction(x),fraction(x-z))
    results = [emit(a,k,"efficacy") for k in (1,3,LIMIT) for a in active]
    results.extend(emit(a,1,"direct-all") for a in pool)
    table(run/"d10-modes-outcomes.tsv","arm prefix reference solves rows imported dp_visits pivots strict "
          "extra missed higher lower fraction_A25 extra_fraction_A25",results)
    observations = []
    labels = read("forecast",PREDICT)
    for a in active+["all"]:
        data1 = [r for r in labels if r["arm"]==a or a=="all"]
        valid = [r for r in data1 if int(r["positive_remaining"])>0]
        observations.append((a,len(data1),len(valid),*(summation(valid,k) for k in
            ("direct1","spectral1","direct8","spectral8")),
            *(f"{summation(valid,k)/(UNIT*max(1,len(valid))):.10g}" for k in ("regret1","regret2"))))
    table(run/"d10-modes-forecast.tsv","arm weak nonempty current1 predicted1 current8 predicted8 "
          "current_mean_regret predicted_mean_regret",observations)
    nominations = {int(r["rank"]):r for r in read("nominations",MOTION)}
    gen = read("discovery",DISCOVERY)
    geometry = []
    for box in [0,*sorted({int(t["box"]) for t in gen})]:
        rows = [t for t in gen if not box or int(t["box"])==box]
        kept = [nominations[lookup(t)] for t in rows if lookup(t) in nominations]
        joint = 0
        for t in kept:
            a = order(t["direct_missing"])
            b = order(t["spectral_missing"])
            check(len(a)==len(b),"unequal budget")
            joint += len(set(a)&set(b))
        geometry.append((box,len(rows),len(kept),*(summation(rows,k) for k in
            ("local","templates","eligible","rounded","missing")),summation(kept,"old_points"),
            sum(len(order(t["direct_missing"])) for t in kept),joint))
    table(run/"d10-modes-donors.tsv","box eligible_ranks markets local templates active rounded missing "
          "historical_points per_arm overlap",geometry)
    waves = read("chain-work",BILL)
    stages = read("chain-results",RESULT)
    counters = []
    for d in (2,3):
        work = [r for r in waves if int(r["wave"])==d]
        tree_rows = [r for r in stages if int(r["wave"])==d and r["bound"]=="0"]
        counters.append((d,len(work),len(tree_rows),*(summation(work,k) for k in ("attempted","selected","derived")),
                         *(summation(tree_rows,k) for k in ("purchased","pivots","strict"))))
    table(run/"d10-modes-depth.tsv","wave addresses solves offered selected derived priced_new pivots strict",counters)

    reserve = []
    seed = {lookup(t) for t in integer if t["bank"]=="seed" and int(t["strict"])}
    for arm in BANKS:
        tree = [r for r in integer if r["bank"]==arm]
        done = {lookup(t) for t in tree if int(t["strict"])}
        reserve.append((arm,len(tree),summation(tree,"nodes"),summation(tree,"pivots"),
                        summation(tree,"residues"),summation(tree,"paid"),len(done),len(done-seed),len(seed-done),
                        fraction(done),fraction(done-seed)))
    table(run/"d10-modes-reserve.tsv","bank addresses nodes pivots residual_nodes residue_strict "
          "closed extra_vs_seed missed_vs_seed fraction_A25 extra_fraction_A25",reserve)
    closures = []
    for n,k in enumerate(sequence,1):
        if not any(k in g for g in group):
            continue
        arms = [a for a in ARMS if n in statuses(a,LIMIT)]
        ds = [r for r in chosen if lookup(r)==n and int(r["strict"])]
        ablations = [r for r in controls if lookup(r)==n]
        feasible = [int(r["bound"]) for r in ablations if r["witness"]!="-"]
        cap = min([int(r["bound"]) for r in ablations if int(r["strict"])] or
                  [int(ds[0]["wave"]) if ds else int(bool(arms))])
        tree = [r["bank"] for r in integer if lookup(r)==n and int(r["strict"])]
        wave = "integer" if tree else int(ds[0]["wave"]) if ds else int(bool(arms))
        closures.append((n,*k,wave,
                         max(feasible,default=0),cap,",".join(arms or tree) or "-",fraction({n})))
    table(run/"d10-modes-closures.tsv","rank box piece path wave feasible_through strict_by arms fraction_A25",closures)
    work = []
    for name,rows,credit in (("transfer",base,group[0]),("adaptive",[r for r in prices if r["arm"] in active],set()),
                             ("pools",[r for r in prices if r["arm"] in pool],group[1]),
                             ("depth",chosen,group[2]),("depth-control",controls,set()),("cover-check",checks,set()),
                             ("extra",extra,set())):
        ids = {sequence.index(x)+1 for x in credit}
        work.append((name,len(rows),summation(rows,"pivots"),summation(rows,"strict"),len(ids),fraction(ids)))
    solved = {sequence.index(x)+1 for x in group[3]}
    work.append(("reserve",summation(integer,"nodes"),summation(integer,"pivots"),
                 summation(integer,"strict"),len(solved),fraction(solved)))
    closed = {r[0] for r in closures}
    work.append(("total",*(sum(r[i] for r in work) for i in (1,2,3,4)),fraction(closed)))
    table(run/"d10-modes-work.tsv","phase solves pivots strict_models distinct_credited fraction_A25",work)
    print("closures",len(closed),"A25 fraction",fraction(closed),"solves",work[-1][1],flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--merge",action="store_true")
    args = p.parse_args()
    if args.merge:
        merge(args.run,args.data)
    else:
        from a26_modes_base import current
        report(args.run,args.data,current(args.run,args.data))
