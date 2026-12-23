"""Exploratory controls on unresolved first-wave sizes and nonlocal necessities."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import check,table,records
from a23_forecast_circuits import bits
from a25_modes_base import BASE,writer
from a25_modes_prices import groups,Model
from a26_modes import PRICE,order,encode
from a26_modes_base import current
from a26_lift import MENU
from a26_cover_min import ancestors,hit,Evidence,Limit,RESULT,COVER

EXTRA = "rank box piece path case step ids pivots numerator denominator strict packing witness"
SUMMARY = ("rank local donor total conditional_singles before_lo before_hi lower upper best other "
           "donor_fits delete_fits hit_fits states possible_triples")
LIMIT = 128


def remaining(ev):
    """Count surviving three-row purchases when two cannot cover this history."""
    demands = sorted((sum(1<<j for j,v in enumerate(ev.signatures) if v>>i&1)
                      for i in range(ev.n)),key=int.bit_count)
    candidates = set()
    for a in bits(demands[0]):
        for b in bits(next(q for q in demands if not q>>a&1)):
            rest = (1<<len(ev.signatures))-1
            for q in demands:
                if not (q>>a&1 or q>>b&1):
                    rest &= q
            for c in bits(rest):
                candidates.add(tuple(sorted((a,b,c))))
    return len(candidates)


def refine(run,s,fit):
    base = groups(run/"base.tsv",BASE)
    prices = groups(run/"prices.tsv",PRICE)
    menus = groups(run/"menu.tsv",MENU)
    more = groups(run/"cover-prices.tsv",COVER)
    path = run/"extra-prices.tsv"
    if fit:
        out = writer(path,EXTRA)
    else:
        source = records(path,EXTRA.split())
    summary = []
    for q in records(run/"d10-modes-minimum.tsv",RESULT.split()):
        n = int(q["rank"])
        low,high = int(q["lower"]),int(q["upper"])
        arms = {t["arm"] for t in prices[n] if int(t["strict"])}
        if "union" not in arms or (low==high and "local-all" in arms):
            continue
        s.setup(n)
        cuts,_ = ancestors(s,[(1,menus[n])],n)
        ev = Evidence(s,cuts)
        ev.add(base[n][0],())
        for t in prices[n]:
            ev.add(t,order(t["ids"]))
        for t in more[n]:
            ev.add(t,order(t["requested"]))
        local = tuple(j for j,t in enumerate(menus[n]) if t["donor"]=="0")
        paid = Counter(j for subset in ev.strong for j in subset)
        work = Counter()
        model = Model(s,cuts) if fit else None

        def test(ids,case):
            work[case] += 1
            header = (n,*s.k,case,work[case],encode(ids))
            if fit:
                raw = (*header,*model.solve(ids))
                out.writerow(raw)
                r = dict(zip(EXTRA.split(),raw,strict=True))
            else:
                r = next(source)
                check(list(r.values())[:7]==list(map(str,header)),"wrong follow-up")
            known = ev.add(r,ids)
            return int(r["strict"]) if known else -1

        # Test each nonlocal ID appearing in a previously successful price.
        # All local offers are available at zero *additional* purchase count.
        singles = []
        if "local-all" not in arms:
            for j in sorted(set(paid)-set(local)):
                if test(tuple(sorted((*local,j))),"extra")==1:
                    singles.append(j)
        # A weak point rules out every subset of its satisfaction set. A
        # strict deletion can also remove any zero-price rows in the result.
        start = ev.best()[0]
        for j in start:
            best = ev.best()[0]
            if j not in best:
                continue
            drop = tuple(u for u in best if u!=j)
            union = 0
            for u in drop:
                union |= ev.signatures[u]
            if union==(1<<ev.n)-1:
                test(drop,"delete")
        # Give previously used rows priority only when signatures tie.
        ids = sorted(range(len(cuts)),key=lambda j:(-paid[j],j))
        try:
            while True:
                upper = len(ev.best()[0])
                choice = hit([ev.signatures[j] for j in ids],(1<<ev.n)-1,-1,work)
                check(choice and low<=len(choice)<=upper,"inconsistent follow-up")
                low = len(choice)
                if low==upper or work["cover"]==LIMIT:
                    break
                chosen = tuple(sorted(ids[j] for j in choice))
                if test(chosen,"cover")<0:
                    break
        except Limit:
            pass
        best = ev.best()
        second = best[1] if len(best)>1 and len(best[1])==len(best[0]) else ()
        summary.append((n,len(local),len(cuts)-len(local),len(cuts),encode(singles),q["lower"],high,
                        low,len(best[0]),encode(best[0]),encode(second),
                        *(work[k] for k in ("extra","delete","cover","states")),
                        remaining(ev) if low==3 and low<len(best[0]) else "-"))
        print(*summary[-1],flush=True)
    table(run/"d10-modes-extra.tsv",SUMMARY,summary)
    if not fit:
        check(next(source,None) is None,"unused follow-up")


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    a = p.parse_args()
    refine(a.run,current(a.run,a.data),a.fit)
