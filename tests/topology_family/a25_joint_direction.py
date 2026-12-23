"""Find physical collisions of the compressed triple, then test tariff responses."""
from collections import Counter
from pathlib import Path
from random import Random

from a15_d2_report import table
from a20_d2_once import setup
from a24_d2_verify import packed
from a24_joint_witness import build, evaluate
from a25_joint_minor import secondary
from a25_joint_profile import check, source


def roots(data):
    row, stages = source(data,3)
    marks = [stages[j-1]['mark'][1:] for j in (3,4,7)]
    parent = stages[0]['mark'][0]
    n, _, grants = setup(row)[parent]
    return n,grants,marks


def candidate(data):
    """Split a color into a requested number of separate pieces.

    The third minority is contained in the second. Keep it together
    when making the second mark's partition, then refine within that.
    Reject a proposal unless all three actual scores match.
    """
    n, grants, marks = roots(data)
    rng = Random(347)
    full = (1 << (n+1))-1
    minority = [min(m,key=int.bit_count) for m in marks]
    def leaves(mask):
        return [1 << i for i in range(n+1) if mask >> i & 1]
    def compatible(x,y):
        return not x & y or not x & ~y or not y & ~x
    def oriented(x):
        return full ^ x if x >> n else x
    a,b,d = minority
    check(not d & ~b and not a & b,'changed chain')
    wanted = [(3,2,2),(2,2,3),(4,2,2),(3,2,3),(2,3,2)]
    found = {}
    for trial in range(500):
        scores = wanted[trial%len(wanted)]
        if scores in found:
            continue
        i,j,k = scores
        fixed = {oriented(mask ^ sum(rng.sample(leaves(allowed), cost-1)))
                 for mask,allowed,cost in ((a,a,i),(b,b^d,j),(d,d,k))}
        chosen = set(fixed)
        paid = 0
        for cut in chosen:
            paid |= grants.get(cut,0)
        queue = sorted(grants,key=lambda u: (-grants[u].bit_count(),rng.random()))
        for x in queue:
            if x in {oriented(z) for z in minority}:
                continue
            if paid.bit_count() >= 16:
                break
            if all(compatible(x,y) for y in chosen):
                chosen.add(x)
                paid |= grants[x]
        if paid.bit_count() != 16:
            continue
        tree = build(n, chosen, rng)
        actual, costs = evaluate(n,tree,marks,grants)
        if costs == scores and actual.bit_count() == 16:
            found[costs] = tree
            if len(found)==len(wanted):
                break
    return found


def run(data, out):
    n,grants,marks = roots(data)
    chart = packed(out/'3-347-2-121-0.json')
    found = candidate(data)
    check(set(found)=={(3,2,2),(2,2,3),(4,2,2),(3,2,3),(2,3,2)},'missing physical witness')
    rows = []
    for costs, tree in sorted(found.items()):
        paid, observed = evaluate(n, tree, marks, grants)
        check(costs == observed and paid.bit_count() == 16 and chart[16,*costs] > 0,
              'invalid physical response')
        rows.append((16,*costs,hex(paid),str(tree).replace(' ','')))
    table(out/'d2-witness.tsv','primary f3 f4 f7 paid tree',rows)
    # The compressed observation includes clipped scores and total paid.
    # Enumerate its conditional support on each original credit fiber.
    # These are physical resolutions of the relaxation, before any cuts.
    row, _ = source(data,3)
    small = secondary(data,3,out)[-1]
    profiles, tariffs = [], []
    for c in (23,29,30):
        for p in (1,2):
            mass = Counter()
            for (u,i,j,t),v in chart.items():
                if min(i,j,t)<2 or i+2*j+t-8 != p:
                    continue
                count = sum(w for (a,k),w in small.items() if a+u==c)
                mass[i-2,j-2,t-2] += v*count*row['factor']
            exact = {(i,j,p-i-2*j) for i in range(p+1) for j in range(p//2+1)
                     if i+2*j<=p}
            check(set(mass)==exact and min(mass.values())>0,'missing directional cell')
            for (i,j,t),v in sorted(mass.items()):
                profiles.append((c,p,i,j,t,v))
            for a,b,d in [(1,2,1),(1,3,2),(2,3,1),(2,1,2),(1,2,3),(1,3,1)]:
                cost = {q:a*q[0]+b*q[1]+d*q[2] for q in exact}
                common = min(cost.values())
                separate = sum(w*min(q[j] for q in exact) for j,w in enumerate((a,b,d)))
                check(not separate and common == (min(a,d) if p==1 else min(2*a,b,2*d)),
                      'unexpected support function')
                winners = [q for q in sorted(exact) if cost[q]==common]
                tariffs.append((c,p,a,b,d,separate,common,
                                ','.join(''.join(map(str,q)) for q in winners),
                                sum(mass[q] for q in winners)))
    table(out/'d2-profiles.tsv','credit paid excess3 excess4 excess7 mass',profiles)
    table(out/'d2-tariffs.tsv','credit paid a b d independent simultaneous vectors tied_volume',tariffs)
    print('verified',len(rows),'witnesses,',len(profiles),'profiles,',len(tariffs),'tariff samples')


if __name__ == '__main__':
    import sys
    run(*map(Path,sys.argv[1:3]))
