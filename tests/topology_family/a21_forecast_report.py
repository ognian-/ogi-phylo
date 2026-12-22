"""Complete wave-ten frontier and matched forecasts on the fixed child representatives."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import parse_terms
from a21_forecast import BUDGETS, CONTROL, LOCK_FIELDS, METHODS, N, key
from a21_forecast_oracle import FIELDS, decode


def frac(n,d):
    return f"{n/d:.12g}" if d else "-"


def mutation_tests():
    from a21_forecast_oracle import supports
    from a20_separate import UNIT

    def reject(f):
        try:
            f()
        except AssertionError:
            return
        raise AssertionError("alteration accepted")

    ids = frozenset({(-2,3,7)})
    other = frozenset({(-2,3,8)})
    paid = (True,ids,None)
    feasible = (False,{-2:UNIT-1,3:0,7:0,8:1},None)
    check(supports(paid,ids|other) and not supports(paid,other),"lost paid predicate")
    check(supports(feasible,other) and not supports(feasible,ids|other),"incorrect equality boundary")
    reject(lambda: decode("-2,3,7;-2,3,7"))
    reject(lambda: decode("1,03"))
    reject(lambda: parse_terms("1=-5"))
    reject(lambda: parse_terms("1=4,1=5"))
    print("checked strict and feasible reuse, rejected four mutations",flush=True)


def report(run):
    full = ledger(run.parent/"proof",10)
    keys = list(records(run/"panel.tsv"))
    check(len(keys)==N,"missing parent")
    ledger_by_rank = {int(r["parent"]):r for r in keys}
    old = {int(r["parent"]):r for r in records(run/"control.tsv",CONTROL.split())}
    check(old.keys()=={p for p,r in ledger_by_rank.items() if int(r["children"])},
          "bad grading population")
    child = {p:key(r) for p,r in old.items()}
    check(len(set(child.values()))==len(child) and set(child.values())<=full.keys(),"foreign grade")
    mass = {p:full[k][2] for p,k in child.items()}
    total = sum(v[2] for v in full.values())
    pre = sum(mass.values())
    exterior = total-pre
    control = {p for p,r in old.items() if r["strict"]=="1"}
    eligible = set(old)-control
    after = sum(mass[p] for p in eligible)
    methods = [(m,b) for b in BUDGETS for m in METHODS]
    arms = [*methods,("union",0)]
    decisions = defaultdict(dict)
    for r in records(run/"cases.tsv"):
        p,m,b = int(r["parent"]),r["method"],int(r["budget"])
        check(key(r)==child[p] and mass[p]==int(r["mass"]),"wrong signed assessment")
        if m=="pairs":
            check(p in control,"incorrect pair attribution")
            continue
        check((m,b) in arms and p in eligible and p not in decisions[m,b],"unrecognized grade")
        decisions[m,b][p] = r
    wins = {}
    for arm in arms:
        check(decisions[arm].keys()==eligible,"missing arm")
        wins[arm] = {p for p,r in decisions[arm].items() if r["strict"]=="1"}
    reach = wins["union",0]
    check(all(wins[m,8]<=wins[m,32]<=reach for m in METHODS),"nonmonotone winners")
    excluded = {key(r) for r in records(run/"excluded.tsv")}
    check(excluded=={child[p] for p in control|reach},"unmatched excluded set")
    ranks = {}
    for r in records(run.parent/"modes/lock.tsv",LOCK_FIELDS.split()):
        p,m,rank = int(r["parent"]),r["method"],int(r["rank"])
        if rank:
            ids = tuple(int(r[f"event{i}"]) for i in range(1,4))
            ranks[p,m,ids] = rank
            ranks[p,"union",ids] = min(rank,ranks.get((p,"union",ids),rank))
    support = defaultdict(list)
    for r in records(run/"paid.tsv"):
        p,label = int(r["parent"]),r["arm"]
        method = label.rstrip("0123456789")
        used = decode(r["support"])
        end = max(ranks[p,method,q] for q in used)
        check(end<=int(label[len(method):] or max(BUDGETS)) and len(used)==int(r["size"]),
              "unsupported prefix")
        support[label].append((len(used),end))

    # Work counts refer to the proposals that were actually run, not to
    # every arm that can cite a feasible witness or a cheaper support.
    work = defaultdict(Counter)
    receipt = {}
    for path in ("control-prices.tsv","menu-prices.tsv"):
        for r in records(run/path,FIELDS.split()):
            p,stage = int(r["parent"]),r["stage"]
            check((p,stage) not in receipt and key(r)==child[p],"duplicate or renamed proposal")
            receipt[p,stage] = r
            w = work[stage]
            w.update(fits=1,solves=int(r["rounds"]),pivots=int(r["pivots"]),
                     checks=int(r["comparisons"]),added=int(r["new_edges"]))
            w["triple_rows"] += sum(len(q)==3 for q in decode(r["clauses"]))
    order = ["pairs","union"] + [f"{m}{b}" for m,b in methods]
    cols = "fits solves pivots checks added triple_rows"
    table(run/"d10-forecast-work.tsv","stage "+cols,
          ((name,*(work[name][k] for k in cols.split())) for name in order))
    out,counts,by_parent = [],[],[]
    for m,b in arms:
        cohort = list(decisions[m,b].values())
        used = wins[m,b]
        before = wins["direct",b or max(BUDGETS)]
        supplied = sum(int(r["offered"]) for r in cohort)
        shared = sum(int(r["shared"]) for r in cohort)
        violations = sum(int(r["violated"]) for r in cohort)
        dead = sum(int(r["dead"]) for r in cohort)
        pair = sum(int(r["pair"]) for r in cohort)
        check(supplied==shared+dead+pair,"unexpected surviving joint option")
        retained = sum(mass[p] for p in eligible-used)
        paid = support[f"{m}{b}" if b else "union"]
        check(len(paid)==len(used),"missing paid certificate")
        out.append((m,b,len(eligible),supplied,dead,pair,shared,violations,len(used),
                    len({child[p][0] for p in used}),len(used-before),len(before-used),
                    sum(n for n,t in paid),sum(n==1 for n,t in paid),sum(t<=8 for n,t in paid),
                    frac(retained,after),frac(retained+exterior,total)))
        counts.append((m,b,after,retained,retained+exterior))
        for p,r in decisions[m,b].items():
            reference = r["reference"]
            check((p,reference) in receipt and int(receipt[p,reference]["strict"])==int(r["strict"]),
                  "wrong price reference")
    for p,r in sorted(ledger_by_rank.items()):
        status = "empty" if p not in child else "pairs" if p in control else "union" if p in reach else "open"
        by_parent.append((p,r["box"],r["piece"],r["path"],r["children"],r["chosen"],status,
                          *(int(p in wins[a]) if p in eligible else "-" for a in methods),
                          r["mass"]))
    table(run/"d10-forecast-parents.tsv","parent box piece path children chosen status "+
          " ".join(f"{m}{b}" for m,b in methods)+" mass",by_parent)
    table(run/"d10-forecast-grades.tsv",
          "method seats eligible offered dead pair shared violated strict boxes gained_vs_direct "
          "lost_vs_direct paid_triples single_support within_eight retained_eligible retained_whole",out)
    table(run/"d10-forecast-mass.tsv","method seats eligible retained whole",counts)
    stages = []
    for name,gone in (("wave10",set()),("all_pairs",control),("union",control|reach)):
        omitted = {child[p] for p in gone}
        retained = [v for k,v in full.items() if k not in omitted]
        value = sum(v[2] for v in retained)
        stages.append((name,len(retained),len(gone),frac(value,total),max(v[3] for v in retained),value))
    table(run/"d10-forecast-frontier.tsv","stage cells excluded retained max_cells mass",stages)
    check(stages[-1][-1]==counts[-1][-1],"changed exterior mass")
    print("grading",len(old),"pair exclusions",len(control),"union gain",len(reach),
          "whole retained",stages[-1][3],flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    args = p.parse_args()
    mutation_tests()
    report(args.run)
