"""Small exact controls for the A21 hub operator and transfer accounting."""
from collections import Counter
from itertools import combinations
from random import Random
from types import SimpleNamespace

from a19_repack import check
from a20_coherence import find
from a21_modes import Supports, UNIT, contrast, rank
from a21_modes_grade import Origin, effects


class Toy:
    """One-bit names for options and an explicit compatibility relation."""
    def __init__(self, sizes):
        self.groups = {}
        self.forbidden = Counter()
        bits = 0
        for i, size in enumerate(sizes,1):
            self.groups[i] = tuple(1 << (bits+j) for j in range(size))
            bits += size
        self.b = SimpleNamespace(copies=dict.fromkeys(self.groups,1))

    def ban(self, i, j, x, y):
        a,b = self.groups[i][x],self.groups[j][y]
        self.forbidden[a] |= b
        self.forbidden[b] |= a

    def kills(self, x):
        return self.forbidden[x]

    @staticmethod
    def event(i):
        return ((i,1),),0


def parity(common):
    # A=B, B=C, A!=C. All binary supports are full and there is no
    # common triple. Permitting A=C=0 restores one joint realization.
    t = Toy([2,2,2])
    for i in (0,1):
        t.ban(1,2,i,1-i)
        t.ban(2,3,i,1-i)
        if i or not common:
            t.ban(1,3,i,i)
    return t


def check_parity():
    zero = {1:0,2:0,3:0}
    prev = SimpleNamespace(drop=0)
    old_debt = {1:UNIT,2:0,3:0}
    for common in (False,True):
        toy = parity(common)
        cur = SimpleNamespace(drop=toy.groups[1][1] | toy.groups[3][0])
        supports = Supports(toy)
        check(find(toy,prev,zero)[0] == [], 'hidden joint visible to hub')
        check(find(toy,cur,zero)[0] == [(1,2,3)], 'failed to expose hub')
        for parent, q, typ in ((prev,zero,'joined' if common else 'hidden'),
                               (prev,old_debt,'joined_reprice' if common else 'hidden_reprice'),
                               (cur,zero,'in_bank'), (cur,old_debt,'reprice')):
            old = Origin(supports, parent, q)
            hits, counts, _ = effects(supports, cur, zero, old, set(find(toy,parent,q)[0]))
            check(hits == {(1,2,3): UNIT} and counts == Counter({typ:1}), 'wrong transfer class')
        orders, detail = rank(supports,cur,zero,1)
        check(len(detail)==1 and all(v == [(1,2,3)] for v in orders.values()), 'one-offer rank failure')


def check_permutation():
    # A two-dimensional truncation with and without a cutoff tie.
    rng = Random(23)
    for masks in ([1,2,4,8],[1,2,4,8,7,10,12]):
        triples = [(0,1,(1,2,3))]
        for run in range(10):
            perm = list(range(4))
            if run:
                rng.shuffle(perm)
            shuffled = [(k,sum(1 << perm[i] for i in range(4) if x & 1 << i)) for k,x in enumerate(masks)]
            bill = Counter()
            feature = list(contrast(4,shuffled,triples,dict.fromkeys(range(len(masks)),0),bill))[0][1]
            if run:
                check(max(abs(u-v) for u,v in zip(feature,baseline)) < 1e-8, 'option order matters')
            else:
                baseline = feature
            if len(masks) == 4:
                check(bill['retained'] == 3, 'cutoff tie dropped')


def differential():
    rng = Random(17)
    cases = 0
    for _ in range(128):
        t = Toy([rng.randrange(1,5) for _ in range(7)])
        for i,j in combinations(t.groups,2):
            for x in range(len(t.groups[i])):
                for y in range(len(t.groups[j])):
                    if rng.randrange(2):
                        t.ban(i,j,x,y)
        supports = Supports(t)
        for _ in range(3):
            cond = SimpleNamespace(drop=sum(x for options in t.groups.values() for x in options if rng.random()<.2))
            point = {i:rng.choice([0,0,0,UNIT//4,UNIT//2,UNIT]) for i in t.groups}
            known = find(t,cond,point)[0]
            current = {ids for _,_,_,triples,_,_ in supports.build(cond,point) for _,_,ids in triples}
            check(sorted(current)==known, 'A20 enumerator mismatch')
            cases += 1
    print('toy differential comparisons',cases)


if __name__ == '__main__':
    check_parity()
    check_permutation()
    differential()
