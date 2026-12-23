"""Check signed conditional marginals against every named tree on six leaves."""
from collections import Counter
from random import Random

from a19_repack import check
from a22_signed import product
from a23_guards import evaluate
from a24_volume import margins
from b21_distance_literal import trees, clades


def small():
    rng = Random(2473)
    all_sets = [clades(t)[1]-{63} for t in trees(range(6))]
    options = sorted(set.union(*all_sets))
    check(len(all_sets)==945 and len(options)==56,'tiny population')
    visits = 0
    for i in range(96):
        need = frozenset(rng.sample(sorted(rng.choice(all_sets)),i%3))
        ban = frozenset(rng.sample(options, i%11))-need
        live = [s for s in all_sets if need<=s and not ban&s]
        expr = {(need,ban):1}
        for j in range(3):
            batch = frozenset(rng.sample(options,2+rng.randrange(10)))-need-ban
            if not batch:
                continue
            expr = product(expr,{(need,ban):1,(need,ban|batch):-1})
            live = [s for s in live if s & batch]
            truth = {frozenset(s) for s in live}
            for tree in all_sets:
                check(evaluate(expr,tree) == (frozenset(tree) in truth),'invalid indicator')
            weights = margins(expr,options,len(live),n=6)
            direct = Counter(x for s in live for x in s)
            check(all(v==direct[x] for x,v in weights.items()),'conditional count')
            visits+=1
    print('verified',visits,'signed covers,',945*visits,'tree memberships and',len(options)*visits,'marginals')


if __name__ == '__main__':
    small()
