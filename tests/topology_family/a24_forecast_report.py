"""Combine complete signed roots, with separate accounting for each matched control."""
from argparse import ArgumentParser
from pathlib import Path
from statistics import median
from a19_repack import ARCHIVES, check, records, table
from a21_forecast import key
from a19_repack_rows import CAP, DEN, parse_terms
from a24_forecast_lp import population,order
from a24_forecast_search import ARMS, CPU, RESULTS
from a24_forecast_bank import PRICES


def report(run,data,primary):
    panel = population(data)
    sequence = order(panel)
    top = set(sequence[:96])
    def mass(keys):
        return sum(panel[k][-1] for k in keys)
    def both(prefix,fields=None):
        return [r for lo in (1,49) for r in records(run/f"{prefix}-{lo}.tsv",fields)]
    def total(rows,*fields):
        return (sum(int(r[f]) for r in rows) for f in fields)
    def address(r):
        n = int(r["rank"])
        k = key(r)
        check(n>0 and sequence[n-1]==k,"mismatched effective rank")
        return k

    lp = both("lp")
    check(len(lp)==96 and {address(r) for r in lp}==top,"missing LP")
    pairs = {key(r) for r in lp if r["status"]=="pairs"}
    triple = {key(r) for r in lp if r["status"]=="triple1"}
    check(all(r["status"] in ("pairs","triple1","empty","limit") for r in lp),"missing endpoint")
    survivors = top-(pairs|triple)
    search = both("search",RESULTS.split())
    clocks = both("cpu",CPU.split())
    check([(r["arm"],r["rank"]) for r in search]==[(r["arm"],r["rank"]) for r in clocks],
          "missing CPU ledger")
    closed,stats,cpu = {},[],[]
    def elapsed(r):
        return int(r["search_ns"])+int(r["packing_ns"])
    plain_cpu = {r["rank"]:elapsed(r) for r in clocks if r["arm"]=="plain"}
    for arm in ARMS:
        rows = [r for r in search if r["arm"]==arm]
        costs = [r for r in clocks if r["arm"]==arm]
        check(len(rows)==len(survivors) and {address(r) for r in rows}==survivors,"missing arm")
        closed[arm] = wins = {key(r) for r in rows if r["closed"]=="1"}
        proof = [r for r in rows if key(r) in wins]
        stats.append((arm,len(rows),len(wins),len(wins-closed["plain"]),len(closed["plain"]-wins),
                      *total(rows,"nodes","pivots","binary","ternary","by_circuit"),
                      *total(proof,"by_circuit"),mass(survivors-wins)))
        relative = [elapsed(r)/plain_cpu[r["rank"]] for r in costs]
        cpu.append((arm,*total(costs,"search_ns","packing_ns","verify_ns"),
                    f"{median(relative):.5f}",sum(q<1 for q in relative)))
    table(run/"d10-forecast-comparison.tsv","arm roots closed added missed nodes pivots "
          "binary ternary by_circuit in_proofs remaining",stats)
    table(run/"d10-forecast-timing.tsv","arm search_ns packing_ns verify_ns median_ratio faster",cpu)
    table(run/"d10-forecast-lp.tsv","roots pairs triples empty tests solves pivots comparisons new_edges",
          [(96,len(pairs),len(triple),sum(r["status"]=="empty" for r in lp),
            *total(lp,"tests","solves","pivots","comparisons","new_edges"))])
    disagreements = [(n,*k,*(int(k in closed[a]) for a in ARMS)) for n,k in enumerate(sequence[:96],1)
                     if len({k in closed[a] for a in ARMS})>1]
    table(run/"d10-forecast-disagreements.tsv","rank box piece path plain binary mixed",disagreements)
    table(run/"primary-excluded.tsv","box piece path",sorted(pairs|triple|set.union(*closed.values())))
    credits = []
    for r in both("steps"):
        arm = r["arm"]
        n = int(r["rank"])
        num,bonus = int(r["numerator"]),int(r["bonus"])
        if key(r) in closed[arm] and num<=CAP*DEN<num+bonus:
            prime3 = sum(int(t.split(",")[1]) for t in r["circuits"].split(";") if t.startswith("3,"))
            credits.append((n,arm,r["branch"],num,bonus-prime3,prime3,num+bonus))
    table(run/"d10-forecast-debits.tsv","rank arm branch price binary ternary final",credits)
    if primary:
        return
    extended = both("extended",RESULTS.split())
    extra = {address(r) for r in extended if r["arm"]=="mixed"}
    extra_wins = {address(r) for r in extended if r["arm"]=="mixed" and r["closed"]=="1"}
    check(extra<=survivors-set.union(*closed.values()),"retried winner")
    table(run/"d10-forecast-extended.tsv",RESULTS,(r.values() for r in extended))
    visited,bank = set(),set()
    work = []
    for lo,hi in ((1,384),(1437,1628)):
        rows = list(records(run/f"bank-{lo}-prices.tsv",PRICES.split()))
        check([address(r) for r in rows]==sequence[lo-1:hi],"missing or repeated transfer")
        visited.update(map(key,rows))
        strict = {key(r) for r in rows if r["strict"]=="1"}
        bank.update(strict)
        clauses = [tuple(map(int,r["clause"].split(","))) for r in records(run/f"library-{lo}.tsv")]
        # In this pinned A19 dictionary the first 6,007 prices are source rows.
        for group in ([rows[:96],rows[96:]] if lo==1 else [rows]):
            paid = {clauses[j-6007] for r in group if r["strict"]=="1"
                    for j in parse_terms(r["packing"]) if j>=6007}
            work.append((group[0]["rank"],group[-1]["rank"],len(group),
                         sum(int(r["strict"]) for r in group),*total(group,"active","pivots"),
                         sum(len(q)==2 for q in paid),sum(len(q)==3 for q in paid)))
    table(run/"d10-forecast-transfer.tsv","first last attempts closed legal pivots paid_pairs paid_triples",work)
    transfer = both("transfer",RESULTS.split())
    check((bank&top)==pairs|triple and len(transfer)==len(survivors) and
          {address(r) for r in transfer}==survivors,"different LP survivor cohort")
    wins = {key(r) for r in transfer if r["closed"]=="1"}
    other = wins^closed["mixed"]
    table(run/"d10-forecast-substitution.tsv","rank box piece path fresh transferred",
          ((n,*k,int(k in closed["mixed"]),int(k in wins))
           for n,k in enumerate(sequence[:96],1) if k in other))
    table(run/"d10-forecast-substitution-work.tsv","source roots closed nodes pivots by_circuit remaining",
          ((label,len(rows),len(group),*total(rows,"nodes","pivots","by_circuit"),mass(survivors-group))
           for label,rows,group in (("fresh",[r for r in search if r["arm"]=="mixed"],closed["mixed"]),
                                    ("transferred",transfer,wins))))
    # Post hoc support containment only. No counterfactual search time is imputed.
    gate = []
    for label in ("fresh","transferred"):
        rows = (both("steps") if label=="fresh" else
                [r for lo in (1,49) for r in records(run/f"transfer-{lo}-steps.tsv")])
        for arm in (("binary","mixed") if label=="fresh" else ("mixed",)):
            proof = closed[arm] if label=="fresh" else wins
            attempts = [(key(r),CAP*DEN-int(r["numerator"]),int(r["bonus"]))
                        for r in rows if r["arm"]==arm and int(r["numerator"])<=CAP*DEN]
            for d in (0,64,128,256,512,1024,2048):
                allowed = [(k,g,b) for k,g,b in attempts if d*g<=DEN]
                paid = [k for k,g,b in allowed if g<b]
                lost = {k for k,g,b in attempts if g<b and d*g>DEN}
                gate.append((label,arm,f"1/{d}" if d else "all",len(attempts),len(allowed),
                             len(paid),sum(k in proof for k in paid),len(proof-lost)))
    table(run/"d10-forecast-gates.tsv","menu arm max_gap opportunities eligible "
          "strict_debits debits_in_proofs retained_proofs",gate)
    summary = []
    removed = set()
    def stage(label,attempted,wins):
        fresh = wins-removed
        removed.update(wins)
        summary.append((label,len(attempted),len(wins),len(fresh),len(removed),
                        mass(fresh),mass(panel)-mass(removed)))
    stage("pairs",top,pairs)
    stage("triple",top-pairs,triple)
    stage("integer",survivors,set.union(*closed.values()))
    stage("extended",extra,extra_wins)
    stage("bank-primary",top&visited,bank&top)
    stage("bank-beyond",visited-top,bank-top)
    table(run/"transfer-extra.tsv","box piece path",sorted(wins-removed))
    stage("bank-integer",survivors,wins)
    table(run/"d10-forecast-exclusions.tsv","stage tried strict new cumulative eliminated remaining",summary)
    table(run/"excluded.tsv","box piece path",sorted(removed))
    print("verified root exclusions",len(removed),"of",len(panel),
          "effective share",mass(removed)/mass(panel),"primary share",mass(top)/mass(panel))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--primary",action="store_true")
    args = p.parse_args()
    report(args.run,args.data,args.primary)
