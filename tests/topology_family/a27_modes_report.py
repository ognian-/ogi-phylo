"""Aggregate new arrival losses and exact price results at fixed row or call ceilings."""
from collections import Counter,defaultdict
from fractions import Fraction
from a19_repack import check,table,records
from a19_repack_rows import CAP
from a20_separate import UNIT
from a25_modes_base import BASE
from a25_modes_prices import groups
from a26_modes import PRICE
from a26_lift_chain import RESULT as CHAIN
from a26_lift_reserve import RESULT
from a27_modes_base import ADDRESS
from a27_modes import DETAIL,FORECAST
from a27_cover import ARMS,PREDICTORS


def frac(x):
    return f"{float(x):.10g}"


def forecast(run):
    all_rows = list(records(run/"forecast.tsv",FORECAST.split()))
    detail = list(records(run/"trajectory.tsv",DETAIL.split()))
    output = []
    for t in (6,12):
        stats = defaultdict(Counter)
        losses = defaultdict(Counter)
        calls = [r for r in detail if r["arm"]=="append" and int(r["step"])<=t]
        for r in all_rows:
            if int(r["step"])>t:
                continue
            m = r["predictor"]
            stats[m]["at_risk"] += 1
            if int(r["arrivals"])==0:
                check(int(r["regret"])==0,"positive regret without an arrival")
                continue
            n = int(r["rank"])
            stats[m]["events"] += 1
            losses[m][n] += int(r["regret"])
            for k in ("top1","top8","regret","best"):
                stats[m][k] += int(r[k])
            stats[m][n] += 1
        for m in PREDICTORS:
            r = stats[m]
            check(r["at_risk"]==sum(int(c["witness"]) for c in calls if int(c["dormant"])),"censored event")
            a,b = losses[m],losses["margin"]
            macro = sum(Fraction(v,r[n]) for n,v in a.items())/UNIT/len(a)
            output.append((t,m,len(calls),sum(int(c["witness"]) for c in calls),
                           r["at_risk"],r["events"],r["top1"],r["top8"],frac(r["best"]/r["events"]/UNIT),
                           frac(r["regret"]/r["events"]/UNIT),len(a),frac(macro),
                           sum(v<b[n] for n,v in a.items()),sum(v>b[n] for n,v in a.items())))
    table(run/"d10-modes-forecast.tsv","calls_limit predictor calls weak at_risk arrivals top1 top8 "
          "mean_best mean_regret addresses mean_by_address wins_vs_margin losses_vs_margin",output)


def schedules(run,s):
    data = defaultdict(list)
    for r,p in zip(records(run/"trajectory.tsv",DETAIL.split()),records(run/"prices.tsv",PRICE.split()),strict=True):
        check((r["rank"],r["arm"],r["step"])==(p["rank"],p["arm"],p["step"]),"wrong pairing")
        n = int(r["rank"])
        if n in s.primary and int(r["local"]):
            data[n,r["arm"]].append((r,p))
    ranks = sorted(n for n,arm in data if arm=="append")
    base = groups(run/"base.tsv",BASE)
    def score(p):
        return Fraction(int(p["numerator"]),int(p["denominator"]))
    output = []
    for name,budget in (("rows",2),("rows",6),("rows",12),("calls",6),("pool",0)):
        for arm in (("local-all","union") if name=="pool" else ARMS):
            stats = Counter()
            for n in ranks:
                pay = data[n,arm]
                if name=="rows":
                    pay = [(r,p) for r,p in pay if int(r["bought"])<=budget]
                if name=="calls":
                    pay = pay[:budget]
                stats["calls"] += len(pay)
                for r,p in pay:
                    stats["pivots"] += int(r["pivots"])
                    stats["dormant"] += int(r["extra"])
                r,p = pay[-1]
                for k in ("bought","strict","improved"):
                    stats[k] += int(r[k])
                stats["gain"] += min(CAP,score(p))-score(base[n][0])
                stats["mass"] += s.panel[s.keys[n-1]][-1]*int(r["strict"])
            output.append((name,budget,arm,len(ranks),*(stats[k] for k in (
                "calls","pivots","bought","dormant","improved","strict")),frac(stats["gain"]/len(ranks)),
                frac(stats["mass"]/sum(v[-1] for v in s.panel.values()))))
    table(run/"d10-modes-schedules.tsv","unit limit arm addresses calls pivots bought dormant improved "
          "strict mean_capped_gain fraction_of_frontier",output)


