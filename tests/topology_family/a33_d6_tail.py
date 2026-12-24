"""Measure the six leading omitted left readings on the A32 sample."""
from collections import Counter
from functools import lru_cache
from heapq import nlargest
from subprocess import run

from a26_marked import check,table,read
from a26_marked_check import rebuild
from a26_marked_prices import curve,hierarchy
from a27_marked_budget import local_floor
from a28_d6 import MENUS,weights,RUNS,load_raw,unpack,requests
from a31_d6 import RIGHT,layout
from a32_d6 import cells
from a33_d6 import old_rows
from a33_d6_pressure import candidates,reading,screen

SAMPLE=16384
SITES=(1707,2010,1941,1737,1638,792)
CAPS=(7,3,3,4,3,3)
ALIASES=RIGHT+(1842,634,2040)
PROJECT=tuple(range(len(RIGHT)))+(6,6,2)
TAIL='box class rank left right extra key rhs room previous three five six across joint'


def design(p,infos,top):
    domain={r:infos[r]for r in MENUS}
    prefix={r:[]for r in MENUS}
    for _,r,i,x,y,e in top:prefix[r].append((0,x,y,e))
    ids,bank=layout(domain,prefix,0,SITES)
    volume=Counter()
    for amount,r,i,x,y,e in top:volume[ids[r,x]]+=amount
    order=sorted(bank,key=lambda i:(-volume[i],i))
    # A31 sorted the old right bank by maximum junction degree.
    groups={r:[(0,*w)for w in words]for r,words in old_rows(p).items()}
    keys,other=layout(domain,groups,1,RIGHT)
    rank=sorted(other,key=lambda i:(max(n for n,t,c in other[i]),i))
    index={j:i for i,j in enumerate(rank)}
    check(len(index)==1260,'changed right keys')
    base,pair=(requests(domain,groups,RUNS[j])[0]for j in (0,2))
    old={w:(base[w],pair[w])for w in base}
    return ids,bank,order,{w:index[k]for w,k in keys.items()},old


def acquire(build,out,bank,order,reverse):
    with (build/'tail.in').open('w')as stream:
        print(6,*CAPS,file=stream)
        for i in order:
            print(len(bank[i]),file=stream)
            for degree,t,c in bank[i]:
                if reverse:t,c=t[::-1],c[::-1]
                print(len(t),len(c),*t,*c,file=stream)
    target=build/'d6-tail.txt' if reverse else out/'d6-tail.txt'
    with (build/'tail.in').open('rb') as raw,target.open('wb') as stream:
        with (build/'tail.log').open('wb') as log:
            run([build/'left'],stdin=raw,stdout=stream,stderr=log,check=True)
    if reverse:run(['cmp',target,out/'d6-tail.txt'],check=True)


def project(raw,width):
    result=[Counter()for _ in range(width)]
    for (m,s),count in raw.items():
        for i,h in enumerate(result):h[m>>(2*i)&3,s>>(4*i)&15]+=count
    return tuple(dict(t)for t in result)


def transport(A,B,D,room,replay):
    """Match new demands A to old capacities D for each right cell B.

    Each shared charge uses the greater of the left and right
    estimates. The cut counts demands below t and slots at least t.
    """
    value=0
    for (full,common),mult in B.items():
        if full>room:continue
        base=room-full
        slots=Counter()
        for (unique,shared),n in D.items():
            spare=base-unique-max(0,shared-common)
            if spare>=0:slots[spare]+=n
        if replay:
            stock=dict(A)
            best=0
            for space,n in sorted(slots.items()):
                for price in range(space,-1,-1):
                    if not n:break
                    q=min(n,stock.get(price,0))
                    if q:
                        n-=q
                        stock[price]-=q
                        best+=q
        else:
            best=min(sum(n for k,n in A.items()if k<t)+
                     sum(n for k,n in slots.items()if k>=t) for t in range(base+2))
        value+=best*mult
    return value

