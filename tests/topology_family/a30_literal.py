"""Enumerate common, signed and split price tails on six named tips."""
from random import Random

from a19_repack import check
from a29_condition import condition
from a29_signed import partition
from a29_tail import Meter, count
from a30_leaves import separate, split
from b21_distance_literal import trees, clades


def run():
    rng = Random(30145)
    support = [frozenset(clades(t)[1]-{63}) for t in trees(range(6))]
    check(len(set(support))==len(support)==945,'wrong literal universe')
    xs = sorted(set().union(*support))
    strict = leaves = extra = 0
    for i in range(96):
        sample = rng.choice(support)
        own = rng.sample(sorted(sample),4)
        other = rng.sample(sorted(set(xs)-sample),16)
        need = frozenset(own[:i%3])
        ban = frozenset(other[:i%7])
        # Each of two clauses must have a displayed alternative.
        a = frozenset([own[2],*other[7:10]])
        b = frozenset([own[3],*other[10:13]])
        poly = [(1,0,need,ban),(-1,0,need,ban|a),(-1,0,need,ban|b),(1,0,need,ban|a|b)]

        def price():
            w = {x:rng.randint(1,8) for x in rng.sample(xs,12)}
            return sum(w.get(x,0) for x in sample),w
        bank = tuple(price() for _ in range(1+i%3))

        def tail(u,v):
            meter = Meter()
            state = condition(u,v,bank,meter)
            return 0 if state is None else count(6,*state,meter)

        eligible = [t for t in support if need<=t and
                    all(sum(w.get(x,0) for x in t)>=h for h,w in bank)]
        actual = sum(not t&ban and bool(t&a) and bool(t&b) for t in eligible)
        direct = sum(z*tail(u,v) for z,_,u,v in poly)
        outer = tail(need,frozenset())
        check(0<actual==direct<=outer==len(eligible),'wrong common or signed bound')
        strict += outer>actual
        parts = partition(poly)[1]
        check(all(z==1 for z,u,v in parts),'negative piece')
        marks = [own[-1],other[-1]]
        pieces = [k for z,u,v in parts for k in split(u,v|ban,marks)]
        separate(pieces)
        for t in eligible:
            hit = int(not t&ban and bool(t&a) and bool(t&b))
            check(sum(u<=t and not v&t for u,v in pieces)==hit,'lost or repeated tree')
        child = sum(tail(u,v) for u,v in pieces)
        loose = sum(tail(u,frozenset()) for u,v in pieces)
        check(child==actual<=min(loose,outer),'unsafe child rejoin')
        leaves += len(pieces)
        extra += loose>actual
    check(strict and extra,'vacuous literal controls')
    print('945 named trees, 96 signed groups,',leaves,'positive cells,',strict,
          'strict group relaxations and',extra,'strict split relaxations')


if __name__=='__main__':
    run()
