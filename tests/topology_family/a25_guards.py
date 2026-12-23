"""Small literal controls for physical partitions, late-proof intersections and the wide tail."""
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from a19_repack import check,table
from a20_guards import rejects
from a22_guards import fits
from a23_guards import evaluate
from a23_signed import audit, volume
from a24_portfolio import restrict_to
from a25_assemble import check_source,disjoint,licensed,overlay
from a25_exterior import cover, WIDTH
from a25_search import partition,propagate
from b21_distance_literal import trees, clades


def fixture(feasible,targets):
    def close(a,b,repeat):
        return 1,('same' if any(fits((a,b),s) for s in feasible) else 'debit'),a,0
    def trial(k,signs,tag,present,absent):
        a,b = signs
        return close(a|present,b|absent,True)[1]=='debit',a
    bank = SimpleNamespace(proof=SimpleNamespace(n=297),screen=SimpleNamespace(close=close))
    return SimpleNamespace(bank=bank,trial=trial,targets=targets)


def check_menus():
    # Keep one named six-tip subtree free. Every resolution has the same
    # exterior factor in the campaign's 297-tip counting convention.
    trees6 = [clades(t)[1] for t in trees(range(6))]
    a,b = frozenset({63}),frozenset()
    targets = sorted(set.union(*trees6)-a)
    m = audit(a,b)
    check(len(trees6)==945 and m%945==0,'bad fixture')
    ext = m//945
    q = fixture(trees6,targets)
    groups, sets = {},[]
    for i,batch in enumerate(({3,5,9,17,33},{5,6,9,10},{6,17,24,33})):
        poly = restrict_to((a,b),{(a,b):1},frozenset(batch))
        expected = {j for j,t in enumerate(trees6) if t&batch}
        sets.append(expected)
        check(volume(poly)==ext*len(expected),'bad union')
        x,children = partition(q,((a,b),poly,volume(poly)),Counter())
        check(x in batch,'ignored a signed literal')
        group = {}
        for path,cell in children:
            (signs,p,size),_ = propagate(q,cell,Counter())
            group[path] = (*signs,audit(*signs),0),p,size
        disjoint([v[:2] for v,_,_ in group.values()])
        groups[str(i)] = group
    _,_,merged,_,skipped = overlay(groups)
    expected = set.intersection(*sets)
    check(not skipped and sum(r[-1] for r in merged.values())==ext*len(expected)>0,'bad intersection')
    for j,t in enumerate(trees6):
        check(sum(evaluate(p,t) for _,p,_ in merged.values())==int(j in expected),'joint membership')
    # A star of incompatible pairs gives a mandatory disjunction wider than
    # the price cap. A missed last branch would fail the inclusion check.
    offered = [3,5,9,17,33]
    feasible = [t for t in trees6 if t&set(offered)]
    q = fixture(feasible,offered)
    polynomial,(_,width,n,_) = cover(q,None,(a,b))
    check(n==WIDTH<width,'failed to exercise the tail')
    for t in trees6:
        check(evaluate(polynomial,t)==bool(t&set(offered)),'lost tail')
    rejects(lambda: disjoint([(a,b),(a|{3},b)]),'same physical branch twice')
    with TemporaryDirectory() as d:
        path = Path(d)/'excluded.tsv'
        k = (1,2,'a')
        for wrong in [[k,k],[(1,2,'a:0')],[(1,3,'a')]]:
            table(path,'box piece path',wrong)
            rejects(lambda: check_source(path,{k}),'bad exclusion address')
        rejects(lambda: licensed({k},set(),set(),set()),'extra exclusion')
        rejects(lambda: licensed({k},{k},set(),{k}),'duplicated license')
    print('verified all 945 literal trees, wide disjunction tail and six invalid assemblies')


if __name__=='__main__':
    check_menus()
