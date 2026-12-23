"""Small direct-product controls for quartet screening and the mode correction."""
from itertools import combinations, product
from pathlib import Path
from random import Random
import subprocess
import sys

import numpy as np
from a19_repack import check
from a20_separate import UNIT
from a24_modes import order, read


def differential(root,sizes,forbid,gaps,parity=False):
    m=sum(sizes)
    choices=[]
    start=0
    for size in sizes:
        choices.append(tuple(range(start,start+size)))
        start+=size
    n=len(sizes)
    def bad(a,b):
        return (min(a,b),max(a,b)) in forbid
    def feasible(q):
        return any(all(not bad(i,j) for i,j in combinations(v,2)) for v in product(*(choices[i] for i in q)))
    # Only use complete-triple input witnesses.
    for size in (2,3):
        if any(sum(gaps[i] for i in q)<UNIT and not feasible(q) for q in combinations(range(n),size)):
            return False
    expected=set()
    for size in (3,4):
        for q in combinations(range(n),size):
            for d in range(1 if size==4 else 2,size):
                if sum(gaps[i] for i in q)<UNIT*d and not any(feasible(v) for v in combinations(q,size-d+1)):
                    expected.add((d,*q))
    lines=[(m,m,n)]
    lines.extend((x,format(sum(1<<j for j in range(m) if bad(x,j)),'x')) for x in range(m))
    lines.extend((1,i) for i in range(m))
    lines.extend((j,gaps[j],len(choices[j]),*choices[j]) for j in range(n))
    payload=''.join(' '.join(map(str,row))+'\n' for row in lines).encode()
    def call(*args):
        return subprocess.run([root/args[0],*args[1:]],input=payload,check=True,capture_output=True).stdout
    a=read(call('predict'))
    ids=[int(line.split()[0]) for line in call('exact').splitlines() if int(line.split()[2])]
    got={(1,*map(int,a[i,:4])) for i in ids}
    got.update(tuple(map(int,line.split())) for line in call('exact','strong').splitlines())
    check(got==expected,'direct-product mismatch')
    if parity:
        check(len(ids)==1 and len(a)==1 and a[0,7]>0 and a[0,8]==0,
              'failed binary parity recognition')
    return True


def checks(root):
    # All four binary supports are full. The last edge reverses equality.
    parity={(2*i+x,2*i+2+1-x) for i in range(3) for x in range(2)}|{(0,6),(1,7)}
    check(differential(root,[2]*4,parity,[0]*4,True),'parity')
    odd={(2*i+x,2*j+x) for i,j in combinations(range(4),2) for x in range(2)}
    check(differential(root,[2]*4,odd,[450000000]*4),'debit two')
    check(differential(root,[1]*4,set(combinations(range(4),2)),[550000000]*4),'debit three')
    rng=Random(2423)
    count=0
    for _ in range(500):
        sizes=[rng.randrange(1,5) for i in range(7)]
        pairs=set(r for r in combinations(range(sum(sizes)),2) if rng.random()<.30)
        gaps=[rng.choice([0,UNIT//5,UNIT//2,UNIT-1]) for _ in sizes]
        count+=int(differential(root,sizes,pairs,gaps))
        if count==48:
            break
    check(count==48,'insufficient controls')
    # The faster stable cutoff agrees with a full sort, even on ties.
    sample=np.random.default_rng(42).integers(0,5,size=(2197,9))
    base=tuple(sample[:,j] for j in (3,2,1,0))+(-sample[:,4],)
    result=order(sample,1)
    for i,m in enumerate(('density','marginal','spectral'),6):
        check(np.array_equal(result[m],np.lexsort(base+(sample[:,i],))[:1024]),'wrong cutoff')
    print(count+3,'exact controls and all stable cutoff checks passed')


if __name__=='__main__':
    checks(Path(sys.argv[1]))
