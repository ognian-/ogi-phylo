"""Named A33 controls for compact readings, transport and exact reuse."""
from collections import Counter
from itertools import product
from random import Random
from subprocess import check_output, DEVNULL

from a15_marked_oracle import sides, trees
from a26_marked import check
from a26_marked_prices import hierarchy
from a27_marked_check import sankoff
from a31_d6_literal import readings
from a33_d6 import ROW_HEADER

L=(0,1,2,3,14,15)
R=(4,5,6,3,1,7,8,12,13,14,15)


def sample(build,required,kind,rng,stats,overflow=()):
    n=7
    a=[t for t in trees(127) if set(required)<=set(sides(t)[1])]
    def enlarge(tree):
        if isinstance(tree,int):return (tree,tree<<5) if tree>=4 else tree
        return tuple(map(enlarge,tree))
    if overflow:
        a=list(map(enlarge,a))
        required=tuple(k|((k&124)<<5)for k in required)+tuple(33<<i for i in range(2,7))
        n=12
    b=trees(15<<n)
    q=[]
    for i in range(16):
        first=[rng.choice((1,1,2,2,3)) for _ in range(n)] if i in L else [2]*n
        last=[rng.choice((1,1,2,2,3)) for _ in range(4)] if i in R else [2]*4
        if i==14:first=[2,2,1,1,1,1,1]
        if i==15:first=[1,2,1,2,2,1,2]
        if overflow:
            first=first[:7]+first[2:7]
            if i in overflow:first=[1,1]+[1]*5+[2]*5
        if i in (9,10):last=q[8][n:]
        if i==11:last=q[6][n:]
        q.append(tuple(first)+tuple(last))
    X,Y=([[sankoff(t,col) for col in q] for t in menu] for menu in (a,b))
    hierarchy_,size=hierarchy(((1<<n)-1,{m:0 for m in sorted(required)},()),0)
    check(size==len(a),'different named hierarchy size')
    actual=Counter()
    for x,y in product(X,Y):
        scores=tuple(min(l[i]+r[j]+(i!=j) for i in (0,1) for j in (0,1))
                     for l,r in zip(x,y,strict=True))
        actual[scores]+=1
    stats['pairs']+=sum(actual.values())
    stats[kind]+=len(X)
    root=build/'literal'
    root.mkdir(exist_ok=True)
    for path,fields in ((root/'d6-base.txt',[] if overflow else readings(X,L[:4])),
                        (root/'d6-right.txt',readings(Y,R)),
                        (root/'d6-compact.txt',readings(Y,R[:7])),
                        (root/'d6-bridge.txt',readings(X,(0,2,14,15))),
                        (root/'aligned',[] if overflow else readings(X,L))):
        with path.open('w') as stream:
            prefix=[0] if path.name=='aligned' else []
            print(*prefix,len(fields),*(v for row in fields for v in row),file=stream)
    (root/'map0').write_text(f'0 0 {len(X)}\n'*2)
    (root/'map1').write_text(f'0 {len(Y)}\n1 {len(Y)}\n')
    def soft(menu):
        for cells in zip(*menu,strict=True):
            i,j=map(min,zip(*cells,strict=True))
            yield min(i,j)*4+(i<=j)+2*(j<=i)
    u,v=tuple(soft(X)),tuple(soft(Y))
    floor=tuple(x//4+y//4+int(not x&y&3) for x,y in zip(u,v))
    rows=[]
    answers=[]
    for limit in range(sum(floor),max(map(sum,actual))+1):
        for cap in (3,7):
            caps=(cap,7,cap,7)+(20,)*8
            truth=sum(w for z,w in actual.items()
                      if sum(z)<=limit and max(z[0],z[2])<=cap)
            for x,y in product(range(2),repeat=2):
                for menu in (1,3):
                    rows.append((126,menu,len(rows)+1,menu,menu,0,0,10**18,x,y,limit-sum(floor),
                                 *floor,*caps,*u,*v,0,0,0,20,20,20,20))
                    answers.append(truth)
    data=''.join(' '.join(map(str,row))+'\n'for row in rows).encode()
    calls=[check_output([build/'join',root,root,mode],input=data,stderr=DEVNULL)
           for mode in ('0','1')]
    check(calls[0]==calls[1],'transport methods disagree on literal trees')
    header,*body=calls[0].decode().splitlines()
    check(tuple(header.split())==ROW_HEADER,'literal price headings')
    for line,truth in zip(body,answers,strict=True):
        values=dict(zip(ROW_HEADER,map(int,line.split()),strict=True))
        check(values['joint']>=truth and values['flow']>=values['joint'] and
              values['margins']>=values['flow'] and
              min(values['base'],values['bridge'])>=values['margins'],
              'invalid literal upper')
        exact=values['aligned'] and not values['compact'] and not overflow
        check(not exact or values['joint']==truth,'different complete price')
        check(values['reused']==(values['class']==3),'unexpected context sharing')
        if values['class']==3:continue
        stats['prices']+=1
        stats['exact']+=bool(exact)
        stats['strict_flow']+=values['flow']<values['margins']
        stats['strict_alignment']+=values['joint']<values['flow']
        stats['conservative']+=values['joint']>truth
        stats['positive_tail']+=bool(overflow and truth)


def literal(build):
    rng=Random(813735)
    stats=Counter()
    for _ in range(2):
        sample(build,(6,14,17),'fixed',rng,stats)
        sample(build,(6,14),'tip',rng,stats)
        sample(build,(14,),'ambiguous',rng,stats)
    for overflow in ((1,),(3,),(1,3)):
        sample(build,(6,14),'tip',rng,stats,overflow)
    check(stats['conservative'] and stats['positive_tail'],'missing overflow controls')
    check(stats['strict_flow'] and stats['strict_alignment'],'missing strict control')
    print('d6 literal',dict(stats),flush=True)


def threshold_controls():
    """Exhaust every assignment for small arbitrary marginal charges."""
    from itertools import permutations
    from a33_d6_tail import transport
    rng=Random(17072010)
    strict=tests=0
    for _ in range(24):
        demands=[rng.randrange(5)for i in range(5)]
        left=[tuple(rng.randrange(3)for k in range(3))for i in range(5)]
        right=[tuple(rng.randrange(3)for k in range(3))for i in range(3)]
        A=Counter(demands)
        B=Counter((r+s+t,s+t)for r,s,t in right)
        D=Counter((u,x+y)for u,x,y in left)
        for room in range(10):
            actual=relax=0
            for r,s,t in right:
                actual+=sum(z+u+r+max(s,x)+max(t,y)<=room
                            for z,(u,x,y)in zip(demands,left,strict=True))
                relax+=max(sum(z+u+r+max(s+t,x+y)<=room
                               for z,(u,x,y)in zip(order,left,strict=True))
                           for order in permutations(demands))
            check(actual<=relax==transport(A,B,D,room,False)==transport(A,B,D,room,True),
                  'wrong scalar matching on literal assignments')
            tests+=1
            strict+=actual<relax
    check(strict,'missing strict scalar control')
    print('d6 scalar matching tests',tests,'strict',strict,flush=True)
