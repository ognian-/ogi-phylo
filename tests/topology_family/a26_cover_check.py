"""Small exact cover, identity, point-order and malformed derivation controls."""
from collections import Counter
from itertools import combinations
from random import Random
from types import SimpleNamespace
from a19_repack import check
from a26_cover import minimum
from a26_cover_min import hit,ancestors


def reject(f):
    try:
        f()
    except AssertionError:
        return
    raise AssertionError("accepted an invalid certificate")


def oracle(masks,prices,full,blocked=-1):
    ids = [i for i in masks if i!=blocked]
    for k in range(len(ids)+1):
        possible = []
        for q in combinations(ids,k):
            m = 0
            for i in q:
                m |= masks[i]
            if m==full:
                possible.append((-sum(prices[i] for i in q),q))
        if possible:
            return min(possible)[1]
    return None


def controls():
    rng = Random(260261)
    tests = 0
    for _ in range(512):
        n = rng.randrange(1,10)
        full = (1<<rng.randrange(1,7))-1
        masks = {j:rng.randrange(full+1) for j in range(n)}
        prices = [rng.randrange(6) for _ in range(n)]
        found = minimum(masks,prices,full)[0]
        check(found==(oracle(masks,prices,full) or ()),"wrong cover or score tiebreak")
        for blocked in (-1,rng.randrange(n)):
            optimum = oracle(masks,prices,full,blocked)
            result = hit(list(masks.values()),full,blocked,Counter())
            if optimum is None:
                check(result is None,"spurious successful cover")
            else:
                check(result is not None and len(result)==len(optimum) and blocked not in result,
                      "wrong blocked cover")
            tests += 1
    # Row zero wins the initial named tie. After another observation the
    # other row is necessary. A persistent quotient would lose the winner.
    check(minimum({0:1,1:1},[10,1],1)[0]==(0,),"first selection")
    check(minimum({0:1,1:3},[10,1],3)[0]==(1,),"stale signature")
    # Unequal-support pair plus two triples, fixed fifth coordinate.
    b = SimpleNamespace(rows=[(((1,1),(2,1),(5,1)),1),(((1,1),(3,1),(4,1)),1),
                              (((2,1),(3,1),(4,1)),1)],copies={i:1 for i in range(1,6)})
    s = SimpleNamespace(b=b,c=SimpleNamespace(raised=set(),perfect={5},paid={}),cuts=[])
    valid = dict(rank=1,body="1=1,2=1,3=1,4=1",rhs=2,modulus=2,multipliers="0=1,1=1,2=1")
    ancestors(s,[(1,[valid])],1)
    invalid = [dict(rhs=3),dict(rank=2),dict(modulus=3),dict(multipliers="0=1,1=1"),
               dict(depth=2),dict(multipliers="0=1,1=1,2=1,8=1")]
    for update in invalid:
        reject(lambda:ancestors(s,[(1,[valid|update])],1))
    print("512 priced covers,",tests,"blocked or unrestricted checks, 2 identity checks,",
          len(invalid),"invalid proofs rejected")


if __name__=="__main__":
    controls()