def rows(p,infos,out,top,design_,replay):
    ids,bank,order,keys,old=design_
    need={old[r,x] for _,r,i,x,y,e in top}
    def profiles(part,idx):
        name,_,_,caps=RUNS[part]
        mask={pair[idx]for pair in need}
        return {i:unpack(row,caps)for i,row in enumerate(load_raw(p.a28,name))if i in mask}
    base,pairs=profiles(0,0),profiles(2,1)
    wanted={keys[r,y] for _,r,i,x,y,e in top}
    with (out/'d6-tail.txt').open()as stream:
        left={i:cells(line)for i,line in zip(order,stream,strict=True)}
    with (p.a31/'d6-right.txt').open()as stream:
        right={i:cells(line)for i,line in enumerate(stream)if i in wanted}
    both=(left,right)
    sites=(SITES,ALIASES)
    index={(r,j):tuple(infos[r][2].index(s)for s in cols)
           for r in MENUS for j,cols in enumerate(sites)}

    @lru_cache(maxsize=None)
    def single(j,i):
        return project(both[j][i],6 if not j else 11)

    @lru_cache(maxsize=None)
    def local(r,j,w):
        *_,q,forces,factors=infos[r]
        h,v=hierarchy(factors[j],w)
        key=(ids,keys)[j][r,w]
        check(sum(both[j][key].values())==v,'incomplete panel')
        if replay:
            # Use all actual single-site counts to check the margins.
            for u,dist in zip(index[r,j][:11],single(j,key),strict=True):
                check({(m,s):n for m,s,n in curve(h,q[u])}==dist,'different single-site counts')
            _,fees,under,edges,(a,b),soft=local_floor(factors[j],w,q,forces,range(len(q)))
            return v,tuple((t,1 if a>>i&1 else 2 if b>>i&1 else 3,fees[i])
                           for i,t in enumerate(soft))
        _,fees=rebuild(factors[j],w,q)
        return v,tuple(reading(curve(h,col),fee)[1:] for col,fee in zip(q,fees,strict=True))

    def cost(mask,score,other,root,floor):
        if replay:
            a=min(int(not mask&k)+int(not root&k) for k in (1,2))
        else:a=int(not mask&root)
        return max(0,score+other+a-floor)

    @lru_cache(maxsize=60000)
    def hist(j,key,terms):
        batches=[Counter()for _ in ((3,5,6)if not j else (14,))]
        for (m,s),count in both[j][key].items():
            due=0
            shared=0
            for i,(k,t)in enumerate(zip(PROJECT if j else range(6),terms,strict=True),1):
                amount=cost(m>>(2*k)&3,s>>(4*k)&15,*t)
                due+=amount
                if j and k in (3,4):shared+=amount
                if not j:
                    if i==3:batches[0][due]+=count
                    if i==5:batches[1][due]+=count
            batches[-1][(due,shared) if j else due]+=count
        return batches

    @lru_cache(maxsize=60000)
    def earlier(ij,volume,terms):
        # Keep the association of the two left-only charges with those
        # on 807 and 2205. Restore the overflow at its known pair.
        i,j=ij
        stock=Counter({r[:-1]:r[-1]for r in pairs[j]})
        bins=Counter()
        reserve=volume-sum(stock.values())
        check(reserve>=0,'too many pair responses')
        bins[0,0]+=reserve
        def put(h,g,x,y,n):
            bins[cost(h,g,*terms[0])+cost(x,y,*terms[2]),0]+=n
        for a,b,c,d,e,f,g,h,n in base[i]:
            stock[a,b,e,f]-=n
            unique=cost(a,b,*terms[0])+cost(e,f,*terms[2])
            shared=cost(c,d,*terms[1])+cost(g,h,*terms[3])
            bins[unique,shared]+=n
        for (h,g,x,y),n in stock.items():
            check(n>=0,'negative pair tail')
            if n:put(h,g,x,y,n)
        check(sum(bins.values())==volume,'lost left readings')
        return bins

    fees={r:weights(p,r)for r in MENUS}
    for amount,r,i,x,y,e in top:
        n,k,cols,offers,q,forces,factors=infos[r]
        u,a=local(r,0,x)
        v,b=local(r,1,y)
        costs=[max(l[2]+t[2],l[0]+t[0]+int(not l[1]&t[1]))for l,t in zip(a,b,strict=True)]
        room=2*len(q)-k-e-sum(costs)
        previous,rem=divmod(amount,fees[r][e])
        check(room>=0 and not rem and previous>0,'wrong retained amount')
        l,rhs=ids[r,x],keys[r,y]
        limits=[]
        for j,key,opp in ((0,l,b),(1,rhs,a)):
            terms=tuple((*opp[h][:2],costs[h])for h in index[r,j])
            limits.append(hist(j,key,terms))
        three,five,six=[min(previous,v*sum(w for t,w in h.items()if t<=room))
                        for h in limits[0]]
        A,B=limits[0][-1],limits[1][0]
        if replay:
            total=sum(xw*sum(yw for (s,_),yw in B.items()if t+s<=room)for t,xw in A.items())
        else:
            total=u*v-sum(xw*yw for (s,_),yw in B.items()for t,xw in A.items()if t+s>room)
        across=min(total,previous)
        terms=tuple((*b[h][:2],costs[h])for h in (cols.index(s)for s in RUNS[0][2]))
        D=earlier(old[r,x],u,terms)
        joint=min(transport(A,B,D,room,replay),previous)
        check(previous>=three>=five>=six>=across>=joint>=0,'wrong retained comparison')
        yield (*r,i,x,y,e,l,rhs,room,previous,three,five,six,across,joint)


