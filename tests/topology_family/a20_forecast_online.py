"""Fresh solver comparison. Each arm gets four rows before any omission question is priced."""
import argparse
import csv
from collections import Counter
from pathlib import Path
from a19_repack import ARCHIVES, check, parse, records, table
from a19_repack_rows import Bank, CAP, Conditions, terms
from a19_repack_check import verify
from a19_repack_fit import Fit
from a20_forecast import A19, METHODS, BUDGET
from a20_forecast_probe import held
from a20_forecast_score import addr, locks
from a20_forecast_verify import Certify


def matched(bank, run, a19, refit):
    header = "trial method numerator denominator strict pivots packing".split()
    output = run/"matched.tsv"
    panel = held(a19)
    certified = Certify(bank,run,"probe",False)
    policy = locks(certified,run,"probe",panel,49)
    if refit:
        solvers = {m:Fit(bank,"trees") for m in METHODS}
        handle = output.open("w",newline="")
        writer = csv.writer(handle,delimiter="\t",lineterminator="\n")
        writer.writerow(header)
    else:
        logged = records(output,header)
    # Share graph constructions. No unpurchased pair can contribute to
    # a price. The warm solver for an arm sees only that arm's prices.
    old = bank.joint
    bank.joint = {}
    counts,pivots,uses,solves,passed = (Counter() for _ in range(5))
    losses = {int(r["trial"]):r for r in records(run/"d10-forecast-losses.tsv") if r["wave"]=="probe"}
    full = {i:int(r["strict"]) for i,r in enumerate(records(run/"trials-probe.tsv"),1)}
    purchased = {key:{m:[(certified.pairs[j],j) for j in sorted(choices[m])] for m in METHODS}
                 for key,choices in policy.items()}
    for line,row in enumerate(records(run/"plan-probe.tsv"),1):
        key = addr(row)
        need,ban = panel[key][:2]
        no = parse(row["absent"])
        _,out,updated,left = bank.screen.close(need,ban|no,True)
        if out in ("cross","debit"):
            check(line not in losses and full[line],"mandatory graph decision")
            for m in METHODS:
                counts[m] += 1
            continue
        cond = Conditions(bank,updated,ban|no)
        cond.strengthen()
        plain = cond.raised
        for m in METHODS:
            raised = {j for q,j in purchased[key][m]
                      if not (set(q)&cond.paid.keys()) and all(x&cond.drop for x in old[q])}
            cond.raised = plain | raised
            if refit:
                solver = solvers[m]
                num,den,w = solver.fit(cond)
                item = (line,m,num,den,int(num>CAP*den),solver.moves,terms(w))
                writer.writerow(item)
                answer = dict(zip(header,map(str,item)))
            else:
                answer = next(logged)
            check((int(answer["trial"]),answer["method"])==(line,m),"wrong online order")
            strict = verify(bank,cond,answer,len(bank.rows))
            counts[m] += strict
            solves[m] += 1
            uses[m] += len(raised)
            pivots[m] += int(answer["pivots"])
            if line in losses:
                passed[m] += strict
                check(int(losses[line][m])==int(strict),"forecast and actual policy differ")
            else:
                check(full[line]==int(strict),"changed nonessential decision")
        if line%200==0:
            print("priced",line,counts,flush=True)
    bank.joint = old
    if refit:
        handle.close()
    else:
        check(next(logged,None) is None,"unused online prices")
    stats = {r["method"]:r for r in records(run/"d10-forecast.tsv") if r["wave"]=="probe"}
    for m in METHODS:
        expected = int(stats[m]["strict"])-len(losses)+int(stats[m]["recovered"])
        check(counts[m]==expected,"additional or missing price")
    table(run/"d10-forecast-online.tsv","method seats queries solves checks activated pivots strict necessary retained",
          ((m,len(policy)*BUDGET,line,solves[m],BUDGET*solves[m],uses[m],pivots[m],counts[m],passed[m],
            stats[m]["fraction"]) for m in METHODS))
    print("matched",counts,pivots,flush=True)


if __name__=="__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--refit",action="store_true")
    args = p.parse_args()
    matched(Bank(args.data),args.out,args.data/A19,args.refit)
