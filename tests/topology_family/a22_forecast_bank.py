"""Exploratory cross-address reuse of A22 sparsified proof terms."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms
from a20_crossprice import Atlas
from a20_separate import UNIT
from a21_forecast import key
from a21_forecast_oracle import Domain, FIELDS, encode, decode


def main(run,data,fit):
    wave = ledger(run.parent/"proof",12)
    bank = {q for r in records(run/"sparse.tsv") for q in decode(r["support"])}
    check(len(bank)==36,"changed sparse dictionary")
    current = [r for r in records(run/"menu-prices.tsv",FIELDS.split())
               if r["stage"]=="union" and r["strict"]=="0"]
    check(len(current)==46,"unexpected unresolved panel")
    path = run/"bank-prices.tsv"
    if not fit:
        cached = records(path,FIELDS.split())
    problem = Atlas(Bank(data))
    receipt, log, removed = [],[],[]
    for i,r in enumerate(current,1):
        parent,k = int(r["parent"]),key(r)
        domain = Domain(problem,wave[k])
        prior = decode(r["clauses"])
        domain.pair_rows = [q for q in prior if len(q)==2]
        original = {q for q in prior if len(q)==3}
        extra = bank-original
        groups = Counter(domain.classify(q) for q in extra)
        licensed = {q for q in extra if domain.classify(q)=="shared"}
        gap = domain.gaps(parse_terms(r["witness"]))
        missed = {q for q in extra if sum(gap[j] for j in q)<UNIT}
        hits = missed & licensed
        spent = (0,0,0,0)
        strict = False
        paid = set()
        if hits:
            head = (parent,*k,"bank")
            active = (original|licensed)
            trial = domain.solve(head,active) if fit else next(cached)
            strict,proof = domain.verify(head,active,trial)
            if strict:
                check(proof & licensed,"contradiction with union witness")
                paid = proof & licensed
                removed.append(k)
            receipt.append(tuple(trial.values()))
            spent = tuple(int(trial[f]) for f in ("rounds","pivots","comparisons","new_edges"))
        log.append((parent,*k,len(original),len(bank)-len(extra),groups["dead"],groups["pair"],
                    groups["joined"],len(licensed),len(missed),len(hits),int(strict),
                    encode(sorted(paid)),*spent))
        if i%5==0 or i==len(current):
            print("bank",i,"fits",len(receipt),"closed",len(removed),flush=True)
    if fit:
        table(path,FIELDS,receipt)
    else:
        check(next(cached,None) is None,"unused bank fits")
    table(run/"bank-excluded.tsv","box piece path",sorted(removed))
    table(run/"d10-forecast-bank.tsv","parent box piece path existing duplicate dead pair joined "
          "shared raw violated strict paid_new solves pivots comparisons new_edges",log)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    main(args.run,args.data,args.fit)
