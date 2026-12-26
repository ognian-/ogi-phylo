"""Literal exterior minima and a first conflict between two such minima."""
from collections import Counter
from itertools import product
from pathlib import Path
import sys
import numpy as np
from a15_marked_oracle import trees
from a27_marked_check import sankoff
from a38_d6 import requirements
from campaign import table
from optimal import check


def run(dest):
    fibers=trees(63)
    check(len(fibers)==945,'wrong junction size')
    words=list(product((1,2,3),repeat=7))
    states=np.asarray(words,dtype=np.int16).T
    # Conditional Sankoff counts on all named resolutions. The last
    # coordinate is the observed neighbor across the charged edge.
    def conditional(t):
        if isinstance(t,int):
            q=states[t.bit_length()-1]
            return tuple(np.where(q&s,0,50).astype(np.int16)for s in (1,2))
        a,b=map(conditional,t)
        return tuple(np.minimum(a[i],a[1-i]+1)+np.minimum(b[i],b[1-i]+1)for i in (0,1))
    costs=[]
    for t in fibers:
        a,b=conditional(t)
        costs.append(np.minimum(a+(states[6]==2),b+(states[6]==1)))
    costs=np.asarray(costs)
    buckets=Counter()
    for j,(inner,*side)in enumerate(words):
        cap,opposite,room=requirements(side[:5],((2,),(side[-1],),0))
        pay=2-cap[0]+int(not inner&opposite[0])
        actual=int(costs[:,j].min())
        check(actual==pay and not room,'wrong exterior necessity')
        buckets[cap[0],opposite[0],pay]+=1
    table(dest/'inner.tsv','allowance opposite charge cases',
          [(*k,v)for k,v in sorted(buckets.items())])
    # Stop at the first two sites with no jointly minimizing name.
    def encode(q):return ''.join(map(str,q))
    fixed=[j for j,q in enumerate(words)if 3 not in q and q[0]==1 and costs[:,j].min()==1]
    result=[]
    for i in fixed:
        for j in fixed:
            if j<=i:continue
            mixed=costs[:,i]+costs[:,j]
            if mixed.min()==2:continue
            a,b=words[i],words[j]
            def score(t,q):
                x,y=sankoff(t,q)
                return min(x+(q[-1]==2),y+(q[-1]==1))
            direct=[score(t,a)+score(t,b)for t in fibers]
            check(direct==mixed.tolist()and min(direct)==3,'bad multi-site conflict')
            result.append((encode(a),encode(b),len(fibers),2,3,direct.count(3)))
            break
        if result:break
    check(result,'missing incompatible site pair')
    table(dest/'inner-conflict.tsv','first second names separate joint winners',result)


if __name__=='__main__':
    run(Path(sys.argv[1]))
