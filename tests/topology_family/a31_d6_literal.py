"""Small labelled trees, explicit covers and transport controls for d6."""
from collections import Counter
from itertools import product
from random import Random
from subprocess import check_output, DEVNULL

from a15_marked_oracle import sides, trees
from a26_marked import check
from a27_marked_check import sankoff
from a28_d6 import unpack
from a29_d6_literal import messages
from a31_d6 import CAPS, ROW_HEADER

L=(0,1,2,3,14,15)
R=(4,5,6,3,1,7,8,12,13,14,15)


def readings(menu,indices):
    def pack(row):
        return (sum(v<<(2*j) for j,v in enumerate(row[:-1:2])),
                sum(v<<(4*j) for j,v in enumerate(row[1:-1:2])),row[-1])
    return [pack(r) for r in messages(menu,indices)]


def native(build,q,indices,blocks):
    data=['6 '+' '.join(map(str,CAPS)) if indices==L else '11',str(len(blocks))]
    for tips,children in blocks:
        colors=[sum(q[i][k]<<(2*j) for j,i in enumerate(indices)) for k in tips]
        data.append(' '.join(map(str,(len(tips),len(children),*colors,*children))))
    engine=build/('left' if indices==L else 'right')
    raw=check_output([engine],input=('\n'.join(data)+'\n').encode(),stderr=DEVNULL)
    n,*values=map(int,raw.split())
    check(len(values)==3*n,'wrong literal shape')
    it=iter(values)
    return list(zip(it,it,it,strict=True))


