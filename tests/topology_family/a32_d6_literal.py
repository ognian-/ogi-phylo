"""Named controls for the left lift and the restricted transportation bound."""
from collections import Counter
from itertools import product
from random import Random
from subprocess import check_output, DEVNULL

from a15_marked_oracle import sides, trees
from a26_marked import check
from a26_marked_prices import hierarchy
from a27_marked_check import sankoff
from a31_d6_literal import readings
import a32_d6 as prices

L=(0,1,2,3,14,15)
R=(4,5,6,3,1,7,8,12,13,14,15)


def native(engine,label,nodes):
    text=prices.header(label)+prices.query(label,nodes)
    return prices.cells(check_output([engine],input=text.encode(),stderr=DEVNULL))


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
    packed=[sum(q[i][j]<<(2*k) for k,i in enumerate(L)) for j in range(n)]
    nodes=[(degree,tuple(packed[t] for t in tips),children)for degree,tips,children in hierarchy_]
    method,child=prices.mode(nodes,kind=='fixed')
    check(method==kind,'unexpected literal branch classification')
    def calculate(part,label='targets'):
        return native(build/'left',label,prices.extract(nodes,part,child))
    five=calculate('all')
    solo=calculate('solo') if kind!='fixed' else None
    trim=calculate('trim') if kind=='ambiguous' else None
    uncertain=calculate('child','child') if child>=0 else None
    expected={(m,s):w for m,s,w in readings(X,L)}
    if overflow:expected={}
    full=prices.recover(nodes,(kind,child,1),five,solo,trim,uncertain)
    check(full==expected==calculate('all','child'),'different literal six-site profile')
    bridge=calculate('all','bridge')
    check(bridge=={(m,s):w for m,s,w in readings(X,(0,2,14,15))},'wrong literal bridge')
    actual=Counter()
    for x,y in product(X,Y):
        scores=tuple(min(l[i]+r[j]+(i!=j) for i in (0,1) for j in (0,1))
                     for l,r in zip(x,y,strict=True))
        actual[scores]+=1
    stats['pairs']+=sum(actual.values())
    stats[kind]+=len(X)
    root=build/'literal'
    old=root/'old'
    old.mkdir(parents=True,exist_ok=True)
    for path,fields in ((old/'d6-left.txt',[] if overflow else readings(X,L[:4])),
                        (old/'d6-pair.txt',readings(X,(0,2))),
                        (old/'d6-combined.txt',readings(Y,R[:9])),
                        (root/'d6-duo.txt',readings(X,L[4:])),
                        (root/'d6-right.txt',readings(Y,R)),
                        (root/'d6-bridge.txt',readings(X,(0,2,14,15))),
                        (root/'aligned',[(m,s,v)for (m,s),v in full.items()])):
        with path.open('w') as stream:
            prefix=[0] if path.parent==old or path.name=='aligned' else []
            print(*prefix,len(fields),*(v for row in fields for v in row),file=stream)
    (root/'d6-left.txt').write_text('')
    (root/'map0').write_text('0 0 0\n')
    (root/'map1').write_text('0\n')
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
            rows.append((126,1,len(rows)+1,0,0,0,10**18,10**18,0,0,limit-sum(floor),
                         *floor,*caps,*u,*v,0,0,0))
            answers.append(sum(w for z,w in actual.items()
                               if sum(z)<=limit and max(z[0],z[2])<=cap))
    data=''.join(' '.join(map(str,row))+'\n'for row in rows).encode()
    calls=[check_output([build/'join',old,old,root,root,root,mode],input=data,stderr=DEVNULL)
           for mode in ('0','1')]
    check(calls[0]==calls[1],'transport methods disagree on literal trees')
    header,*body=calls[0].decode().splitlines()
    check(tuple(header.split())==prices.ROW_HEADER,'literal price headings')
    for line,truth in zip(body,answers,strict=True):
        values=dict(zip(prices.ROW_HEADER,map(int,line.split()),strict=True))
        check(values['joint']>=truth and (overflow or values['joint']==truth),
              'different literal price')
        if overflow:
            check(not values['recorded'],'recorded an overflow')
            stats['conservative']+=values['joint']>truth
            stats['positive_tail']+=truth>0
            stats['overflow']+=1
        stats['prices']+=1
        stats['strict_bridge']+=values['bridge']<values['previous']
        stats['strict_joint']+=truth<values['bridge']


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
    check(stats['strict_bridge'] and stats['strict_joint'],'missing strict control')
    print('d6 literal',dict(stats),flush=True)
