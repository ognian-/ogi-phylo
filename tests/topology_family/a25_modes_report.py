"""Summarize verified outcomes on the unchanged A24 addresses and count work."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from a19_repack import check, records, table
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a24_forecast_lp import order
from a25_lift_chain import RESULT,STEPS
from a25_modes_base import BASE,WIDTH,POPULATION,panel
from a25_modes import MENU,METHODS,BUDGETS
from a25_modes_prices import PRICES,EFFECTS


def address(r):
    return int(r["box"]),int(r["piece"]),r["path"]


def report(run,data,bank=None):
    pool = panel(data)
    keys = order(pool)
    def mass(ids):
        return sum(pool[keys[i-1]][-1] for i in ids)
    baseline = {int(r["rank"]):r for r in records(run/"base.tsv",BASE.split())}
    check(set(baseline)==set(range(1,POPULATION+1)),"wrong baseline")
    def strict(source):
        return {n for n,r in source.items() if int(r["strict"])}
    old = strict(baseline)
    post = {(int(r["rank"]),int(r["case"])):r for r in records(run/"prices.tsv",PRICES.split())}
    effects = defaultdict(dict)
    for r in records(run/"effects.tsv",EFFECTS.split()):
        n = int(r["rank"])
        t = post[n,int(r["case"])]
        effects[int(r["budget"]),r["method"]][n] = {**t,**r}
    market = set(effects[0,"pool"])
    joint = strict(effects[0,"pool"])
    studies = [*((b,m) for b in BUDGETS for m in METHODS),(0,"pool")]
    # Strictly separated intervals only. For two strict prices with no weak
    # witness we cannot conclude that either is the stronger solved model.
    def beats(a,b):
        if b["witness"]=="-":
            return False
        return int(a["numerator"])*UNIT>int(a["denominator"])*cost[b["witness"]]
    # Reconstruct the multiplicity vector directly from the signed solver.
    from a19_repack_rows import Bank
    bank = bank or Bank(data)
    cost = {r["witness"]:bank.base*UNIT+sum(bank.copies[i]*x for i,x in parse_terms(r["witness"]).items())
            for r in post.values() if r["witness"]!="-"}
    scores = []
    for b,m in studies:
        arm = effects[b,m]
        ref = effects[b,"direct"] if b else arm
        closed = strict(arm)
        check(set(arm)==market and closed<=joint,"pool missed an exclusion")
        scores.append((b,m,len(arm),sum(int(r["count"]) for r in arm.values()),len(closed),mass(closed),
                       len(closed-strict(ref)),len(strict(ref)-closed),sum(int(r["improved"]) for r in arm.values()),
                       sum(beats(arm[n],ref[n]) for n in arm),sum(beats(ref[n],arm[n]) for n in arm),
                       sum(r["witness"]=="-" and not int(r["strict"]) for r in arm.values())))
    table(run/"d10-modes-outcomes.tsv","budget method addresses requested strict strict_effective extra_vs_direct "
          "lost_vs_direct improved beats_direct loses_direct unresolved",scores)
    waves = list(records(run/"chain-results.tsv",RESULT.split()))
    advanced = {int(t["rank"]) for t in waves if int(t["strict"])}
    check(old.isdisjoint(joint|advanced) and not joint&advanced,"repeat exclusion")
    for prefix,closed in (("base",old),("lift",joint),("chain",advanced)):
        observed = [address(r) for r in records(run/f"{prefix}-excluded.tsv","box piece path".split())]
        check(observed==sorted(keys[n-1] for n in closed),"foreign exclusion")
    all_closed = old|joint|advanced
    table(run/"excluded.tsv","box piece path",sorted(keys[n-1] for n in all_closed))
    table(run/"d10-modes-closures.tsv","rank box piece path effective step numerator denominator first_singletons first_bundles",
          ((n,*keys[n-1],mass({n}),r["wave"] if n in advanced else 0,r["numerator"],r["denominator"],
            *(",".join(m for m in METHODS if n in strict(effects[b,m])) or "-" for b in BUDGETS))
           for n in sorted(joint|advanced)
           for r in [effects[0,"pool"][n] if n in joint else next(q for q in waves if int(q["rank"])==n and int(q["strict"]))]))
    history = []
    for k in range(1,STEPS+1):
        rows = [r for r in waves if int(r["wave"])==k]
        history.append((k,len(rows),*(sum(int(t[f]) for t in rows) for f in ("new","recursive","positive","pivots")),
                        max((int(t["paid_depth"]) for t in rows),default=0),sum(int(t["strict"]) for t in rows)))
    table(run/"d10-modes-chain.tsv","wave solves cuts derived positive pivots deepest_paid strict",history)
    work = []
    for name,ids,rows,closed in (("first96",set(range(1,WIDTH+1)),list(baseline.values())[:WIDTH],
                                 {n for n in old if n<=WIDTH}),
                                ("next672",set(range(WIDTH+1,POPULATION+1)),list(baseline.values())[WIDTH:],
                                 {n for n in old if n>WIDTH}),
                                ("lift",market,list(post.values()),joint),
                                ("chain",{int(t["rank"]) for t in waves},waves,advanced)):
        work.append((name,len(ids),len(rows),sum(int(r["pivots"]) for r in rows),len(closed),mass(closed)))
    work.append(("union",POPULATION,sum(r[2] for r in work),sum(r[3] for r in work),len(all_closed),mass(all_closed)))
    table(run/"d10-modes-work.tsv","stage addresses solves pivots strict strict_effective",work)
    menu = list(records(run/"menu.tsv",MENU.split()))
    table(run/"d10-modes-faces.tsv","modulus violated mixed positive_exchange largest_exchange",
          ((p,len(rows),sum(int(r["mixed"]) for r in rows),sum(int(r["exchange"])>0 for r in rows),
            max(int(r["exchange"]) for r in rows)) for p in (2,3) for rows in [[r for r in menu if int(r["modulus"])==p]]))
    print("transfers",len(old),"lifts",len(joint),"further",len(advanced),"total",len(all_closed),"effective",mass(all_closed))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    args = p.parse_args()
    report(args.run,args.data)
