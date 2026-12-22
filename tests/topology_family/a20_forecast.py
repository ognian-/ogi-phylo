"""Forecast retention before descendants are opened. No trial after wave three is read here."""
from collections import Counter
import argparse
from functools import lru_cache
from pathlib import Path
from a19_repack import ARCHIVES, check, crosses, records, table
from a19_repack_rows import Bank, Conditions, terms, parse_terms
from a19_repack_branch import ledger
from a19_repack_fit import Fit

A19 = "larch3-A19-B19.eMcgLgLA"
METHODS = ("direct", "history", "primal", "mixed", "spectral", "shuffle")
BUDGET = 4
SCALE = 10**6


def training(bank, a19, stop):
    """Count earlier positive choices by disjoint box and wave, once per parent."""
    past = []
    pool = set(bank.pair_id.values())
    for k in range(1,stop+1):
        uses = Counter()
        for r in records(a19 / "repacking" / f"trials-{k}.tsv"):
            for j in pool & parse_terms(r["packing"]).keys():
                parent = int(r["box"]), r["piece"], r["path"]
                uses[j, parent] = max(uses[j, parent], 1+int(r["strict"]))
        past.extend((p[0], j, k*v) for (j,p),v in uses.items())
    return past


def options_by_site(bank, need, ban):
    drop = bank.screen.drop(need,ban)
    options = {}
    for i in bank.multi:
        live = bank.screen.sites[i] & ~drop
        out = []
        while live:
            bit = live & -live
            out.append(bank.screen.options[bit.bit_length()-1]-need)
            live ^= bit
        options[i] = tuple(out)
    return options


@lru_cache(maxsize=16384)
def combine(a,b):
    return [s | t for s in a for t in b if all(not crosses(x,y) for x in s for y in t)]


def features(bank, cond, point):
    options = options_by_site(bank,cond.need,cond.ban)
    for (i,j), row in bank.pair_id.items():
        a,b = options[i],options[j]
        if not (a and b):
            continue
        joint = combine(a,b)
        if len(joint) == len(a)*len(b):
            continue
        # A common joint cut optional on both sites can be killed by a single ban.
        singles = frozenset.intersection(*a) | frozenset.intersection(*b)
        single = len(frozenset.intersection(*joint) - singles) if joint else 0
        direct = ((len(a)*len(b)-len(joint))*1000//(len(a)*len(b)) +
                  (2000 if not joint else 1000*min(single,1)))
        yield row, direct, max(0, SCALE-point.get(i,0)-point.get(j,0))


def normalized(v):
    scale = max(map(abs, v.values()), default=0) or 1
    return {j: (x*1000)//scale for j,x in v.items()}


def ranks(bank, past, forecasts):
    # Signed residual diffusion. Remove each parent's mean over exposed rows, then
    # propagate its centered primal score through the parent-by-pair Gram kernel.
    scores, vectors = {}, {}
    pool = sorted(bank.pair_id.values())
    for key in forecasts:
        features0 = forecasts[key]
        history = Counter()
        for box, j, amount in past:
            if box != key[0]:
                history[j] += amount
        hist = normalized(history)
        mixed = {j: d*(100+v//1000)*(1000+hist.get(j,0)) for j,d,v in features0}
        scores[key] = {"direct": {j:d for j,d,v in features0},
                       "history": history, "primal": {j:d*(100+v//1000) for j,d,v in features0},
                       "mixed": mixed}
        independent = scores[key]["primal"]
        mean = sum(independent.values())//max(1,len(independent))
        vectors[key] = normalized({j:x-mean for j,x in independent.items()})
    for key in forecasts:
        for name in ("spectral","shuffle"):
            v = vectors[key]
            z = Counter()
            for k, u in vectors.items():
                if key[0] == k[0]:
                    continue
                perm = {j:u[x] for j,x in zip(u, reversed(u))} if name == "shuffle" else u
                alpha = sum(x*perm.get(j,0) for j,x in v.items())
                for j,y in perm.items():
                    z[j] += alpha*y
            y = normalized(z)
            scores[key][name] = {j:3*x+y.get(j,0) for j,x in normalized(scores[key]["mixed"]).items()}
        yield key, {n: sorted(pool,key=lambda j:(-scores[key][n].get(j,-1), j))[:BUDGET]
                    for n in METHODS}


def forecast(bank, run, a19, wave, panel, limit, refit):
    past = training(bank, a19, min(3,wave-1) if isinstance(wave,int) else 3)
    keys = sorted(panel, key=lambda x:(-panel[x][2],x))[:limit]
    inp = run / f"inputs-{wave}.tsv"
    if refit:
        solver = Fit(bank, "trees")
        prices = []
    else:
        saved = records(inp)
    forecasts = {}
    for key in keys:
        cond = Conditions(bank,*panel[key][:2])
        if refit:
            cond.strengthen()
            cond.raised.difference_update(bank.pair_id.values())
            solver.fit(cond)
            point = {i:round(v*SCALE) for i,v in solver.point.items() if round(v*SCALE)>0}
            prices.append((*key,solver.moves,terms(point)))
        else:
            r = next(saved)
            check(tuple(map(str,key)) == tuple(r[c] for c in ("box","piece","path")), "forecast address")
            point = parse_terms(r["point"])
        forecasts[key] = list(features(bank,cond,point))
    if refit:
        table(inp,"box piece path pivots point",prices)
    else:
        check(next(saved,None) is None,"trailing forecasts")
    out = list(ranks(bank,past,forecasts))
    table(run / f"lock-{wave}.tsv", "box piece path " + " ".join(METHODS),
          ((*k,*(",".join(map(str,row[m])) for m in METHODS)) for k,row in out))
    return dict(out)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--data",type=Path,default=ARCHIVES)
    p.add_argument("--refit",action="store_true")
    args = p.parse_args()
    a19 = args.data / A19
    forecast(Bank(args.data), args.out, a19, 8, ledger(a19 / "preserve",7),96,args.refit)
