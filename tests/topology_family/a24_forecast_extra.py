"""Exploratory follow-up on disagreements and the closest still-open LPs."""
from fractions import Fraction
from a19_repack import check, records, table
from a19_repack_rows import Conditions
from a21_forecast_oracle import FIELDS, decode
from a24_forecast_search import Region, RESULTS, stream


def additional(run,atlas,screen,panel,sequence,lo,fit):
    cases = {int(r["parent"]):r for r in records(run/f"lp-{lo}-prices.tsv",FIELDS.split())}
    strict = {n for n,r in cases.items() if r["strict"]=="1"}
    plain = set(strict)
    for r in records(run/f"search-{lo}.tsv",RESULTS.split()):
        if r["closed"]=="1":
            strict.add(int(r["rank"]))
            if r["arm"]=="plain":
                plain.add(int(r["rank"]))
    def priority(n):
        r = cases[n]
        return (-Fraction(int(r["numerator"]),int(r["denominator"])),n)
    writer,source = stream(run/f"extended-{lo}-steps.tsv",fit)
    rows = []
    # Matched plain controls retain their original ordered cuts. In the
    # exploratory retry allow all relicensed A23 purchases after local rows.
    for n in sorted(strict-plain)+sorted(cases.keys()-strict,key=priority)[:5]:
        k = sequence[n-1]
        c = Conditions(atlas.b,*panel[k][0][:2])
        c.strengthen()
        ids = decode(cases[n]["clauses"])
        arm = "plain" if n in strict else "mixed"
        if arm=="mixed":
            extra = {screen.bank[i] for i in screen.legal(c)}
            ids.extend(sorted(extra-set(ids)))
        region = Region(atlas,n,k,c,ids)
        result,_ = region.attempt(arm,127,writer,source)
        print("extended",n,arm,result[-1],result[6],flush=True)
        rows.append(result)
    if not fit:
        check(next(source,None) is None,"unused supplementary tree")
    table(run/f"extended-{lo}.tsv",RESULTS,rows)
