"""Price d6 box 126 on an extension of the exact A28 right-hand response."""
from collections import Counter
from functools import lru_cache
from hashlib import file_digest
from subprocess import PIPE, run as execute
from time import monotonic

from a26_marked import ROOT, axes, check, divided, key, read, table
from a26_marked_check import tau
from a27_marked_budget import local_floor
from a28_d6 import (MENUS, RUNS, SITES, bank_data, charts, load_raw, requests,
                     sources, terms, unpack, weights)
from a28_d6_check import records, reconcile

ADDED=(1188,657,1842)
PHYSICAL=SITES+ADDED
INITIAL=RUNS[-1][2]
PROFILES=(('first',INITIAL+(1188,)),('repeat',INITIAL+(657,)),('combined',INITIAL+(1188,657)))


def premises(data):
    p=sources(data)
    p.a28=data/'larch3-A28-B28.6yV6R34x/d6'
    for line in (ROOT/'publication/A28-B28/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        with (p.a28/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'different A28 premise')
    rows=records(p,p.a28)
    reconcile(p,rows,p.a28)
    infos={r:divided(p,r) for r in MENUS}
    for _,_,ids,_,q,_,factors in infos.values():
        check(q[ids.index(657)]==q[ids.index(1842)],'not identical projections')
        for s in ADDED:
            left={c for i,c in enumerate(q[ids.index(s)]) if factors[0][0]>>i&1}
            check(len(left)==1 and 3 not in left,'different left color')
    return p,infos,rows


def native(engine,width,menus):
    lines=[str(width)]
    for nodes in menus.values():
        lines.append(str(len(nodes)))
        for _,tips,ch in nodes:
            lines.append(' '.join(map(str,(len(tips),len(ch),*tips,*ch))))
    result=execute([engine],input=('\n'.join(lines)+'\n').encode(),stdout=PIPE,stderr=PIPE,check=True)
    stats=tuple(map(int,result.stderr.split()))
    check(len(stats)==3,'bad native statistics')
    response={}
    for i,line in zip(menus,result.stdout.splitlines(),strict=True):
        n,*values=map(int,line.split())
        it=iter(values)
        response[i]=tuple(zip(it,it,it,strict=True))
        check(n==len(response[i]),'truncated native response')
    return response,stats


def layout(infos,ranks,sites):
    return requests(infos,ranks,('response',1,sites,(8,)*len(sites)))[:2]


def acquire(engine,infos,ranks,out):
    summary=[]
    for name,sites in PROFILES:
        ids,menus=layout(infos,ranks,sites)
        start=monotonic()
        response,stats=native(engine,len(sites),menus)
        elapsed=monotonic()-start
        row=(name,len(ids),len(menus),sum(map(len,response.values())),*stats)
        summary.append(row)
        print(*row,round(elapsed,2),'seconds',flush=True)
        with (out/f'd6-{name}.txt').open('w') as stream:
            for i,cells in response.items():
                print(i,len(cells),*(x for entry in cells for x in entry),file=stream)
    table(out/'d6-profiles.tsv','profile words keys cells stars star_cells products',summary)


def load_data(p,infos,ranks,out):
    left,right=bank_data(infos,ranks,p.a28)
    bank=[]
    reports=read(out,'d6-profiles.tsv')
    for (name,sites),row in zip(PROFILES,reports,strict=True):
        ids,menus=layout(infos,ranks,sites)
        entries=[unpack(r,[8]*len(sites)) for r in load_raw(out,name)]
        check(row['profile']==name and tuple(int(row[tag]) for tag in ('words','keys','cells'))==
              (len(ids),len(menus),sum(map(len,entries))) and len(menus)==len(entries),
              'different profile inventory')
        bank.append({k:entries[i] for k,i in ids.items()})
    one,two,full=bank
    for word,cells in full.items():
        # Both separate acquisitions and the prior A28 response must
        # be exact marginals, including every minimizing root mask.
        base,first,repeat=Counter(),Counter(),Counter()
        for cell in cells:
            old=cell[:10]
            n=cell[-1]
            base[old]+=n
            first[old+cell[10:12]]+=n
            repeat[old+cell[12:14]]+=n
        for expected,known in zip((base,first,repeat),(right,one,two)):
            check(expected=={t[:-1]:t[-1] for t in known[word]},'changed named marginal')
    return left,full


def get_caps(p,ref,info,rows):
    sites=[info[2][i] for i in axes(info,ref)]
    slots=[sites.index(i) if i!=735 else None for i in PHYSICAL]
    wanted={r[1:3] for r in rows}
    result={}
    for x,y,d,caps in charts(p,ref):
        if (x,y) in wanted:
            check((x,y) not in result,'duplicate chart pair')
            result[x,y]=tuple(caps[i] if i is not None else -1 for i in slots)
    check(result.keys()==wanted,'missing A26 witness pair')
    return result


@lru_cache(maxsize=40000)
def schedule(E,F,ii,free):
    """Reserve every residual crossing on each side.

    Only tests omitting sites incident to E or F can improve the
    all-sites allowance. At equal allowance retain the smaller omission.
    """
    touched=0
    for e in E+F:touched|=e
    bits=tuple(1<<j for j in ii)
    active=tuple(i for i,b in enumerate(bits) if touched&b)
    def remaining(skip):
        return free-sum(tau(tuple(e for e in G if not e&skip)) for G in (E,F))
    U=sum(bits[i] for i in (0,2,4,5,6))
    S=U|bits[1]|bits[3]
    extra=tuple(sum(bits[7+i] for i in range(3) if j>>i&1) for j in range(8))
    old=tuple(remaining(U|m) for m in extra)
    new=tuple(remaining(S|m) for m in extra)
    full=S|extra[-1]
    more=[]
    if active and remaining(0)<new[7]:
        for m in range(1,1<<len(active)):
            omit=tuple(j for k,j in enumerate(active) if m>>k&1)
            room=remaining(full^sum(bits[j] for j in omit))
            if room<new[7] and not any(h==room and t&m==t for t,h,_ in more):
                more.append((m,room,omit))
    return old,new,tuple((h,g) for m,h,g in more)


def budget(a,b,ii,limit):
    x,u,o,E,(l,r),_=a
    y,v,p,F,(s,t),_=b
    miss=((l&t)|(r&s))&~(o|p)
    fees=tuple(f+g+((miss>>j)&1) for f,g,j in zip(u,v,ii,strict=True))
    schedules=schedule(tuple(e for e in E if not e&miss),tuple(e for e in F if not e&miss),
                       ii,limit-x-y-miss.bit_count())
    return fees,schedules


def responses(left,right):
    @lru_cache(maxsize=50000)
    def first(word,t):
        _,cells,rest=left[word]
        (f,u,h),(g,v,k)=t
        out=Counter()
        for a,b,c,d,e,l,m,n,w in cells:
            x=b+(not a&u)
            y=l+(not e&v)
            if x<=h and y<=k:
                out[max(0,x-f),max(0,y-g),0,c,d,m,n]+=w
        for a,b,e,l,w in rest:
            x=b+(not a&u)
            y=l+(not e&v)
            if x<=h and y<=k:
                # A28 residual left bucket. Either a known score already
                # overflowed, or one of the two shared scores costs >= 5.
                flag=1 if b>4 or l>5 else 2
                out[max(0,x-f),max(0,y-g),flag,0,0,0,0]+=w
        return tuple((*k,n) for k,n in out.items())
    @lru_cache(maxsize=50000)
    def second(word,context):
        (f,u,h),(g,v,k),(p,m,n),a1188,b657=context
        out=Counter()
        for a,b,c,d,e,l,s,t,q,r,i,j,o,z,w in right[word]:
            x=b+(not a&u)
            y=d+(not c&v)
            cost=l+(not e&m)
            if x<=h and y<=k and cost<=n:
                # The last value is the whole score at both 657 and 1842.
                out[max(0,x-f),max(0,y-g),max(0,cost-p),q,r,s,t,
                    j+(not i&a1188),z+(not o&b657)]+=w
        return tuple((*k,n) for k,n in out.items())
    return first,second


@lru_cache(maxsize=100000)
def additions(a,b,floors,caps,paid,spent,old,new):
    """Test every actual extension. A pair also needs both singleton tests."""
    x,y,z=(max(0,s-h) for s,h in zip((a,b,b),floors))
    def fits(i,cost):
        return paid+cost<=old[i] and spent+cost<=new[i]
    first=a<=caps[0] and fits(1,x)
    second=b<=caps[1] and fits(2,y)
    third=b<=caps[2] and fits(4,z)
    ab=first and second and fits(3,x+y)
    ac=first and third and fits(5,x+z)
    bc=second and third and fits(6,y+z)
    one=first and second and third
    two=ab and ac and bc
    hit=two and fits(7,x+y+z)
    active=(first,second,third,ab,ac,bc,one,two,hit)
    return tuple(i for i,test in enumerate(active) if test),(x,y,z)


def mixed_cost(flag,a,b,c,d,u,v,w,z,first,second):
    # Each tuple is one simultaneous pair of lower bounds on the excess
    # at 807 and 2205. A row is counted once even if two explanations fit.
    f,h,m,x=first
    g,k,n,y=second
    if not flag:
        i=b+v+(not a&u)
        j=d+z+(not c&w)
        return ((max(0,i-f),max(0,j-g)),) if i<=h and j<=k else ()
    i=x+v+(not u&m)
    j=y+z+(not w&n)
    if i>h or j>k:return ()
    X,Y=max(0,i-f),max(0,j-g)
    if flag==1:return ((X,Y),)
    out=[]
    if v+5<=h:out.append((max(0,v+5-f),Y))
    if z+5<=k:out.append((X,max(0,z+5-g)))
    return out


@lru_cache(maxsize=80000)
def join(left,right,first,second,floors,caps,bills):
    old,new,more=bills
    total=0
    counts=[0]*10
    for L0,L2,flag,a,b,c,d,x in left:
        fee=L0+L2
        if fee>old[0]:continue
        for R4,R5,R6,u,v,w,z,A,B,y in right:
            paid=fee+R4+R5+R6
            if paid>old[0]:continue
            options=mixed_cost(flag,a,b,c,d,u,v,w,z,first,second)
            if not options:continue
            spent=paid+min(i+j for i,j in options)
            if spent>new[0]:continue
            weight=x*y
            total+=weight
            active,extra=additions(A,B,floors,caps,paid,spent,old,new)
            for i in active:counts[i]+=weight
            if active and active[-1]==8:
                if more:
                    for m807,m2205 in options:
                        allpaid=paid+m807+m2205+sum(extra)
                        if allpaid>new[7]:continue
                        values=(L0,m807,L2,m2205,R4,R5,R6,*extra)
                        if all(allpaid-room<=sum(values[j] for j in omitted) for room,omitted in more):
                            break
                    else:continue
                counts[9]+=weight
    return total,tuple(counts)


STAGES=('previous','first','s657','s1842','best_one','first657','first1842','twins',
        'best_two','same_one','same_two','ten','joint')


def quote(ref,lookup,left,right,ii,limit,caps,row):
    _,x,y,e,t,old,new,h,ok,wide,local,edge,prev=row
    f,bills=budget(left,right,ii,limit-e)
    check(ok and (old,new)==(bills[0][0],bills[1][0]),'different A28 rooms')
    hard=tuple(h if i==2 else cap-e for i,cap in enumerate(caps))
    lt=terms(right,ii,f,hard,(0,2))
    rt=terms(left,ii,f,hard,(4,5,6,7,8))
    L=lookup[0]((ref,x),lt)
    R=lookup[1]((ref,y),rt[:3]+(rt[3][1],rt[4][1]))
    def mixed(j):
        mask=terms(left,ii,f,hard,(j,))[0][1]
        return f[j],hard[j],mask,left[5][ii[j]]
    raw,counts=join(L,R,mixed(1),mixed(3),f[7:],hard[7:],bills)
    check(min(raw,wide)==prev,('changed A28 base',ref,x,y,e,raw,wide,prev))
    a,b,c,ab,ac,bc,one,two,ten,joint=[min(prev,q) for q in counts]
    values=(prev,a,b,c,min(a,b,c),ab,ac,bc,min(ab,ac,bc),one,two,ten,joint)
    check(0<=joint<=ten<=two<=min(ab,ac,bc,one) and one<=min(a,b,c),'nonmonotone response')
    return values


def process(p,infos,groups,out):
    data=load_data(p,infos,groups,out)
    start=monotonic()
    for ref,info in infos.items():
        _,k,ids,_,q,forces,factors=info
        ii=tuple(ids.index(s) for s in PHYSICAL)
        rows=groups[ref]
        caps=get_caps(p,ref,info,rows)
        sides=[]
        for j,factor in enumerate(factors):
            words={item[1+j] for item in rows}
            sides.append({w:local_floor(factor,w,q,forces,ii) for w in sorted(words)})
        lookup=responses(*data)
        print(*ref,'floors ready',round(monotonic()-start,1),flush=True)
        for i,row in enumerate(rows,1):
            _,x,y,e,*_=row
            values=quote(ref,lookup,sides[0][x],sides[1][y],ii,
                         2*len(q)-k,caps[x,y],row)
            yield (*ref,i,x,y,e,*values)
        print(*ref,'priced',round(monotonic()-start,1),flush=True)
        for fun in (*lookup,join,additions,schedule):fun.cache_clear()


# Each new response table is computed once. The later tests reuse its
# entries and continue to intersect the previous incumbent per witness.
ACTIONS=(('1188','first','first'),('657','s657','repeat'),('1842','s1842','-'),
         ('657+1842','twins','-'),('1188+657','first657','combined'),
         ('1188+1842','first1842','-'),('single_intersection','same_one','-'),
         ('pair_intersection','same_two','-'),('triple','ten','-'),
         ('all_subsets','joint','-'))
ROW_HEADER=('box','class','rank','left','right','extra',*STAGES)


def materialize(p,infos,groups,out):
    with (out/'d6-rows.tsv').open('w') as stream:
        print(*ROW_HEADER,sep='\t',file=stream)
        for row in process(p,infos,groups,out):
            print(*row,sep='\t',file=stream)


def details(out):
    with (out/'d6-rows.tsv').open() as stream:
        check(tuple(stream.readline().split())==ROW_HEADER,'row headings')
        for line in stream:
            b,c,i,x,y,e,*v=map(int,line.split())
            check(len(v)==len(STAGES) and min(v)==v[-1]>=0 and max(v)==v[0],
                  'wrong per-row bounds')
            yield (b,c),i,x,y,e,v


def report(p,out):
    base={key(r):int(r['joint']) for r in read(p.a28,'d6-ledgers.tsv')}
    prices={(key(r),int(r['extra'])):r for r in read(p.a28,'d6-receipts.tsv')}
    n=len(STAGES)
    width=n+len(ACTIONS)
    amounts={k:[int(r['untouched'])]*width for k,r in prices.items()}
    at=[STAGES.index(field) for _,field,_ in ACTIONS]
    improved=[0]*len(ACTIONS)
    summary=Counter()
    bands=('priced','next','rest')
    money={r:weights(p,r) for r in MENUS}
    weighted={(r,b):[0]*n for r in MENUS for b in bands}
    number=0
    for ref,rank,x,y,e,v in details(out):
        number+=1
        found=v[0]
        for j,index in enumerate(at):
            if v[index]<found:
                found=v[index]
                improved[j]+=1
            v.append(found)
        volume=amounts[ref,e]
        for j,q in enumerate(v):volume[j]+=q
        b='priced' if rank<=10000 else 'next' if rank<=20000 else 'rest'
        portion=weighted[ref,b]
        copies=money[ref][e]
        for j,q in enumerate(v[:n]):portion[j]+=copies*q
        for j,item in enumerate((1,v[1]<v[0],v[2]<v[0],v[3]<v[0],v[7]<min(v[2],v[3]),
                                 v[8]<v[4],v[9]<v[4],v[10]<min(v[8],v[9]),
                                 v[11]<v[10],v[12]<v[11],v[12]<v[0],v[12]==0)):
            summary[ref,b,j]+=item
    for k,r in prices.items():
        check(amounts[k][0]==int(r['joint']),'prior regional total')
    titles='rows first s657 s1842 twin_gain pair_gain same_one same_two triple closure improved zero'
    table(out/'d6-sweep.tsv','box class ranks '+titles,[
        (*ref,b,*(summary[ref,b,j] for j in range(len(titles.split()))))
        for ref in MENUS for b in bands])
    table(out/'d6-bands.tsv','box class ranks '+' '.join(STAGES),[
        (*ref,b,*weighted[ref,b]) for ref in MENUS for b in bands])
    table(out/'d6-receipts.tsv','box class k extra untouched '+' '.join(STAGES),[
        (*ref,prices[ref,e]['k'],e,prices[ref,e]['untouched'],*v[:n])
        for (ref,e),v in sorted(amounts.items())])
    ledger=[]
    progress=[]
    for a,prev in sorted(base.items()):
        ref=p.refs[a]
        values=[prev]*width
        if ref in MENUS:
            k=min(p.meta[t] for t in p.aliases[ref])
            raw=[0]*width
            for i,copies in enumerate(p.copies[a]):
                for j,q in enumerate(amounts[ref,p.meta[a]+i-k]):
                    raw[j]+=q*p.ways[a]*copies
            check(raw[0]==prev,'unexpected class clipping')
            values=list(map(min,values,raw))
        ledger.append((*a,*values[:n]))
        progress.append([prev]+values[n:])
    table(out/'d6-ledgers.tsv','box class '+' '.join(STAGES),ledger)
    totals=[sum(t[i] for t in ledger) for i in range(2,len(ledger[0]))]
    for j,end in enumerate(totals):
        check(totals[0]-end==sum(v[0]-v[j] for v in weighted.values()),'wrong rank attribution')
    table(out/'d6-final.tsv','classes improved zero '+' '.join(STAGES),
          [(len(ledger),sum(r[-1]<r[2] for r in ledger),sum(not r[-1] for r in ledger),*totals)])
    profiles={r['profile']:r for r in read(out,'d6-profiles.tsv')}
    actions=[]
    for j,(name,field,algo) in enumerate(ACTIONS):
        work=int(profiles[algo]['products']) if algo!='-' else 0
        start=sum(t[j] for t in progress)
        end=sum(t[j+1] for t in progress)
        actions.append((name,algo,work,number,improved[j],sum(t[j+1]<t[j] for t in progress),
                        start,end,start-end))
    check(actions[-1][-2]==totals[-1],'incumbent mismatch')
    table(out/'d6-actions.tsv',
          'action profile new_products rows improved classes before after saved',actions)
    print('d6 upper',totals[-1],flush=True)


def run(p,infos,groups,out,engine):
    acquire(engine,infos,groups,out)
    materialize(p,infos,groups,out)
    report(p,out)
