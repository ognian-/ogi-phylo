"""Use only historical support cuts in a matched-budget branch search."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_rows import Bank, Conditions, parse_terms
from a21_integral import split_box
from a23_forecast_circuits import equations
from a20_crossprice import Atlas
from a24_forecast_bank import Screen, library, PRICES
from a24_forecast_lp import population, order
from a24_forecast_search import Region, RESULTS, stream


def example(run,region):
    """Expand actual paid parity circuits under two neighboring terminal boxes."""
    rows = {r["branch"]:r for r in records(run/"transfer-1-steps.tsv") if r["rank"]=="28"}
    out = []
    for path in ("0LRLRRL","0LRLRRR"):
        box = region.box
        for i in range(1,len(path)):
            r = rows[path[:i]]
            box = split_box(box,int(r["split"]),int(r["through"]))[path[i]=="R"]
        r = rows[path]
        w = parse_terms(r["packing"])
        terms = equations(region.bank,region.rows,box,w)
        modulus,price,*ids = map(int,r["circuits"].split(","))
        check(modulus==2 and len(ids)==9,"changed example")
        keys = sorted(w)
        for tag in ids:
            weight,body,rhs = terms[tag-1]
            kind = "box"
            if tag<=len(keys):
                j = keys[tag-1]
                kind = (f"row-{j}" if j<len(region.bank.rows) else
                        ",".join(map(str,region.ids[j-len(region.bank.rows)])))
            out.append((path,price,kind,weight,",".join(f"{i}={v}" for i,v in body),rhs))
    table(run/"d10-forecast-example.tsv","branch debit source weight coefficients rhs",out)


def compare(run,data,lo,fit):
    panel = population(data)
    sequence = order(panel)
    atlas = Atlas(Bank(data))
    bank = library(atlas.b,data)
    screen = Screen(atlas,bank)
    source_lp = {int(r["rank"]):r for r in records(run/"bank-1-prices.tsv",PRICES.split())}
    writer,source = stream(run/f"transfer-{lo}-steps.tsv",fit)
    results = []
    for n in range(lo,lo+48):
        k = sequence[n-1]
        r = source_lp[n]
        if r["strict"]=="1":
            continue
        c = Conditions(atlas.b,*panel[k][0][:2])
        c.strengthen()
        legal = screen.legal(c)
        check(len(legal)==int(r["active"]),"different recipient bank")
        region = Region(atlas,n,k,c,[bank[i] for i in sorted(legal)])
        result,_ = region.attempt("mixed",31,writer,source)
        if n==28:
            example(run,region)
        results.append(result)
        print("transfer",n,result[-1],result[6],flush=True)
    if not fit:
        check(next(source,None) is None,"unused bank search node")
    table(run/f"transfer-{lo}.tsv",RESULTS,results)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("lo",type=int,choices=(1,49))
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    compare(args.run,args.data,args.lo,args.fit)
