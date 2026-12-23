"""Post-study controls restricted to previously validated rows at strict addresses."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check, records, table
from a19_repack_rows import parse_terms
from a25_lift_chain import LIFTS,RESULT
from a25_modes_base import Signed,writer
from a25_modes import MENU
from a25_modes_prices import groups,Model,audit

HEADER = "rank box piece path control bound eligible pivots numerator denominator strict packing witness"


def controls(run,data,fit,signed=None):
    s = signed or Signed(data)
    menu = groups(run/"menu.tsv",MENU)
    wave = groups(run/"chain.tsv",LIFTS)
    later = {int(r["rank"]) for r in records(run/"chain-results.tsv",RESULT.split()) if int(r["strict"])}
    earlier = {s.keys.index((int(r["box"]),int(r["piece"]),r["path"]))+1 for r in records(run/"lift-excluded.tsv")}
    path = run/"ablation-prices.tsv"
    if fit:
        out = writer(path,HEADER)
    else:
        source = records(path,HEADER.split())
    rows = []
    for n in sorted(earlier|later):
        s.setup(n)
        candidates = menu[n]+[r for r in wave[n] if r["id"]!="-"]
        cuts = [(tuple(parse_terms(t["body"]).items()),int(t["rhs"])) for t in candidates]
        if n in earlier:
            # Equal support sizes among non-unary premises, on the same ledger.
            scenarios = [("uniform",0,tuple(j for j,r in enumerate(candidates) if not int(r["mixed"])))]
        else:
            # Include every discovered cut up to the cap, even one first
            # discovered during a later wave. This conditions on discovery.
            depth = [int(r.get("depth",1)) for r in candidates]
            scenarios = [("depth",d,tuple(j for j,k in enumerate(depth) if k<=d)) for d in range(1,max(depth))]
        if fit:
            model = Model(s,cuts)
        for control,d,ids in scenarios:
            key = n,*s.k,control,d,len(ids)
            if fit:
                line = (*key,*model.solve(ids))
                out.writerow(line)
                r = dict(zip(HEADER.split(),line,strict=True))
            else:
                r = next(source)
                check(list(r.values())[:7]==list(map(str,key)),"wrong control")
            strict,used = audit(s,cuts,ids,r)
            rows.append((n,control,d,len(ids),len(cuts),len(used),r["pivots"],int(strict),int(r["witness"]!="-")))
    if not fit:
        check(next(source,None) is None,"extra control price")
    table(run/"d10-modes-ablation.tsv","rank control bound eligible total positive pivots strict feasible",rows)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    args = p.parse_args()
    controls(args.run,args.data,args.fit)