def branches(run):
    output = []
    individual = []
    for file in ("seed","small","deep"):
        tables = defaultdict(list)
        for r in records(run/f"{file}-results.tsv",RESULT.split()):
            tables[r["bank"]].append(r)
            gap = Fraction(int(r["gap_num"]),int(r["gap_den"]))
            individual.append((r["rank"],r["box"],r["bank"],frac(gap),*(r[k] for k in (
                "budget","nodes","depth","pivots","lifts","strict"))))
        for k,rows in tables.items():
            output.append((k,len(rows),*(sum(int(r[field]) for r in rows) for field in
                            ("budget","nodes","pivots","terminals","residues","paid","strict"))))
    table(run/"d10-modes-branches.tsv","arm roots budget nodes pivots terminals residues paid strict",output)
    table(run/"d10-modes-integer.tsv","rank box bank gap budget nodes depth pivots lifts strict",individual)
    rows = groups(run/"chain-results.tsv",CHAIN)
    output = []
    for d in (2,3,4):
        work = [r for values in rows.values() for r in values if int(r["wave"])==d]
        output.append((d,len(work),*(sum(int(r[k]) for r in work) for k in
                      ("tried","previous","purchased","pivots","strict"))))
    table(run/"d10-modes-chain.tsv","wave calls lifts previous_positive new_positive pivots strict",output)


def merge(run,s):
    stages = {"base":set(),"lift":set(),"reserve":set()}
    labels = {}
    seen = set()
    for part in ("base","lift","chain"):
        target = stages["reserve" if part=="chain" else part]
        for r in records(run/f"{part}-excluded.tsv",ADDRESS.split()):
            k = int(r["box"]),int(r["piece"]),r["path"]
            check(k in s.panel and k not in seen,"invalid or duplicate address")
            target.add(k)
            labels[k] = part
            seen.add(k)
    for file in ("seed","small","deep"):
        for r in records(run/f"{file}-results.tsv",RESULT.split()):
            k = int(r["box"]),int(r["piece"]),r["path"]
            check(k==s.keys[int(r["rank"])-1],"foreign branch")
            if int(r["strict"]) and k not in seen:
                stages["reserve"].add(k)
                labels[k] = r["bank"]
                seen.add(k)
    table(run/"reserve-excluded.tsv",ADDRESS,sorted(stages["reserve"]))
    table(run/"excluded.tsv",ADDRESS,sorted(seen))
    total = sum(v[-1] for v in s.panel.values())
    table(run/"d10-modes-closures.tsv","rank box piece path method fraction_of_frontier",
          ((n,*k,labels[k],frac(s.panel[k][-1]/total)) for n,k in enumerate(s.keys,1) if k in seen))
    output = []
    for box in sorted({s.keys[n-1][0] for n in s.targets}|{0}):
        region = lambda k: box==0 or k[0]==box
        mass = sum(s.panel[k][-1] for k in seen if region(k))
        output.append((box or "all",sum(map(region,s.keys)),sum(region(s.keys[n-1]) for n in s.targets),
                     *(sum(map(region,subset)) for subset in stages.values()),sum(map(region,seen)),
                     sum(map(region,s.keys))-sum(map(region,seen)),frac(mass/total)))
    table(run/"d10-modes-boxes.tsv","box addresses panel base lift reserve closed open fraction_of_frontier",output)


def report(run,s):
    forecast(run)
    schedules(run,s)
    branches(run)
    merge(run,s)
