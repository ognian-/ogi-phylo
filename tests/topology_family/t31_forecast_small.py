"""Independent five-tip rooted NNI census and damaged-action controls."""
from collections import Counter
from itertools import product
from random import Random

from a13_response_junction import Fitch
from a15_founder import Experiment, Node, check, proper
from t18_small import families, cost
from t19_replan import literal_tree
from t24_predict import exposed
from t30_forecast_neutral import contrast
from t31_forecast import choice, decisions


def tiny():
    from t31_live_report import validate
    rng = Random(56101)
    trees = families(31)
    names = {t:frozenset(m for m,_ in t if m!=31) for t in trees}
    neighbors = {t:[v for v in trees if len(names[t]^names[v])==2] for t in trees}
    check(len(trees)==105 and all(len(v)==6 for v in neighbors.values()), 'not binary')
    calls = Counter()
    for _ in range(12):
        cols = [[rng.randrange(4) for _ in range(6)] for i in range(4)]
        e = Experiment.__new__(Experiment)
        e.columns, e.n, e.full, e.work = cols, 5, 31, Counter()
        e.fitch = Fitch([[1 << c for c in col] for col in cols])
        e.tips = {m:Node(m,profile,0,bytes([m])) for m,profile in e.fitch.leaves.items() if m}
        ledger = {t:cost(t,cols) for t in trees}
        for t in trees:
            trial, expected = [],[]
            for u in (t,rng.choice(trees)):
                menu = u | frozenset.union(*rng.sample(trees,4))
                item = e.read(names[u])
                check(literal_tree(item)==u and proper(item)==names[u], 'changed tree')
                q = [ledger[u]-ledger[v] for v in neighbors[u] if not v<=menu]
                target = max(q,default=-999),sum(s>0 for s in q),q.count(0),len(q)
                check(exposed(e,item,ledger[u],menu,set())[:4]==target, 'full scan drift')
                trial.append((item,menu))
                expected.append(q.count(0))
                calls['neighbors'] += 6
            delta = expected[0]-expected[1]
            check(contrast(e,trial)['delta']==delta and
                  contrast(e,trial[::-1])['delta']==-delta, 'signed contrast drift')
            calls['pairs'] += 1
            calls['threshold'] += abs(delta)>=2
    for a,b,d in product(range(5),range(5),range(-3,4)):
        rows = [dict(name='ab'[j], origin=('low','high')[j], released=k, neutral=4+(d if not j else 0))
                for j,k in enumerate((a,b))]
        expected = 'b' if b>a and d<2 else 'a'
        check(choice(rows,'veto',{'delta':d})[0]==expected==
              choice(rows,'full',{'delta':d})[0], 'incorrect veto')
        check(choice(rows,'reverse',{'delta':d})[0]==choice(rows[::-1],'veto',{'delta':-d})[0],
              'wrong reversal')
        calls['decisions'] += 1
    ids = (0,0,0)
    rev = Random('T31/order/0/0/0').randrange(2)
    rows = [dict(name='ab'[i],origin=('low','high')[i^rev],mask=format(1<<(i^rev),'x'),
                 rank=0,price=10,count=2,size=1,used=format(i<<(i^rev),'x'),released=i,
                 reversed=rev,neutral=4-2*i,selected=1-i,full_fee=77,probes=3,sample=50+i,outside=5)
            for i in range(2)]
    sig = {ids:dict(delta='2',fee='123',outside='10',reversed=str(rev))}
    offers = {ids:[{k:str(v) for k,v in r.items()} for r in rows]}
    action = next(c for c in decisions(*ids,rows,dict(fee=123,delta=2)) if c['method']=='veto')
    validate(action,offers,sig)
    for damage in (dict(credit=51),dict(nni=0),dict(selected='b'),dict(veto=0)):
        try:
            validate(action|damage,offers,sig)
        except AssertionError:
            calls['rejected'] += 1
        else:
            raise AssertionError('damaged vote accepted')
    check(calls['threshold']>0, 'missing strict neutral comparison')
    print('T31 literal', dict(calls), flush=True)


if __name__ == '__main__':
    tiny()
