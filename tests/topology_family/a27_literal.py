"""Small named-tree checks for projected grants, prices and partition sums."""
from collections import Counter
from random import Random
from types import SimpleNamespace
from a19_repack import check,Screen,projection,crosses
from a19_repack_rows import CAP,DEN
from a24_volume import Factors
from a27_entropy import Price,price_at
from a27_partition import moment
from a27_tail import full,limit
from b21_distance_literal import trees,clades


def cost(t,col):
    if isinstance(t,int):
        return 1<<col[t+1],0
    a,x = cost(t[0],col)
    b,y = cost(t[1],col)
    return (a&b or a|b),x+y+int(not a&b)


def excess(t,col):
    m,x = cost(t,col)
    return x+int(not(m&(1<<col[0])))-(len(set(col))-1)


def model(cols,n,budget):
    options = {i:projection([(x,) for x in c],n)[-1] for i,c in enumerate(cols)}
    p = SimpleNamespace(n=n,single=options,block={},residue=Counter(),paid=[],weights={},gap=0)
    return SimpleNamespace(base=CAP-budget,proof=p,copies=dict.fromkeys(options,1),
                           screen=Screen(p,0),upgrade={},joint={},families={},bit={},
                           rule=lambda _:0,rows=[])


def reject(call):
    try:
        call()
    except (ValueError,AssertionError):
        return
    raise AssertionError('malformed instance accepted')


def run():
    n = 6
    forest = trees(range(n))
    all_sets = [frozenset(clades(t)[1]-{(1<<n)-1}) for t in forest]
    check(len(set(all_sets))==len(forest)==945,'named-tree control')
    rng = Random(27031)
    bank = [x for x in range(1,(1<<n)-1) if x.bit_count()>1]
    # Include nested, disjoint and crossing clades and marks with equal weight.
    for i in range(96):
        sample = rng.choice(all_sets)
        need = frozenset(rng.sample(sorted(sample),i%4))
        candidates = [x for x in bank if x not in need and all(not crosses(x,t) for t in need)]
        fees = {x:rng.randint(1,9) for x in rng.sample(candidates,rng.randint(0,len(candidates)))}
        expected = Counter(sum(w for x,w in fees.items() if x in t) for t in all_sets if need<=t)
        f = Factors(n,need,frozenset())
        check(full(f,fees)==expected and sum(v<<i for i,v in expected.items())==moment(f,fees),
              'literal marked count')
    strict = priced = viable = 0
    for i in range(40):
        cols = [tuple(rng.sample([*range(s),*(rng.randrange(s) for _ in range(n+1-s))],n+1)) for s in (2,3,4,2,3)]
        b = model(cols,n,1)
        sample = rng.choice(all_sets)
        need = frozenset(rng.sample(sorted(sample),i%3))
        ban = frozenset(rng.sample(sorted(set(bank)-sample),i%6))
        scores = []
        for t,cs in zip(forest,all_sets,strict=True):
            if need<=cs and not cs&ban:
                data = [excess(t,c) for c in cols]
                check(all((v==0)==any(g<=cs for g in b.proof.single[j]) for j,v in enumerate(data)),
                      'incorrect projected option')
                scores.append((sum(data),cs))
        budget = min(x for x,_ in scores)+(i%2)
        b.base = CAP-budget
        p = Price(b,(need,ban))
        valid = [cs for x,cs in scores if x<=budget]
        viable += len(valid)
        # A common unit on the score cap, each grant and its implications
        # forces a positive price even without any numerical solver.
        for j in range(3):
            y = {r:DEN if not j else rng.randint(8,16)*(DEN//16) for r in range(len(p.rows))
                 if r==p.soft or any(c>0 for _,c in p.rows[r][0])}
            cert = p.prove(y)
            h,weights = cert
            check(all(sum(v for x,v in weights.items() if x in cs)>=h for cs in valid),
                  'dual excludes a feasible tree')
            for z in (4,7,10):
                _,c,_,m = price_at(p.f,cert,z)
                d,_,t = limit(p.f,cert,z)
                check(c==d and len(valid)<=t<=m,'invalid rounded upper')
                strict += t<p.f.total
                priced += 1
    reject(lambda:p.prove({0:-1}))
    reject(lambda:p.prove({len(p.rows):DEN}))
    reject(lambda:moment(Factors(n,{3},frozenset()),{3:1}))
    check(strict and viable,'vacuous price controls')
    print('945 named trees, 96 distributions,',priced,'rounded prices,',strict,
          'strict reductions,',viable,'eligible tree occurrences and three rejected receipts')


if __name__=='__main__':
    run()
