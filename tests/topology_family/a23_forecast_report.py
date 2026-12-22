"""Audit signed ledgers and tabulate prospective and supplemental prices separately."""
from collections import Counter
from pathlib import Path
import sys
from a19_repack import check, records, table
from a19_repack_branch import ledger
from a20_continue import excluded
from a21_forecast import key
from a21_forecast_oracle import FIELDS
from a22_forecast_grade import CASES
from a23_forecast import METHODS, views
from a23_forecast_grade import STAGES
from a23_forecast_reserve import SUMMARY
from a23_inputs import predecessor


def totals(rows,*fields):
    return tuple(sum(int(r[f]) for r in rows) for f in fields)


def prices(run,old):
    wave = ledger(run.parent/"proof",14)
    selected,secondary,_ = views(old,wave)
    ancestry = selected|secondary
    count = lambda keys:sum(wave[k][2] for k in keys)
    cost,grades,deltas = [],[],[]
    removed = set()
    for name in ("parent-pairs","control","siblings","first","siblings-first","menu","siblings-menu"):
        data = list(records(run/f"{name}-prices.tsv",FIELDS.split()))
        cost.append((name,len(data),*totals(data,"rounds","pivots","comparisons","new_edges")))
    table(run/"d10-forecast-work.tsv","stage models solves pivots comparisons new_edges",cost)
    for prefix,label,base,addresses in (("","representative","control",selected),
                                        ("siblings-","siblings","siblings",secondary)):
        pair = {key(r) for r in records(run/f"{base}.tsv") if r["strict"]=="1"}
        active = addresses.keys()-pair
        cases = {(key(r),r["method"]):r for r in records(run/f"{prefix}cases.tsv",CASES.split())}
        check(cases.keys()=={(k,m) for k in active for m in STAGES},"ungraded or foreign child")
        won = {m:{k for k in active if cases[k,m]["strict"]=="1"} for m in STAGES}
        direct = won["direct"]|won["matched"]
        pooled = won["direct-union"]
        extended = direct|won["residual-direct"]
        check(direct<=pooled<=won["union"] and won["first"]<=direct,"nonmonotone price")
        removed.update(pair|won["union"])
        for arm in STAGES:
            rows = [cases[k,arm] for k in active]
            wins = won[arm]
            grades.append((label,arm,len(active),*totals(rows,"offered","shared","dead","pair","violated"),
                           len(wins),len({ancestry[k] for k in wins}),len(wins-won["first"]),
                           len(wins-direct),len(direct-wins),len(wins-pooled),len(wins-extended),
                           count(wins),count(active-wins),count(wins-direct)))
        for k in sorted(active,key=lambda k:(ancestry[k],k)):
            deltas.append((label,ancestry[k],*k,*(int(k in won[m]) for m in STAGES)))
        print(label,"all",len(addresses),"pair",len(pair),"direct",len(direct),
              "pooled direct",len(pooled),"union",len(won["union"]),"beyond",
              sorted(ancestry[k] for k in won["union"]-direct),
              "beyond residual direct",sorted(ancestry[k] for k in won["residual-modes"]-extended))
    check(removed==excluded(run/"excluded.tsv"),"incorrect elimination list")
    check(excluded(run/"ancestor-excluded.tsv")<=removed,"missed ancestor")
    table(run/"d10-forecast-grades.tsv",
          "cohort arm eligible offered shared dead binary violated strict parents extra_first "
          "extra_direct lost_direct extra_pooled extra_three mass retained extra_mass",grades)
    table(run/"d10-forecast-comparison.tsv","cohort parent box piece path "+" ".join(STAGES),deltas)
    print("removed",len(removed),"fraction",count(removed)/count(ancestry))


def extra(run,old):
    output = []
    removed = set()
    for n in (97,385):
        rows = list(records(run/f"extra-{n}.tsv"))
        strict = {key(r) for r in rows if r["status"] in ("pairs","triple1","triple2")}
        check(strict==excluded(run/f"extra-{n}-excluded.tsv") and not strict & removed,"invalid outer set")
        removed.update(strict)
        stats = Counter(r["status"] for r in rows)
        output.append((n,len(rows),*(stats[s] for s in ("pairs","triple1","triple2","empty","limit","unknown")),
                       *totals(rows,"tests","solves","pivots","comparisons","new_edges"),
                       sum(old[k][2] for k in strict)))
    table(run/"d10-forecast-extra.tsv",
          "start roots pairs triple1 triple2 empty limit unknown support_tests solves pivots "
          "comparisons new_edges excluded_mass",output)
    table(run/"extra-excluded.tsv","box piece path",sorted(removed))
    print("outer LP",len(removed))


def reserve(run,old):
    seed = {key(r) for r in records(run/"unsplit-prices.tsv",FIELDS.split()) if r["strict"]=="1"}
    removed = seed.copy()
    output = []
    for part in ("primary","97","385"):
        rows = list(records(run/f"integer-{part}.tsv",SUMMARY.split()))
        strict = {key(r) for r in rows if r["closed"]=="1"}
        check(not strict & removed,"duplicate integer closure")
        removed.update(strict)
        direct = sum(1 for r in rows if r["closed"]=="1" and r["nodes"]=="1")
        circuit = sum(1 for r in rows if r["closed"]=="1" and int(r["by_circuit"])>0)
        output.append((part,len(rows),*totals(rows,"nodes","pivots","lifted","binary","ternary",
                       "terminals","by_circuit"),len(strict),direct,circuit,sum(old[k][2] for k in strict)))
    check(not removed & excluded(run/"extra-excluded.tsv"),"overlapping reserve")
    table(run/"d10-forecast-reserve.tsv","part attempts nodes pivots lifted binary ternary "
          "terminals circuit_terminals strict root_only with_circuit excluded_mass",output)
    table(run/"reserve-excluded.tsv","box piece path",sorted(removed))
    print("parent LP",len(seed),"integer",len(removed-seed),"reserve",len(removed))


if __name__=="__main__":
    stage,directory,data = sys.argv[1:]
    {"prices":prices,"extra":extra,"reserve":reserve}[stage](Path(directory),predecessor(Path(data)))