def literal_case(build,nested,tail,stats):
    seq=('112212222','221231121','121232222','321122312','111111212',
         '222221223','111111221','111111232','222221122','222221122',
         '222221122','111111221','222221212','222222112','121112112','112212122')
    n=10 if tail else 5
    q=[]
    for i,s in enumerate(seq):
        first=''.join(v*2 for v in s[:5]) if tail else s[:5]
        if tail and i in (1,3):first='1'*10
        if i in tail:first='12'*5
        q.append(tuple(map(int,first+s[5:])))
    def duplicate(t):
        if isinstance(t,int):
            bit=1<<(2*(t.bit_length()-1))
            return bit,bit*2
        return tuple(map(duplicate,t))
    words=[t for t in trees(15<<n) if not nested or (3<<n) in sides(t)[1]]
    A=[[sankoff(duplicate(t) if tail else t,col) for col in q] for t in trees(31)]
    B=[[sankoff(t,col) for col in q] for t in words]
    l=[((2*i,2*i+1),()) for i in range(5)]+[((),range(5))] if tail else [(range(5),())]
    r=[((n,n+1),()),((n+2,n+3),(0,))] if nested else [(range(n,n+4),())]
    x,y=native(build,q,L,l),native(build,q,R,r)
    expected=readings(A,L)
    allowed=[c for c in expected if all((c[1]>>(4*j)&15)<=v for j,v in enumerate(CAPS))]
    check(sorted(x)==sorted(allowed) and sorted(y)==sorted(readings(B,R)),
          'literal joint responses differ from Sankoff')
    check(bool(x)==(not tail),'invalid overflow fixture')
    check(sorted(unpack(y,[7]*11))==sorted(messages(B,R)),'wrong packed reading')
    tmp=build/'literal'
    tmp.mkdir(exist_ok=True)
    for name,cells in (('left',x),('duo',readings(A,L[4:])),('right',y)):
        with (tmp/f'd6-{name}.txt').open('w') as stream:
            print(len(cells),*(v for t in cells for v in t),file=stream)
    old=tmp/'old'
    old.mkdir(exist_ok=True)
    for name,cells in (('left',[] if tail else readings(A,L[:4])),
                       ('pair',readings(A,(0,2))),('combined',readings(B,R[:9]))):
        with (old/f'd6-{name}.txt').open('w') as stream:
            print(0,len(cells),*(v for t in cells for v in t),file=stream)
    (tmp/'map0').write_text('0 0 1\n')
    (tmp/'map1').write_text('0\n')
    def minima(menu):
        for cells in zip(*menu,strict=True):
            a,b=map(min,zip(*cells,strict=True))
            yield min(a,b)*4+(a<=b)+2*(b<=a)
    soft=[tuple(minima(m)) for m in (A,B)]
    floor=tuple(a//4+b//4+int(not a&b&3) for a,b in zip(*soft))
    literal=Counter()
    for a,b in product(A,B):
        z=tuple(min(l[i]+r[j]+(i!=j) for i in (0,1) for j in (0,1))
                for l,r in zip(a,b))
        literal[z]+=1
    stats['pairs']+=sum(literal.values())
    lines=[]
    truth=[]
    for limit in range(sum(floor),max(map(sum,literal))+1):
        for cap in (3,7):
            caps=(7,cap,7,3 if tail else 7)+(20,)*8
            def feasible(panel):
                return sum(n for z,n in literal.items()
                           if all(z[j]<=h for j,h in enumerate(caps)) and sum(z[i] if i in panel else floor[i] for i in range(16))<=limit)
            tight=feasible(set(range(16)))
            earlier=feasible(set(range(14)))
            marginal=[feasible(set(range(14))|{i}) for i in (14,15)]
            # Keep 2205 constant on the left in the tail controls.
            # Its cap of three rules out a hidden overflow there.
            lines.append((126,1,len(lines)+1,0,0,0,10**18,earlier,0,0,
                          limit-sum(floor),*floor,*caps,*soft[0],*soft[1],0,0,0))
            truth.append((earlier,*marginal,tight))
    data=''.join(' '.join(map(str,t))+'\n' for t in lines).encode()
    calls=[]
    for mode in ('0','1'):
        calls.append(check_output([build/'join',old,old,tmp,tmp,mode],input=data,stderr=DEVNULL))
    check(calls[0]==calls[1],'literal replay mismatch')
    header,*body=calls[0].decode().splitlines()
    check(tuple(header.split())==ROW_HEADER,'native literal header')
    for line,(base,first,second,answer) in zip(body,truth,strict=True):
        row=dict(zip(ROW_HEADER,map(int,line.split()),strict=True))
        check(row['joint']>=answer and (tail or row['joint']==answer) and row['both960']>=first and row['both1815']>=second
              and row['directed']>=answer and row['previous']==base,
              ('literal pair count mismatch',row,answer))
        stats['prices']+=1
        stats['strict_alignment']+=row['joint']<row['directed']
        if tail:
            stats['tail_overcount']+=row['joint']>answer
            stats['tail_positive']+=answer>0


def subsets(s):
    v=s
    while True:
        yield v
        if not v:break
        v=(v-1)&s


def covers(edges,omit,blocked=0):
    candidates=0
    rest=[e for e in edges if not e&omit]
    for e in rest:candidates|=e
    return min((mask.bit_count() for mask in subsets(candidates&~blocked)
                if all(mask&e for e in rest)),default=1000)


def controls(build,stats):
    rng=Random(9601815)
    active=(0,1,2,3,14,15)
    full=65535
    observed=sum(1<<j for j in active)
    plans=[(0,0),(2,1<<1|1<<17),(1,1<<14|1<<16)]
    records=[]
    expected=[]
    for _ in range(64):
        pairs=(((0,16),(2,3),(15,17),(14,18)),((0,2),(1,16),(15,17),(3,14)))
        graphs=[[1<<i|1<<j for i,j in g] for g in pairs]
        minimum=[rng.choice(tuple(subsets(observed))) for i in range(2)]
        due=[rng.randrange(3) if j in active else 0 for j in range(16)]
        def expense(x):return sum(due[i] for i in active if x>>i&1)
        def charges(subset,support,gain):
            return gain+expense(subset)+sum(covers(g,support|subset) for g in graphs)
        subsets_=[]
        for panel in (16383,32767,49151,full):
            tests=[(charges(t,s,g),t,g) for g,s in plans for t in subsets(panel&observed&~s)]
            subsets_.append(tests)
        directional=max(g+expense(observed&~s)+sum(covers(G,s|(full^m),m)
                        for G,m in zip(graphs,minimum)) for g,s in plans)
        allowances=[max(x for x,t,g in tests) for tests in subsets_]
        for free in range(min(allowances)-1,max(allowances)+2):
            verdicts=[]
            for tests in subsets_:
                passed=all(x<=free for x,t,g in tests)
                small=all(x<=free for x,t,g in tests if t.bit_count()<=max(0,free-g+1))
                check(passed==small,'large obstruction with no small witness')
                verdicts.extend((int(passed),)*2)
            verdicts.extend((int(directional<=free),)*2)
            graph_fields=[v for G in pairs for v in (len(G),*(x for e in G for x in e))]
            tariffs=[v for g,s in plans[1:] for v in (g,0,s)]
            records.append((1,*([0]*10),free,*([0]*60),*graph_fields,len(plans)-1,
                            *tariffs,*due,*minimum))
            expected.append(verdicts)
            stats['obstruction_trials']+=1
            stats['strict_direction']+=directional>free>=max(allowances)
    for _ in range(128):
        # Exhaustive injection of labelled items, independent of flow
        # and weighted neighborhood cuts. Include unusable left items.
        n=rng.randrange(1,5)
        stock=[rng.randrange(1,3) for _ in range(n)]
        orders=Counter(rng.randrange(1<<n) for j in range(7))
        def literal(todo,left):
            if not todo:return 0
            best=literal(todo[1:],left)
            for i,c in enumerate(left):
                if c and todo[0]>>i&1:
                    rest=left[:i]+[c-1]+left[i+1:]
                    best=max(best,1+literal(todo[1:],rest))
            return best
        value=literal(list(orders.elements()),stock)
        records.append((2,n,len(orders),*stock,*(v for r in orders.items() for v in r)))
        expected.append([value,value])
        stats['transport_trials']+=1
    data=''.join(' '.join(map(str,t))+'\n' for t in records).encode()
    out=check_output([build/'join','--trials'],input=data)
    for line,wanted in zip(out.splitlines(),expected,strict=True):
        check(list(map(int,line.split()))==wanted,'literal obstruction or transportation mismatch')


def literal(build):
    stats=Counter()
    controls(build,stats)
    for nested,tail in ((False,()),(True,()),(False,(0,)),(False,(1,))):
        literal_case(build,nested,tail,stats)
    check(stats['strict_direction'] and stats['strict_alignment'] and stats['tail_positive'],'missing strict control')
    print('d6 literal',dict(stats),flush=True)
