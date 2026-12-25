"""Cost of losing the third joint observation on actual named NNI fans.

A variable tip reads one of three bits or its complement. Constant tips
are allowed. Count the eight possible columns once up to relabeling and
independent flips of the hidden bits. At six tips also isolate the 15
matchings of one direct and one complemented copy of each bit.
All comparisons in a cell use one fixed start price across the eight rows.
"""
from collections import defaultdict
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from campaign import table
from optimal import check
from u29_region import encode
from u35_census import Panel,measure,text
from u37_witness import prices


def assignments(n):
    def visit(a,k):
        if len(a)==n:
            if k==3:
                yield a
            return
        if n-len(a)<3-k:return
        # 0 and 1 are constants. 2,4,6 are the three direct readings.
        for t in range(2+2*k+(k<3)):
            yield from visit(a+(t,),k+int(t==2+2*k))
    yield from visit((),0)


def words(a):
    s=[[]for _ in range(2)]
    for i in range(8):
        def read(k):
            return k if k<2 else ((i>>(k//2-1))^k)&1
        s[i.bit_count()%2].append(sum(read(k)<<j for j,k in enumerate(a)))
    for u,v in combinations([1<<j for j in range(len(a))],2):
        check(sorted(z&(u|v)for z in s[0])==sorted(z&(u|v)for z in s[1]),'a pair reveals the side')
    return s[0]+s[1]


def cohort(n,binary):
    p=Panel(n)
    a=list(assignments(n))
    codes=np.array([words(k)for k in a])
    check(len(a)==len({tuple(sorted(x))for x in codes})=={3:1,4:20,5:260,6:2800}[n],'carrier')
    cases=[]
    for i,c in enumerate(codes):
        same=np.flatnonzero(np.ptp(p.base[c],axis=0)==0)
        if len(same): cases.append((i,c,same))
    for width in (1,2):
        backgrounds=[-1] if width==1 else range(1<<n)
        rows=np.array([[i]if width==1 else [i,j]for j in backgrounds for i in range(1<<n)])
        score=p.base[rows].sum(axis=1)
        _,_,fee,_,_=measure(binary,n,rows,score)
        matched=[z for z in cases if sorted(a[z[0]])==list(range(2,8))]
        groups=[('all',cases,len(a))]
        if n==6:
            check(len(matched)==15 and len(cases)==105,'missing panels')
            groups.append(('pairs',matched,len(matched)))
        for label,subset,num in groups:
            total=sum(len(v)*len(backgrounds)for _,_,v in subset)
            for rate in (0,1):
                # (1,0) per row for disjoint supports. (7,1) and (1,7)
                # are positive on the whole carrier. Denominators 4 and 32.
                common=0
                strict=0
                moves=0
                price=0
                largest=0
                first=None
                for i,c,same in subset:
                    fan=p.own[same]
                    for j in backgrounds:
                        source=c+(max(0,j)<<n)
                        vals=score[source[:,None,None],fan]
                        low=np.minimum(vals,vals[:,:,:1])
                        bills=fee[source[:,None,None],low,1].astype(np.int64)+n
                        bills[:,:,1:]+=n
                        even,odd=bills[:4].sum(0),bills[4:].sum(0)
                        if rate:
                            even,odd=7*even+odd,even+7*odd
                        ma,mb=even.min(1),odd.min(1)
                        together=(even+odd).min(1)
                        loss=together-ma-mb
                        bad=loss>0
                        unique=((even==ma[:,None]).sum(1)==1)&((odd==mb[:,None]).sum(1)==1)
                        both=(even[:,0]>ma)&(odd[:,0]>mb)
                        strict+=int((bad&unique).sum())
                        moves+=int((bad&both).sum())
                        common+=int(bad.sum())
                        price+=int(loss.sum())
                        for x in np.flatnonzero(loss>largest):
                            if loss[x]<=largest: continue
                            largest=int(loss[x])
                            first=(i,c,j,int(same[x]),vals[:,x],bills[:,x],even[x],odd[x])
                yield p,(n,width,rate,label,num,total,common,strict,moves,price,largest,8*(8 if rate else 1)),first


def observe(c,bills,key,trial):
    # Distinguishing two priors from aggregate counts and asking for bits of
    # a single realized input have different feasible information.
    for k in range(7):
        cover=erasable=0
        reads=[]
        for choice in combinations(range(6),k):
            mask=sum(1<<j for j in choice)
            groups=defaultdict(list)
            for t,z in enumerate(c):
                groups[int(z)&mask].append(t)
            def separates(m):
                return sorted(int(z)&m for z in c[:4])!=sorted(int(z)&m for z in c[4:])
            cover+=separates(mask)
            erasable+=bool(choice) and all(separates(mask^(1<<j)) for j in choice)
            price=sum(min(bills[v].sum(0)) for v in groups.values())
            reads.append((int(price),mask))
        if k<3:
            check(cover==0,'prior leaked to two observations')
        v,m=min(reads)
        check(v>=bills.min(1).sum() and (k or v==bills.sum(0).min()),'information inequality')
        trial.append((*key,k,len(reads),cover,erasable,m,v,int(bills.min(1).sum())))


def run(binary,build,out):
    trial=[]
    summary=[]
    example=[]
    details=[]
    for n in range(3,7):
        for p,row,found in cohort(n,binary):
            summary.append(row)
            if not found:continue
            i,c,j,seed,vals,bills,even,odd=found
            a=list(assignments(n))[i]
            cols=[[int(x)]+([j]if j>=0 else []) for x in c]
            pp,h=prices(build,p,p.full[seed],cols)
            check(np.array_equal(pp,vals) and np.ptp(pp[:,0])==0,'independent Sankoff replay')
            check(np.array_equal(bills,h[np.arange(8)[:,None],np.minimum(pp[:,:1],pp)]
                                 +n*(1+(np.arange(pp.shape[1])>0))),'wrong action cost')
            key=row[:4]
            check(n==6,'unexpected earlier separation')
            observe(c,bills,key,trial)
            example.append((*key,text(a),j,text(c),seed,encode(p.full[seed]),text(p.own[seed]),
                int(pp[0,0]),text(even),text(odd),int(even.min()+odd.min()),int((even+odd).min())))
            for k,world in enumerate(cols):
                details.append((*key,k//4,text(world),text(pp[k]),text(bills[k])))
    table(out/'parity.tsv','n width positive panel carriers eligible disjoint unique both_move loss max_loss denominator',
          summary)
    table(out/'parity-max.tsv','n width positive panel assignment fixed masks seed tree actions start even odd separate shared',
          example)
    table(out/'parity-observation.tsv','n width positive panel bits choices visible after_drop best_mask billed oracle',
          trial)
    table(out/'parity-prices.tsv','n width positive panel class masks prices bills',details)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
