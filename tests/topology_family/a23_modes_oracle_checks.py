"""Small all-joins differential tests including a hidden parity cycle."""
from itertools import combinations, product
from pathlib import Path
from random import Random
from types import SimpleNamespace
import sys

from a19_repack import check
from a20_separate import UNIT
from a21_modes_checks import Toy, parity
from a23_modes_cycles import Triangles
from a23_modes_hidden import missing


def test(binary,toy,point):
    toy.decode = lambda x:(x,)
    toy.b.bit = {v:v for choices in toy.groups.values() for v in choices}
    toy.b.rule = toy.kills
    domain = SimpleNamespace(atlas=toy,bank=toy.b,live=toy.groups.__getitem__,gaps=lambda p:p)
    oracle = Triangles(toy)
    items = [(point[i],i,oracle.add(opts)) for i,opts in toy.groups.items() if point[i]<UNIT]
    expected,nonuniversal = set(),set()
    tests = 0
    for q in combinations(toy.groups,3):
        if sum(point[i] for i in q)>=UNIT:
            continue
        tests += 1
        sets = [toy.groups[i] for i in q]
        if any(all(not toy.kills(a)&b for a,b in combinations(t,2)) for t in product(*sets)):
            continue
        expected.add(q)
        if all(any(toy.kills(a)&b for a in x for b in y) for x,y in combinations(sets,2)):
            nonuniversal.add(q)
    result,checks = missing(binary,domain,point)
    check(result==expected and checks==tests,'exhaustive triangle mismatch')
    found,_ = oracle.missing(items)
    check(set(found)==nonuniversal,'compatibility-graph mismatch')
    return len(expected)


if __name__ == '__main__':
    binary = Path(sys.argv[1])
    for common in (False,True):
        check(test(binary,parity(common),{i:0 for i in range(1,4)})==int(not common),'parity')
    rnd = Random(2314)
    for _ in range(100):
        toy = Toy([rnd.randint(1,5) for i in range(9)])
        for i,j in combinations(toy.groups,2):
            for x in range(len(toy.groups[i])):
                for y in range(len(toy.groups[j])):
                    if rnd.random()<.42:
                        toy.ban(i,j,x,y)
        test(binary,toy,{i:rnd.choice((0,0,UNIT//5,UNIT//2,UNIT-1,UNIT)) for i in toy.groups})
    print('102 exact join cases passed')
