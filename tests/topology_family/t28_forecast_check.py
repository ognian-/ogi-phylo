"""Enumerate six-tip winners and independently price every possible NNI neighbor."""
from collections import Counter
from functools import lru_cache
from random import Random
from types import SimpleNamespace
import numpy as np
from a13_response_junction import Fitch
from a15_founder import check
from a27_literal import excess
from b21_distance_literal import trees, clades
from t28_live_forecast import boundary, chart, projection


def literal():
    @lru_cache(None)
    def splits(tree):
        if isinstance(tree,int):
            return 1<<tree, frozenset()
        m,a = splits(tree[0])
        n,b = splits(tree[1])
        return m|n, a|b|{(m|n,tuple(sorted((m,n))))}

    pool = trees(range(6))
    cuts = [clades(t)[1] for t in pool]
    rules = [splits(t)[1] for t in pool]
    neighbors = [[j for j,T in enumerate(cuts) if len(S^T)==2] for S in cuts]
    check(len(pool)==945 and all(len(q)==8 for q in neighbors),'literal census')
    rng = Random(285381)
    edges = winners = 0
    full = frozenset.union(*rules)
    for rep in range(32):
        cols = [[rng.randrange(2+i%3) for _ in range(7)] for i in range(1+rep%8)]
        score = [sum(excess(t,c)+len(set(c))-1 for c in cols) for t in pool]
        f = Fitch([[1<<v for v in c] for c in cols])
        e = SimpleNamespace(n=6,full=63,fitch=f,tips={
            m:SimpleNamespace(profile=z) for m,z in f.leaves.items() if m})
        for menu in (full,frozenset.union(*rng.sample(rules,1+rep%13))):
            best = min(p for p,r in zip(score,rules) if r<=menu)
            win = [j for j,r in enumerate(rules) if score[j]==best and r<=menu]
            uses = Counter(q for j in win for q in rules[j])
            expect = Counter((len(rules[h]-menu),score[h]-best)
                             for j in win for h in neighbors[j])
            current = chart(e,menu,Counter())
            check(current[:3]==(best,len(win),uses),'wrong split marginals')
            hist,_ = boundary(e,menu,current,Counter())
            check(hist==expect,'wrong exterior prices')
            winners += len(win)
            edges += hist.total()
    # Frozen scores may not depend on the names assigned to the candidates.
    for n in range(1,13):
        features = [{q:rng.randrange(-3,4) for q in range(8)} for _ in range(n)]
        risks = [float(rng.randrange(3)) for _ in range(n)]
        values = [float(rng.randrange(9)) for _ in range(n)]
        out,_ = projection(features,risks,values)
        rev,_ = projection(features[::-1],risks[::-1],values[::-1])
        check(np.allclose(out,rev[::-1],rtol=0,atol=1.e-10),'order effect')
    print(f'T28 exterior exhaustive checks on 64 menus, {winners} winners, {edges} directed moves')


if __name__=='__main__':
    literal()