def calculate(p,infos,build,out,mode):
    top=nlargest(SAMPLE,candidates(p))
    spec=design(p,infos,top)
    dest=out if mode=='full' else build
    table(dest/'d6-pressure.tsv','test rank site observed hits pressure sample weight',
          list(screen(p,infos,SAMPLE)))
    if mode!='full':run(['cmp',dest/'d6-pressure.tsv',out/'d6-pressure.tsv'],check=True)
    ranking=[int(t['site'])for t in read(out,'d6-pressure.tsv')if t['test']=='left']
    check(tuple(ranking[:6])==SITES and not set(SITES)&set(ALIASES),'wrong panels')
    for replay in ((False,True)if mode=='full' else (True,)):
        acquire(build,out,spec[1],spec[2],replay)
        target=build if replay else out
        table(target/'d6-tail.tsv',TAIL,list(rows(p,infos,out,top,spec,replay)))
        if replay:run(['cmp',target/'d6-tail.tsv',out/'d6-tail.tsv'],check=True)
        else:collect(p,infos,out,build/'tail.log')
    if mode!='full':
        table(build/'d6-frontier.tsv','segment rank full_key measured_key class example keys rows '
              'previous joint',list(frontier(p,infos,out)))
        run(['cmp',build/'d6-frontier.tsv',out/'d6-frontier.tsv'],check=True)
    print('d6 retained samples',len(top),len(spec[2]),flush=True)


def frontier(p,infos,out):
    """Report where another left measurement could be avoided."""
    groups={r:[(0,*w)for w in words]for r,words in old_rows(p).items()}
    ids,_=layout({r:infos[r]for r in MENUS},groups,0,SITES)
    selected={}
    mapping={}
    fees={r:weights(p,r)for r in MENUS}
    for t in read(out,'d6-tail.tsv'):
        r=126,int(t['class'])
        i=ids[r,int(t['left'])]
        j=int(t['key'])
        check(j==mapping.setdefault(i,j),'inconsistent retained profile')
        selected[r,int(t['rank'])]=fees[r][int(t['extra'])]*int(t['joint'])
    check(len(mapping)==len(set(mapping.values())),'split retained signature')
    rows=Counter()
    before=Counter()
    after=Counter()
    examples={}
    for amount,r,h,x,y,e in candidates(p):
        i=ids[r,x]
        label='sample' if (r,h)in selected else ('cached' if i in mapping else 'unseen')
        rows[label,i]+=1
        before[label,i]+=amount
        after[label,i]+=selected.get((r,h),amount)
        examples.setdefault((label,i),(r[1],h))
    for label in ('sample','cached','unseen'):
        batch=sorted((key for key in rows if key[0]==label),key=lambda k:(-after[k],k))
        yield (label,0,-1,-1,0,0,len(batch),*(sum(c[k]for k in batch)for c in (rows,before,after)))
        for rank,k in enumerate(batch[:20],1):
            yield (label,rank,k[1],mapping.get(k[1],-1),*examples[k],1,rows[k],before[k],after[k])


def collect(p,infos,out,log):
    with (out/'d6-tail.txt').open()as stream:
        sizes=[int(line.split(None,1)[0])for line in stream]
    metrics=tuple(map(int,log.read_text().splitlines()[-1].split()))
    table(out/'d6-tail-work.tsv','keys cells stars star_cells products',
          [(len(sizes),sum(sizes),*metrics)])
    table(out/'d6-frontier.tsv','segment rank full_key measured_key class example keys rows '
          'previous joint',list(frontier(p,infos,out)))
