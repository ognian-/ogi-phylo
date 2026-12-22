"""Re-run the same integer boxes without circuit credits on the affected proofs."""
from argparse import ArgumentParser
import csv
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_rows import Bank, CAP, Conditions, DEN, parse_terms, terms
from a20_crossprice import Atlas
from a21_forecast import key
from a21_forecast_oracle import decode, row
from a21_integral import bounds, relief
from a23_forecast import load_control
from a23_forecast_circuits import equations, replay
from a23_forecast_reserve import SUMMARY, STEPS, attempt
from a23_inputs import predecessor


def example(work,atlas,panel):
    b = atlas.b
    r = next(records(work/"integer-97-steps.tsv",STEPS.split()))
    k = key(r)
    check(r["rank"]=="261" and r["branch"]=="0","changed example address")
    clauses = decode(load_control(work,"extra-97")[k]["clauses"])
    condition = Conditions(b,*panel[k][:2])
    condition.strengthen()
    box = bounds(b,condition)
    rows = [(a,d+int(j in condition.raised)) for j,(a,d) in enumerate(b.rows)]
    rows.extend(row(atlas,q) for q in clauses)
    dual = parse_terms(r["packing"])
    eq = equations(b,rows,box,dual)
    start = relief(b,rows,box,dual)
    extra = replay(eq,r["circuits"])
    check(start==int(r["numerator"]) and extra==int(r["bonus"]) and
          start<=CAP*DEN<start+extra,"example no longer strict")
    p,charge,*ids = map(int,r["circuits"].split(","))
    check(p==2 and extra==charge and len(ids)==8,"unexpected support")
    records_out = []
    for ordinal in ids:
        j = ordinal-1
        weight,body,rhs = eq[j]
        if j>=len(dual):
            source = "endpoint"
        else:
            i = sorted(dual)[j]
            source = f"row-{i}" if i<len(b.rows) else ",".join(map(str,clauses[i-len(b.rows)]))
        records_out.append((ordinal,source,weight,charge,terms(dict(body)),rhs))
    table(work/"d10-forecast-example.tsv","ordinal source weight charge body rhs",records_out)


def compare(work,data,fit):
    old = predecessor(data)
    problem = Atlas(Bank(data))
    example(work,problem,old)
    path = work/"plain-steps.tsv"
    writer = source = None
    if fit:
        handle = path.open("w",buffering=1)
        writer = csv.writer(handle,delimiter="\t",lineterminator="\n")
        writer.writerow(STEPS.split())
    else:
        source = records(path,STEPS.split())
    results = []
    for part in ("primary","97","385"):
        prices = load_control(work,"unsplit" if part=="primary" else "extra-"+part)
        for r in records(work/f"integer-{part}.tsv",SUMMARY.split()):
            if r["closed"]=="0" or r["by_circuit"]=="0":
                continue
            k = key(r)
            plain = attempt(problem,old[k],prices[k],writer,source,False)
            check(k==plain[1:4],"foreign comparison")
            result = dict(zip(SUMMARY.split(),plain,strict=True))
            results.append((r["rank"],*k,r["nodes"],r["pivots"],r["by_circuit"],
                            result["nodes"],result["pivots"],result["closed"]))
    if fit:
        handle.close()
    else:
        check(next(source,None) is None,"unused comparison")
    table(work/"d10-forecast-plain.tsv","rank box piece path nodes pivots by_circuit "
          "plain_nodes plain_pivots plain_closed",results)
    print("affected",len(results),"plain closed",sum(r[-1] for r in results))


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("work",type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    compare(args.work,args.data,args.fit)
