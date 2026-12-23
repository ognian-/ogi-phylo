"""Small literal and adversarial checks for repeated decisions and cumulative covers."""
from collections import Counter
from itertools import product
from a19_repack import check
from a20_guards import rejects
from a23_guards import evaluate
from a23_signed import audit, volume
from a24_portfolio import restrict_to
from a25_guards import fixture
from a26_assemble import Counts, compact, overlay
from a26_focus import refine
from a26_outer import WIDTH, cover
from a26_queue import choose, next_move
from a26_work import hindsight
from b21_distance_literal import trees, clades


def check_costs():
    paths = {'a':(12,10,1,1,0),'b':(10,4,3,2,1),'c':(6,5,4,1,1)}
    mass = {k:v[0] for k,v in paths.items()}
    keys = list(paths)
    opening = {k:i for i,k in enumerate(keys)}
    check(choose('live',mass,{},opening)==['a'] and choose('batch16',mass,{},opening)==keys,
          'wrong initial action')
    check(choose('live',mass,{'a':'TLTL'},opening)==['b'],'exhausted region')
    check(choose('live',{'a':0,'b':5,'c':5},{},opening)==['b'],'stale or tied priority')
    check(next_move('switch','T',8,4)=='T' and next_move('switch','T',8,5)=='L'
          and next_move('switch','TL',8,8)=='T','wrong escalation')
    receipts = [({'box':str(i),'piece':'1','path':k,'prefix':'TLTL'[:j],'after':m},
                 Counter(pressure=1)) for i,(k,v) in enumerate(paths.items()) for j,m in enumerate(v) if j]
    dp = hindsight({(i,1,k):(m,) for i,(k,m) in enumerate(mass.items())}, receipts)
    for budget in range(13):
        best = min(sum(paths[k][i] for k,i in zip(keys,t)) for t in product(range(5),repeat=3)
                   if sum(t)<=budget)
        check(sum(mass.values())-best==dp[budget][0] and dp[budget][1]['pressure']<=budget,'wrong DP')


def check_covers():
    universe = [clades(t)[1] for t in trees(range(6))]
    a,b = frozenset({63}),frozenset()
    full = audit(a,b)
    events = [3,5,9,17,33]
    possible = [t for t in universe if t & set(events)]
    q = fixture(possible,events)
    outer,stats = cover(q,None,(a,b),set(events[:2]),False)
    check(stats[2]>WIDTH==stats[4],'did not test wide omission tail')
    for t in universe:
        check(evaluate(outer,t)==int(t in possible),'outer tail omitted or duplicated')
    pairs = frozenset({6,12,24,48})
    feasible = [t for t in possible if t & pairs]
    q = fixture(feasible,events+sorted(pairs))
    first = restrict_to((a,b),{(a,b):1},pairs)
    group = {'':((a,b),first,volume(first))}
    counts = Counts()
    for _ in range(4):
        refine(q,group)
        cells = {p:((*signs,audit(*signs),1),poly,m) for p,(signs,poly,m) in group.items()}
        other = {'':((a,b,full,1),outer,volume(outer))}
        _,_,joint,_,skips = overlay({'main':cells,'outer':other},counts)
        check(not skips,'small overlay truncated')
        for t in universe:
            expected = sum(evaluate(r[1],t) for r in group.values())*evaluate(outer,t)
            observed = sum(evaluate(r[1],t) for r in joint.values())
            check(observed==expected and observed in (0,1) and (observed or t not in feasible),
                  'escaped refinement')
    check(set(compact({'T':{},'TL':{},'TT':{},'TLT':{}}))=={'TT','TLT'},'lost incomparable prefix')
    counts.add((a,b),full)
    rejects(lambda: counts.add((a,b),full+1),'conflicting mass')


if __name__=='__main__':
    check_costs()
    check_covers()
    print('verified 945 trees at four successive cuts, work ceilings and prefix ownership')
