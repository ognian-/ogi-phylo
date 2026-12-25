"""Small crossing offers with a sharp unconstrained upper bound on this menu."""
from itertools import combinations
from pathlib import Path
import sys
from optimal import check
from b20_distance_report import records,emit
from b29_distance_report import table
from b32_distance_cross import crosses


def shortlist(out,dest):
    menu=table(out/'V-candidates.tsv')
    costs={int(r['state']):int(r['added_last'])for r in records(out/'V-costs.tsv')}
    base,={int(r['anchor_total'])for r in records(out/'V-costs.tsv')}
    # Native interactions use original axis order. The published optimum puts
    # the long family first. Infer the order rather than assuming it persists.
    raw=records(out/'V-interactions.tsv')
    a,b=sorted(('left','right'),key=lambda k:-len({r[k]for r in raw}))
    cross={(int(r[a]),int(r[b])):int(r['interaction'])for r in raw}
    major={i for i,j in cross}
    minor={j for i,j in cross}
    check(major|minor==costs.keys() and major.isdisjoint(minor)
        and len(major)*len(minor)==len(raw)==len(cross),'wrong interaction domain')
    check(all(not menu[i]['mask']&menu[j]['mask'] for i,j in cross),'shared span')
    prices=[]
    # Restrict to at most one minor, and pairwise crossing major spans.
    # Dropping the crossing constraint can only enlarge the feasible region.
    for j in [0,*sorted(minor)]:
        def value(i):
            return costs[i]+(cross[i,j]if j else 0)
        order=sorted(major,key=lambda i:(-value(i),i))
        for size in (2,4):
            take=size-bool(j)
            choices=order[:take]
            upper=sum(value(i)for i in choices)+costs.get(j,0)
            feasible=all(crosses(menu[i]['mask'],menu[k]['mask']) for i,k in combinations(choices,2))
            check(feasible,'upper unattained, need constrained search')
            mixed=sum(cross[i,j] for i in choices) if j else 0
            gain=sum(costs[i] for i in choices)+costs.get(j,0)+mixed
            check(gain==upper,'failed to attain upper')
            prices.append(dict(slots=size,minor=j,major=','.join(map(str,choices)),
                minor_choices=len(minor),major_choices=len(major),interaction=mixed,
                anchors=base,gain=gain,upper=upper,trees=base+gain,priced=0))
    for r in prices:
        peers=[z for z in prices if z['slots']==r['slots'] and bool(z['minor'])==bool(r['minor'])]
        r['best_in_class']=int(r['gain']==max(z['gain'] for z in peers))
    emit(dest/'d10-distance-shortlist.tsv',prices)


if __name__=='__main__':
    shortlist(*map(Path,sys.argv[1:]))
