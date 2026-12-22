"""Exploratory top-32 choices after observing a surviving child's full pair solution.

All prior receipts are premises authenticated by a21_forecast.sh and its first
stage. A verifier may reuse a previous price only with the exact paid clauses.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast import BUDGETS, LOCK_FIELDS, key, stream, work
from a21_forecast_oracle import Domain, FIELDS, decode, encode, supports
from a21_forecast_report import frac

AFTER = ("direct","modes")


def selected(atlas, lock, open_parent):
    offers = {}
    for r in records(lock,LOCK_FIELDS.split()):
        p,m = int(r["parent"]),r["method"]
        check(open_parent[p]==key(r) and m in AFTER,"foreign adaptive offer")
        event = tuple(r[f"event{i}"] for i in range(1,4))
        if r["rank"]=="0":
            check(event==("-","-","-") and (p,m) not in offers,"duplicate empty menu")
            offers[p,m] = ()
            continue
        ids = tuple(map(int,event))
        paid = offers.setdefault((p,m),[])
        check(isinstance(paid,list) and ids not in paid and ids==tuple(sorted(set(ids))) and
              set(ids)<=atlas.groups.keys() and int(r["rank"])==len(paid)+1<=max(BUDGETS),
              "bad adaptive menu")
        paid.append(ids)
    check(len(offers)==len(open_parent)*len(AFTER),"missing adaptive menu")
    return offers


def prior(domain, r):
    # Reuse an authenticated integer LP point or a price whose complete set
    # of paid triple predicates is available to this query. Unpaid clauses
    # and additional prices are irrelevant.
    if r["strict"]=="0":
        return False,domain.gaps(parse_terms(r["witness"])),r
    ids = decode(r["clauses"])
    start = len(domain.bank.rows)
    support = {ids[j-start] for j in parse_terms(r["packing"]) if j>=start}
    triples = frozenset(q for q in support if len(q)==3)
    check(triples,"unexpected binary victory")
    return True,triples,r


def run(atlas,root,fit):
    panel = ledger(root.parent/"proof",10)
    excluded = {key(r) for r in records(root/"excluded.tsv")}
    controls = {int(r["parent"]):r for r in records(root/"control-prices.tsv",FIELDS.split())
                if r["strict"]=="0"}
    population = {p:key(r) for p,r in controls.items()}
    offers = selected(atlas,root.parent/"modes/after.tsv",population)
    earlier = defaultdict(list)
    for r in records(root/"menu-prices.tsv",FIELDS.split()):
        p = int(r["parent"])
        check(key(r)==population[p],"wrong prior scope")
        earlier[p].append(r)
    direct = {m:set() for m in AFTER}
    for r in records(root/"cases.tsv"):
        if r["method"] in AFTER and r["budget"]=="32" and r["strict"]=="1":
            direct[r["method"]].add(key(r))
    costs, hits, counts = defaultdict(Counter),defaultdict(set),Counter()
    details = []
    with stream(root/"after-prices.tsv",fit) as out:
        for i,(p,k) in enumerate(population.items(),1):
            domain = Domain(atlas,panel[k])
            domain.pair_rows = decode(controls[p]["clauses"])
            baseline = prior(domain,controls[p])
            reuse = {"pairs":baseline}
            for previous in earlier[p]:
                reuse[previous["stage"]] = prior(domain,previous)
            for m in AFTER:
                label = "after-"+m
                bought = frozenset(offers[p,m])
                counts[m] += len(bought)
                for q in bought:
                    check(domain.classify(q)=="shared" and sum(baseline[1][j] for j in q)<UNIT,
                          "unlicensed or nonviolated adaptive offer")
                source = next((name for name,proof in reuse.items() if supports(proof,bought)),None)
                if source is None:
                    source = label
                    reuse[label] = domain.test(p,k,label,bought,out)
                strict,proof,r = reuse[source]
                if strict:
                    check(proof<=bought and proof,"out-of-menu price")
                    hits[m].add(k)
                cost = work(r) if label==source else (0,0,0,0)
                costs[m].update(dict(zip(("rounds","pivots","comparisons","edges"),cost)))
                details.append((p,*k,m,len(bought),source,int(strict),int(k in direct[m]),
                                int(k in excluded),*cost,encode(sorted(proof)) if strict else "-"))
            if i%10==0 or i==len(population):
                print("exploratory",i,{m:len(hits[m]) for m in AFTER},flush=True)
    table(root/"after-grade.tsv","parent box piece path method seats source strict frozen prior "
          "solves pivots comparisons new_edges paid",details)
    newly = set().union(*hits.values())-excluded
    check(newly<=set(population.values()),"foreign adaptive exclusion")
    table(root/"after-excluded.tsv","box piece path",sorted(newly))
    total = sum(v[2] for v in panel.values())
    left = total-sum(panel[k][2] for k in excluded)
    active = sum(panel[k][2] for k in population.values())
    comparison = []
    for m in AFTER:
        fresh = hits[m]-excluded
        remaining = active-sum(panel[k][2] for k in hits[m])
        whole = left-sum(panel[k][2] for k in fresh)
        comparison.append((m,len(population),counts[m],len(direct[m]),len(hits[m]),
                           len(hits[m]-direct[m]),len(direct[m]-hits[m]),len(fresh),
                           costs[m]["rounds"],costs[m]["pivots"],costs[m]["comparisons"],
                           costs[m]["edges"],frac(remaining,active),whole))
    table(root/"d10-forecast-after.tsv","method eligible seats frozen strict gained lost new_vs_union "
          "solves pivots comparisons new_edges retained_eligible whole_after_union",comparison)
    final = left - sum(panel[k][2] for k in newly)
    table(root/"d10-forecast-increment.tsv","before additional_cells remaining retained_fraction mass",
          [(len(panel)-len(excluded),len(newly),len(panel)-len(excluded)-len(newly),frac(final,left),final)])
    print("extra",len(newly),"retained",frac(final,left),flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    run(Atlas(Bank(args.data)),args.run,args.fit)
