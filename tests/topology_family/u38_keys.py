"""Finite controls for one site of the normalized third-arm key and its refusal state."""
from collections import Counter
from itertools import combinations,product
from pathlib import Path
import sys
from campaign import table
from optimal import check


def key(x,u,d):
    a=x&u
    return (15 if not a or x&d else a),int(not a)


def census(out):
    stats=Counter()
    for mask in range(1,1<<15):
        legal=[j+1 for j in range(15)if (mask>>j)&1]
        u=0
        d=15
        for z in legal:
            u|=z
            d&=z
        seen={}
        whole=set()
        literal=set()
        for x in range(1,16):
            raw=tuple(int(not (x&z))for z in legal)
            k,b=key(x,u,d)
            reply=tuple(int(not (k&z))for z in legal)
            shifted=tuple(v-b for v in raw)
            check(reply==shifted and seen.setdefault(k,reply)==shifted,'false third-arm equality')
            whole.add(tuple(v-raw[0]for v in raw))
            literal.add(raw)
        check(len(whole)<=len(literal) and len(whole)<=len(seen),'lost implication')
        stats['buckets']+=1
        stats['rows']+=len(legal)
        stats['profiles']+=15
        stats['absolute']+=len(literal)
        stats['translated']+=len(whole)
        stats['keys']+=len(seen)
        stats['excess']+=len(seen)>len(whole)
    table(out/'response-keys.tsv',' '.join(stats),[stats.values()])
    # Two sites. Compare all incoming singletons and ambiguous states
    # against every pair of two-letter columns on the binary alphabet.
    xs=list(product((1,2,3),repeat=2))
    failures=[]
    totals=Counter()
    for w in combinations(xs,2):
        u,d=zip(*((a|b,a&b)for a,b in zip(*w,strict=True)),strict=True)
        for x in xs:
            response=tuple(sum(not (a&b)for a,b in zip(x,z,strict=True))for z in w)
            normal,base=zip(*(key(*parts)for parts in zip(x,u,d,strict=True)),strict=True)
            truth=min(response)
            for s,t in product(range(3),repeat=2):
                previous=[i for i,v in enumerate(response)if v<=s]
                full=[i for i,v in enumerate(response)if v==truth<=t]
                totals['requests']+=1
                if previous:
                    observed=min(response[j]for j in previous)
                    kept=[j for j in previous if response[j]==observed<=t]
                    check(full==kept,'lost tie')
                    totals['success']+=1
                elif t<=s:
                    check(not full,'unjustified negative')
                    totals['negative']+=1
                else:
                    totals['retry']+=1
                    if full:
                        totals['unsafe']+=1
                        if not failures:
                            failures.append((''.join(map(str,x)),*(''.join(map(str,z))for z in w),
                                             ''.join(map(str,normal)),sum(base),s,t,len(full)))
    check(failures and totals['unsafe']>0,'missing refusal control')
    check(totals['success']+totals['negative']+totals['retry']==totals['requests'],'lost request')
    table(out/'response-refusals.tsv',' '.join(totals),[totals.values()])
    table(out/'response-first.tsv','profile left right normalized offset paid needed ties',failures)


if __name__=='__main__':
    census(Path(sys.argv[1]))
