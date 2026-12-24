"""Re-use right responses under different left masks in d6 box 126."""
from collections import Counter
from functools import lru_cache
from hashlib import file_digest
from time import monotonic

from a26_marked import ROOT, axes, check, key, read, table
from a26_marked_check import tau
from a27_marked_budget import local_floor
from a28_d6 import MENUS, charts, load_raw, terms, unpack, weights
import a29_d6 as prior

ADDED=(634,2040,786,1134)
PHYSICAL=prior.PHYSICAL+ADDED
READINGS=prior.PROFILES[-1][1]+ADDED[2:]
PROFILES=(('s786',READINGS[:-1]),('s1134',READINGS[:-2]+(1134,)),('combined',READINGS))
# Bit numbers index ADDED. Each panel also contains A29's ten sites.
PANELS=(0,1,2,3,7,11,15)
STAGES=('previous','s634','s2040','best_one','same_one','pair',
        's786','s1134','best_new','same_new','both','joint')
ROW_HEADER=('box','class','rank','left','right','extra',*STAGES)


def premises(data):
    p,infos,groups=prior.premises(data)
    p.a29=data/'larch3-A29-B29.mhdFDpuN/d6'
    for line in (ROOT/'publication/A29-B29/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        with (p.a29/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'different A29 premise')
    for info in infos.values():
        _,_,ids,_,q,_,factors=info
        def colors(site,side):
            return tuple(c for j,c in enumerate(q[ids.index(site)]) if factors[side][0]>>j&1)
        for target,source in ((634,657),(2040,192)):
            check(colors(target,1)==colors(source,1),'different right reading')
            check(Counter(colors(target,0))=={1:1,2:29},'different left singleton')
        for site in ADDED[2:]:
            check(set(colors(site,0))=={2},'nonconstant new left color')
    return p,infos,groups


def profile(engine,infos,groups,out,name,sites,reverse=False):
    ids,menus=prior.layout(infos,groups,sites)
    if reverse:
        menus={i:[(n,tips[::-1],children[::-1]) for n,tips,children in nodes]
               for i,nodes in menus.items()}
    start=monotonic()
    cells,stats=prior.native(engine,len(sites),menus)
    row=(name,len(ids),len(menus),sum(map(len,cells.values())),*stats)
    print(*row,round(monotonic()-start,1),'seconds',flush=True)
    if reverse:
        known,=[r for r in read(out,'d6-profiles.tsv') if r['profile']==name]
        check(tuple(known.values())==tuple(map(str,row)),'different native work')
        for expected,record in zip(cells.values(),load_raw(out,name),strict=True):
            check(record==expected,'permuted native response')
        return
    with (out/f'd6-{name}.txt').open('w') as stream:
        for i,entries in cells.items():
            print(i,len(entries),*(x for item in entries for x in item),file=stream)
    return row


def acquire(engine,infos,groups,out):
    summary=[profile(engine,infos,groups,out,*spec) for spec in PROFILES]
    table(out/'d6-profiles.tsv','profile words keys cells stars star_cells products',summary)


def load_data(p,infos,groups,out):
    left,old=prior.load_data(p,infos,groups,p.a29)
    ids,menus=prior.layout(infos,groups,READINGS)
    entries=[]
    projections=[]
    for raw in load_raw(out,'combined'):
        cells=unpack(raw,[8]*len(READINGS))
        projection=Counter()
        for row in cells:projection[row[:14]]+=row[-1]
        entries.append(cells)
        projections.append(projection)
    stats=read(out,'d6-profiles.tsv')[-1]
    check((len(ids),len(menus),sum(map(len,entries)))==
          tuple(int(stats[s]) for s in ('words','keys','cells')) and
          len(entries)==len(menus),'wrong right response dimensions')
    for key_,i in ids.items():
        check(projections[i]=={t[:-1]:t[-1] for t in old[key_]},'changed named marginal')
    return left,{k:entries[i] for k,i in ids.items()}


def check_projections(infos,groups,out,right):
    """Compare separate native acquisitions on the very same right words."""
    for (name,sites),row in zip(PROFILES[:-1],read(out,'d6-profiles.tsv')[:-1],strict=True):
        ids,menus=prior.layout(infos,groups,sites)
        cells=[unpack(r,[8]*len(sites)) for r in load_raw(out,name)]
        check(row['profile']==name and tuple(int(row[tag]) for tag in ('words','keys','cells'))==
              (len(ids),len(menus),sum(map(len,cells))) and len(menus)==len(cells),
              'wrong profile dimensions')
        offset=2*READINGS.index(sites[-1])
        seen=set()
        for word,i in ids.items():
            token=id(right[word]),i
            if token in seen:continue
            seen.add(token)
            margin=Counter()
            for v in right[word]:
                margin[v[:14]+v[offset:offset+2]]+=v[-1]
            check(margin=={v[:-1]:v[-1] for v in cells[i]},'changed singleton response')
        del cells


def get_caps(p,ref,info,rows):
    sites=[info[2][i] for i in axes(info,ref)]
    slots=[sites.index(i) if i!=735 else None for i in PHYSICAL[:12]]
    wanted={r[1:3] for r in rows}
    result={}
    for x,y,d,caps in charts(p,ref):
        if (x,y) in wanted:
            check((x,y) not in result,'duplicate chart pair')
            result[x,y]=tuple(caps[i] if i is not None else -1 for i in slots)
    check(result.keys()==wanted,'missing A26 witness pair')
    return result


@lru_cache(maxsize=60000)
def schedule(E,F,ii,free,offers):
    """For every panel retain all necessary subset bills.

    A test excluding a site that touches no residual crossing is weaker
    than the same test including it. Price all remaining omissions.
    """
    touched=0
    for edge in E+F:touched|=edge
    bits=tuple(1<<j for j in ii)
    def rules(panel,credit=0,support=0):
        chosen=tuple(i for i,v in enumerate(bits) if
                     (i<10 or panel>>(i-10)&1) and not v&support)
        active=tuple(i for i in chosen if bits[i]&touched)
        scope=support|sum(bits[i] for i in chosen)
        fixed=tuple(i for i in range(len(bits)) if i not in chosen)
        def price(mask):
            return free-credit-sum(tau(tuple(e for e in G if not e&mask)) for G in (E,F))
        basic=price(scope)
        tests=[(0,basic,fixed)]
        if active and price((scope&~touched)|support)<basic:
            for m in range(1,1<<len(active)):
                subset=tuple(i for k,i in enumerate(active) if m>>k&1)
                room=price(scope^sum(bits[i] for i in subset))
                if not any(h==room and t&m==t for t,h,_ in tests):
                    tests.append((m,room,fixed+subset))
        return tuple((h,g) for t,h,g in tests)
    menus=tuple(rules(m) for m in PANELS)
    tighter=[]
    for credit,mask in offers:
        # The panel already requires all of its own subsets. A support
        # with no gain over J cannot improve the corresponding subset.
        if credit<=0:continue
        for room,omit in rules(15,credit,mask):
            if room<menus[-1][0][0]:tighter.append((room,omit))
    return menus,tuple(sorted(set(tighter)))


def side(factor,w,q,forces,ii,offers):
    x,fees,o,E,root,soft=local_floor(factor,w,q,forces,tuple(range(len(q))))
    charges=tuple(sum(fees[j] for j in use) for use in offers)
    return x,tuple(fees[j] for j in ii),o,E,root,soft,charges


def budget(a,b,ii,limit,offers):
    x,u,o,E,(l,r),_,left=a
    y,v,p,F,(s,t),_,right=b
    miss=((l&t)|(r&s))&~(o|p)
    fees=tuple(f+g+((miss>>j)&1) for f,g,j in zip(u,v,ii,strict=True))
    plans=[]
    for (g,m),old,new in zip(offers,left,right,strict=True):
        credit=g+2*m.bit_count()-old-new-(m&miss).bit_count()
        if credit>0:plans.append((credit,m))
    rules=schedule(tuple(e for e in E if not e&miss),tuple(e for e in F if not e&miss),
                   ii,limit-x-y-miss.bit_count(),tuple(plans))
    return fees,rules


def root_cost(mask,score,opposite):
    return score+int(not mask&opposite)


def responses(left,right):
    first=prior.responses(left,{})[0]
    # The other side of 634 and 2040 has score one. Its root can be
    # ambiguous. Reuse 657 and 192 only before joining that edge.
    @lru_cache(maxsize=16000)
    def colored(word,masks):
        out=Counter()
        for a,b,c,d,e,l,s,t,q,r,i,j,o,z,f,g,h,k,w in right[word]:
            values=(root_cost(a,b,masks[0]),root_cost(c,d,masks[1]),root_cost(e,l,masks[2]),
                    root_cost(i,j,masks[3]),root_cost(o,z,masks[4]),root_cost(o,z,masks[4]),
                    1+root_cost(o,z,masks[5]),1+root_cost(e,l,masks[6]),
                    root_cost(f,g,2),root_cost(h,k,2))
            out[values,(q,r,s,t)]+=w
        return tuple((v,c,n) for (v,c),n in out.items())
    @lru_cache(maxsize=30000)
    def second(word,masks,floors,caps,room):
        out=Counter()
        for values,shared,n in colored(word,masks):
            if any(values[i]>caps[i] for i in range(6)):continue
            due=tuple(max(0,s-f) for s,f in zip(values,floors,strict=True))
            spend=sum(due[:6])
            if spend>room:continue
            hard=int(values[6]<=caps[6])+2*int(values[7]<=caps[7])
            out[spend,due,shared,hard]+=n
        return tuple((*k,n) for k,n in out.items())
    return first,second, colored


def fits(values,paid,rules):
    for room,omit in rules:
        if paid>room and paid-room>sum(values[i] for i in omit):return False
    return True


@lru_cache(maxsize=120000)
def permitted(values,hard,bills):
    menus,more=bills
    total=sum(values)
    if not fits(values,total,menus[0]):return 0
    hits=1
    for i,test in enumerate(menus[1:],1):
        need=PANELS[i]&3
        if hard&need==need and fits(values,total,test):hits|=1<<i
    if hits&64 and fits(values,total,more):hits|=128
    return hits


@lru_cache(maxsize=50000)
def join(left,right,first,second,bills):
    room=bills[0][0][0][0]
    counts=[0]*10
    for L0,L2,flag,a,b,c,d,x in left:
        fee=L0+L2
        if fee>room:continue
        for spend,R,(u,v,w,z),hard,y in right:
            if fee+spend>room:continue
            flags=0
            for i,j in prior.mixed_cost(flag,a,b,c,d,u,v,w,z,first,second):
                if fee+spend+i+j<=room:
                    flags|=permitted((L0,i,L2,j,*R),hard,bills)
            if flags:
                n=x*y
                for k,required in enumerate((1,2,4,6,8,16,32,48,64,128)):
                    if flags&required==required:counts[k]+=n
    return tuple(counts)


def stages(counts,wide):
    prev,a,b,both,pair,x,y,same,new,final=(min(wide,c) for c in counts)
    check(0<=final<=new<=same<=min(x,y)<=pair<=both<=min(a,b)<=prev,'nonmonotone response')
    return prev,a,b,min(a,b),both,pair,x,y,min(x,y),same,new,final


def quote(ref,lookup,left,right,ii,limit,caps,row,offers):
    _,x,y,e,t,old,new,h,ok,wide,local,edge,prev=row
    f,bills=budget(left,right,ii,limit-e,offers)
    hard=tuple(h if i==2 else cap-e for i,cap in enumerate(caps))
    L=lookup[0]((ref,x),terms(right,ii,f,hard,(0,2)))
    masks=tuple(t[1] for t in terms(left,ii,f,hard,(4,5,6,7,8,10,11)))
    R=lookup[1]((ref,y),masks,f[4:],hard[4:],bills[0][0][0][0])
    def mixed(j):
        mask=terms(left,ii,f,hard,(j,))[0][1]
        return f[j],hard[j],mask,left[5][ii[j]]
    return stages(join(L,R,mixed(1),mixed(3),bills),wide)


def process(p,infos,groups,out):
    data=load_data(p,infos,groups,out)
    start=monotonic()
    previous=prior.details(p.a29)
    for ref,info in infos.items():
        _,k,ids,offers,q,forces,factors=info
        ii=tuple(ids.index(s) for s in PHYSICAL)
        slots=[tuple(j for j in range(len(q)) if mask>>j&1) for _,mask in offers]
        rows=groups[ref]
        caps=get_caps(p,ref,info,rows)
        sides=[]
        for j,factor in enumerate(factors):
            words={item[1+j] for item in rows}
            sides.append({w:side(factor,w,q,forces,ii,slots) for w in sorted(words)})
        lookup=responses(*data)
        print(*ref,'floors ready',round(monotonic()-start,1),flush=True)
        for i,row in enumerate(rows,1):
            _,x,y,e,*_=row
            values=quote(ref,lookup,sides[0][x],sides[1][y],ii,
                         2*len(q)-k,caps[x,y],row,offers)
            a,b,c,d,g,h=next(previous)
            check((a,b,c,d,g,h[-1])==(ref,i,x,y,e,values[0]),'changed A29 row')
            yield (*ref,i,x,y,e,*values)
        print(*ref,'priced',round(monotonic()-start,1),flush=True)
        for fun in (*lookup,join,permitted,schedule):fun.cache_clear()
    check(next(previous,None) is None,'unaccounted A29 record')


# Counterfactual acquisition order. Subsequent conditions reuse the
# already acquired responses but still require their own bill checks.
ACTIONS=(('634','s634','-'),('2040','s2040','-'),
         ('same_one','same_one','-'),('634+2040','pair','-'),
         ('786','s786','s786'),('1134','s1134','s1134'),
         ('same_new','same_new','combined'),('786+1134','both','-'),
         ('hamming','joint','-'))
BANDS=('priced','next','rest')
SWEEP='rows s634 s2040 same_one pair s786 s1134 same_new both hamming improved zero'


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
    base={key(r):int(r['joint']) for r in read(p.a29,'d6-ledgers.tsv')}
    prices={(key(r),int(r['extra'])):r for r in read(p.a29,'d6-receipts.tsv')}
    n=len(STAGES)
    width=n+len(ACTIONS)
    amounts={k:[int(r['untouched'])]*width for k,r in prices.items()}
    at=[STAGES.index(field) for _,field,_ in ACTIONS]
    improved=[0]*len(ACTIONS)
    summary=Counter()
    money={r:weights(p,r) for r in MENUS}
    weighted={(r,b):[0]*n for r in MENUS for b in BANDS}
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
        for j,item in enumerate((1,v[1]<v[0],v[2]<v[0],v[4]<v[3],v[5]<v[4],
                                 v[6]<v[5],v[7]<v[5],v[9]<v[8],v[10]<v[9],
                                 v[11]<v[10],v[11]<v[0],v[11]==0)):
            summary[ref,b,j]+=item
    for k,r in prices.items():
        check(amounts[k][0]==int(r['joint']),'prior regional total')
    table(out/'d6-sweep.tsv','box class ranks '+SWEEP,[
        (*ref,b,*(summary[ref,b,j] for j in range(len(SWEEP.split()))))
        for ref in MENUS for b in BANDS])
    table(out/'d6-bands.tsv','box class ranks '+' '.join(STAGES),[
        (*ref,b,*weighted[ref,b]) for ref in MENUS for b in BANDS])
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
