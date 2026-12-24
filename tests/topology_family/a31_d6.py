"""Price d6 box 126 on the same named words as A30."""
from collections import Counter
from hashlib import file_digest
from subprocess import run
from time import monotonic

from a26_marked import ROOT, axes, check, key, read, table
from a26_marked_prices import hierarchy
from a27_marked_budget import local_floor
from a28_d6 import MENUS, charts, signature, weights
from a28_d6_check import geometry
import a30_d6 as prior

PHYSICAL=prior.PHYSICAL+(960,1815)
LEFT=PHYSICAL[:4]+PHYSICAL[-2:]
RIGHT=prior.READINGS+PHYSICAL[-2:]
CAPS=(4,4,5,4,2,4)
LEFT_KEYS=100
RIGHT_KEYS=1260
STAGES=('previous','s960','s1815','right','both960','both1815','best','same',
        'common','directed','joint')
ACTIONS=(('960','s960','right'),('1815','s1815','-'),('960+1815','right','-'),
         ('left960','both960','duo'),('left1815','both1815','-'),('same','same','-'),
         ('common','common','-'),('direction','directed','-'),('aligned','joint','left'))
BANDS=('priced','next','rest')
SWEEP='rows s960 s1815 both960 both1815 same common directed aligned improved zero'
ROW_HEADER=('box','class','rank','left','right','extra',*STAGES)


def profiles(designs_):
    return [('right',designs_[1],RIGHT_KEYS),('duo',designs_[0],len(designs_[0][1])),
            ('left',designs_[0],LEFT_KEYS)]


def premises(data):
    p,infos,groups=prior.premises(data)
    p.a30=data/'larch3-A30-B30.H0IyfLus/d6'
    for line in (ROOT/'publication/A30-B30/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        with (p.a30/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'different A30 receipt')
    return p,infos,groups


def collect(p,groups):
    money={ref:weights(p,ref) for ref in MENUS}
    vol=Counter()
    prices={ref:[] for ref in MENUS}
    for ref,rank,x,y,e,v in prior.details(p.a30):
        check(rank==len(prices[ref])+1 and groups[ref][rank-1][1:4]==(x,y,e),'wrong A30 identity')
        for side,w in enumerate((x,y)):
            vol[ref,side,w]+=money[ref][e]*v[-1]
        prices[ref].append(v[-1])
    check(all(len(prices[r])==len(groups[r]) for r in MENUS),'missing A30 price')
    return vol,prices


def layout(infos,groups,side,sites):
    keys={}
    ids={}
    menus={}
    for ref,info in infos.items():
        _,_,ids_,_,q,_,factors=info
        colors=list(zip(*(q[ids_.index(s)] for s in sites),strict=True))
        packed=[sum(x<<(2*a) for a,x in enumerate(z)) for z in colors]
        for w in sorted({r[1+side] for r in groups[ref]}):
            nodes,_=hierarchy(factors[side],w)
            i=keys.setdefault(signature(nodes,colors),len(keys))
            ids[ref,w]=i
            if i not in menus:
                menus[i]=[(degree,tuple(packed[t] for t in tips),children)
                          for degree,tips,children in nodes]
    return ids,menus


def designs(infos,groups,vol):
    result=[]
    for j,sites in enumerate((LEFT,RIGHT)):
        ids,menus=layout(infos,groups,j,sites)
        mass=Counter()
        for (ref,w),i in ids.items():mass[i]+=vol[ref,j,w]
        order=sorted(menus,key=(lambda i:(-mass[i],i)) if j==0 else
                     (lambda i:(max(n for n,t,c in menus[i]),i)))
        check(len(menus)==(2496,1260)[j],'changed query inventory')
        index={key_:n for n,key_ in enumerate(order)}
        result.append(({k:index[v] for k,v in ids.items()},[menus[i] for i in order]))
    return result


def alignments(menus):
    """Eight leading exposures, then low-work keys by exposure.

    Estimate split enumeration at a junction with one extra distinct
    color per child. A run of n identical children can be divided into
    absent, first and second parts in (n+1)(n+2)/2 ways.
    """
    def estimate(junction):
        _,tips,children=junction
        m=3**len(children)
        for n in Counter(tips).values():m*=(n+1)*(n+2)//2
        return m
    chosen=[i for i,nodes in enumerate(menus) if i<8 or
            max(map(estimate,nodes))<=1_000_000][:LEFT_KEYS]
    check(len(chosen)==LEFT_KEYS,'too few left keys')
    return chosen


def emit(profile,design,index,limit,reverse=False):
    _,menus=design
    print(*( (len(LEFT),*CAPS) if index=='left' else (2,*CAPS[-2:]) if index=='duo'
             else (len(RIGHT),) ),file=profile)
    keys=alignments(menus)[:limit] if index=='left' else range(limit)
    for i in keys:
        nodes=menus[i]
        print(len(nodes),file=profile)
        for n,tips,children in nodes:
            if reverse:tips,children=tips[::-1],children[::-1]
            colors=tuple(v>>8 for v in tips) if index=='duo' else tips
            print(len(colors),len(children),*colors,*children,file=profile)


def acquire(build,out,designs_):
    for name,design,limit in profiles(designs_):
        path=build/f'{name}.in'
        with path.open('w') as stream:emit(stream,design,name,limit)
        print('d6 native',name,flush=True)
        engine=build/('right' if name=='right' else 'left')
        with path.open('rb') as source,(out/f'd6-{name}.txt').open('wb') as target:
            with (build/f'{name}.log').open('wb') as log:
                run([engine],stdin=source,stdout=target,stderr=log,check=True)
    stats(build,out,designs_)


def stats(build,out,designs_):
    result=[]
    for name,(ids,menus),limit in profiles(designs_):
        metrics=(build/f'{name}.log').read_text().splitlines()[-1].split()
        check(len(metrics)==3,'incomplete acquisition')
        entries=[]
        with (out/f'd6-{name}.txt').open('rb') as stream:
            for line in stream:entries.append(int(line.split(None,1)[0]))
        check(len(entries)==limit,'truncated response')
        result.append((name,len(ids),len(menus),len(entries),sum(entries),*map(int,metrics)))
    table(out/'d6-profiles.tsv','profile words keys measured cells stars star_cells products',result)


def index_files(build,p,infos,groups,designs_):
    for j,spec in enumerate(((LEFT[:4],(813,735)),(prior.READINGS,))):
        old=[layout(infos,groups,j,sites)[0] for sites in spec]
        seen={}
        for word,new in designs_[j][0].items():
            record=tuple(bank[word] for bank in old)
            check(record==seen.setdefault(new,record),'inconsistent projected key')
        with (build/('map%d'%j)).open('w') as stream:
            selected=set(alignments(designs_[0][1])) if not j else set()
            for new in range(len(seen)):
                row=seen[new] if j else (*seen[new],int(new in selected))
                print(*row,file=stream)


def encode_side(info,side,w,ii,slots,independent):
    _,_,_,_,q,forces,factors=info
    all_=tuple(range(len(q)))
    if independent:
        price,base,a,b,over,edges,obs=geometry(factors[side],w,q,all_)
        incoming=tuple(4*obs[j][0]+obs[j][1] for j in ii)
    else:
        price,base,over,edges,(a,b),soft=local_floor(factors[side],w,q,forces,all_)
        incoming=tuple(4*soft[j]+(1 if a>>j&1 else 2 if b>>j&1 else 3) for j in ii)
    plans=tuple(sum(base[j] for j in used) for used in slots)
    return price,tuple(base[j] for j in ii),a,b,over,edges,incoming,plans


def edges(raw,missing,ids,rename):
    out=[]
    for e in raw:
        if e&missing:continue
        i=(e&-e).bit_length()-1
        j=e.bit_length()-1
        check(i<j and e==1<<i|1<<j,'invalid crossing')
        out.append(tuple(sorted((rename[i],rename[j]))))
    return tuple(sorted(out))


def caps(p,info,ref,group,independent):
    if not independent:return prior.get_caps(p,ref,info,group)
    positions=axes(info,ref)
    cuts={}
    wanted={r[1:3] for r in group}
    for x,y,d,limits in charts(p,ref):
        if (x,y) in wanted:
            known={info[2][j]:v for j,v in zip(positions,limits,strict=True)}
            cuts[x,y]=tuple(known.get(s,-1) for s in PHYSICAL[:12])
    return cuts


def contexts(p,infos,groups,prices,designs_,build,independent=False):
    """Emit the complete row context and both pressure screens.

    Vertices 0 through 15 are the physical panel in PHYSICAL order.
    Use dictionary ids only to encode other sites. The screen always
    reports the original one-based site numbers.
    """
    pressure=Counter()
    pairs=Counter()
    start=monotonic()
    with (build/'facts').open('w') as stream:
        for ref,info in infos.items():
            _,k,ids,offers,q,forces,factors=info
            ii=tuple(ids.index(s) for s in PHYSICAL)
            indexed=PHYSICAL+tuple(s for s in ids if s not in PHYSICAL)
            rename=tuple(indexed.index(s) for s in ids)
            check(len(ids)<=128 and len(set(indexed))==len(ids),'site inventory')
            slots=[tuple(j for j in range(len(q)) if z>>j&1) for _,z in offers]
            masks=[sum(1<<rename[j] for j in use) for use in slots]
            group=groups[ref]
            cuts=caps(p,info,ref,group,independent)
            money=weights(p,ref)
            contexts_=[]
            for j in (0,1):
                words={r[1+j] for r in group}
                contexts_.append({w:encode_side(info,j,w,ii,slots,independent) for w in sorted(words)})
            for rank,row in enumerate(group,1):
                _,x,y,e,_,_,_,h,ok,wide,*_=row
                previous=prices[ref][rank-1]
                weight=money[e]*previous
                a,b=(d[w] for d,w in zip(contexts_,(x,y)))
                miss=((a[2]&b[3])|(a[3]&b[2]))&~(a[4]|b[4])
                available=2*len(q)-k-e-a[0]-b[0]-miss.bit_count()
                fees=tuple(f+g+int(bool(miss>>j&1)) for f,g,j in zip(a[1],b[1],ii,strict=True))
                hard=tuple(h if i==2 else cap-e for i,cap in enumerate(cuts[x,y]))
                X,Y=(edges(t[5],miss,ids,rename) for t in (a,b))
                plans=[]
                for j,(gain,support) in enumerate(offers):
                    credit=gain+2*support.bit_count()-a[7][j]-b[7][j]-(miss&support).bit_count()
                    if credit>0:plans.append((credit,masks[j]>>64,masks[j]%(1<<64)))
                check(available>=0 and ok,'unexpected uncovered A30 row')
                named=tuple(d[0][ref,w] for w,d in zip((x,y),designs_))
                print(*ref,rank,x,y,e,wide,previous,*named,available,*fees,*hard,
                      *a[6],*b[6],len(X),*(v for edge in X for v in edge),
                      len(Y),*(v for edge in Y for v in edge),
                      len(plans),*(v for plan in plans for v in plan),file=stream)
                for phase,count in (('all',0),('remaining',14)):
                    seen=set()
                    hit=set()
                    for side,G in enumerate((X,Y)):
                        touched=set()
                        for i,j in G:
                            if i<count:continue
                            touched.update((indexed[i],indexed[j]))
                            hit.add(tuple(sorted((indexed[i],indexed[j]))))
                        for site in touched:
                            pressure[phase,site,side]+=weight
                            seen.add(site)
                    for site in seen:
                        pressure[phase,site,2]+=weight
                        pressure[phase,site,3]+=1
                    for sites in hit:
                        pairs[phase,sites,0]+=weight
                        pairs[phase,sites,1]+=1
            print('d6',*ref,'rebuilt' if independent else 'issued',len(group),
                  round(monotonic()-start,1),'seconds',flush=True)
    singles=[]
    together=[]
    for phase in ('all','remaining'):
        sites={k for z,k,i in pressure if z==phase}
        order=sorted(sites,key=lambda s:(-pressure[phase,s,2],s))
        for index,site in enumerate(order,1):
            singles.append((phase,index,site,site-1,*(pressure[phase,site,j] for j in (3,2,0,1))))
        patterns={k for z,k,i in pairs if z==phase}
        order=sorted(patterns,key=lambda s:(-pairs[phase,s,0],s))
        for index,pair in enumerate(order,1):
            together.append((phase,index,*pair,pairs[phase,pair,1],pairs[phase,pair,0]))
    table(build/'d6-pressure.tsv','screen rank site zero_based rows weight left right',singles)
    table(build/'d6-conflicts.tsv','screen rank first second rows weight',together)


def substitutions(p,build,out,independent=False):
    start=monotonic()
    target=build/'replay.tsv' if independent else out/'d6-rows.tsv'
    with (build/'facts').open('rb') as source,target.open('wb') as stream:
        run([build/'join',p.a28,p.a30,out,build,str(int(independent))],
            stdin=source,stdout=stream,check=True)
    if independent:
        run(['cmp',target,out/'d6-rows.tsv'],check=True)
    print('d6','replayed' if independent else 'priced',round(monotonic()-start,1),
          'seconds',flush=True)


def details(out):
    with (out/'d6-rows.tsv').open() as stream:
        check(tuple(stream.readline().split())==ROW_HEADER,'row headings')
        for line in stream:
            box,c,i,x,y,e,*v=map(int,line.split())
            old,a,b,right,m,n,best,same,common,directed,joint=v
            check(max(a,b)<=old and m<=a and n<=b and right<=min(a,b)
                  and best==min(m,n) and 0<=joint<=directed<=common<=same<=best
                  and common<=right,'nonmonotone response')
            yield (box,c),i,x,y,e,v


def report(p,out):
    base={key(r):int(r['joint']) for r in read(p.a30,'d6-ledgers.tsv')}
    prices={(key(r),int(r['extra'])):r for r in read(p.a30,'d6-receipts.tsv')}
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
        for j,item in enumerate((1,v[1]<v[0],v[2]<v[0],v[4]<v[1],v[5]<v[2],
                                 v[7]<v[6],v[8]<v[7],v[9]<v[8],v[10]<v[9],
                                 v[10]<v[0],v[10]==0)):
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


def fresh(p,infos,groups,out,build):
    vol,prices=collect(p,groups)
    queries=designs(infos,groups,vol)
    acquire(build,out,queries)
    index_files(build,p,infos,groups,queries)
    contexts(p,infos,groups,prices,queries,build)
    for name in ('d6-pressure.tsv','d6-conflicts.tsv'):
        (out/name).write_bytes((build/name).read_bytes())
    substitutions(p,build,out)
    report(p,out)
    diagnostics(p,infos,build,out,out)


def diagnostics(p,infos,build,out,target):
    """Report support sizes, correlation coverage, and the next endpoint screen."""
    money={ref:weights(p,ref) for ref in MENUS}
    order={ref:PHYSICAL+tuple(s for s in info[2] if s not in PHYSICAL)
           for ref,info in infos.items()}
    supports=Counter()
    profiles_=Counter()
    pressure=Counter()
    selected={i for i,s in enumerate((build/'map0').read_text().splitlines()) if s.endswith(' 1')}
    with (build/'facts').open('rb') as stream:
        for record,row in zip(stream,details(out),strict=True):
            r,i,x,y,e,v=row
            fields=record.split()
            check(tuple(map(int,fields[:6]))==(*r,i,x,y,e),'wrong diagnostic row')
            free=int(fields[10])
            weight=money[r][e]
            old,final=weight*v[0],weight*v[-1]
            kind='aligned' if int(fields[8]) in selected else 'marginal'
            for j,q in enumerate((1,old,weight*v[-2],final)):
                profiles_[kind,j]+=q
            offset=11+len(PHYSICAL)*3+12
            seen=set()
            for side in range(2):
                count=int(fields[offset])
                offset+=1
                touched=set()
                for j in range(offset,offset+2*count,2):
                    a,b=int(fields[j]),int(fields[j+1])
                    if a>=len(PHYSICAL):
                        touched.update((order[r][a],order[r][b]))
                for s in touched:
                    pressure[s,side]+=final
                    seen.add(s)
                offset+=2*count
            for s in seen:
                pressure[s,2]+=final
                pressure[s,3]+=1
            count=int(fields[offset])
            check(len(fields)==offset+1+3*count,'wrong tariff count')
            for j,n in enumerate((1,old,count,final)):supports[free,j]+=n
    table(target/'d6-coverage.tsv','subset rows previous directed joint',
          [(name,*(profiles_[name,j] for j in range(4))) for name in ('aligned','marginal')])
    table(target/'d6-obstructions.tsv','free max_sites rows previous plans joint',
          [(f,f+1,*(supports[f,j] for j in range(4))) for f in sorted(set(f for f,j in supports))])
    sites=sorted(set(s for s,j in pressure),key=lambda s:(-pressure[s,2],s))
    table(target/'d6-next.tsv','rank site zero_based rows weight left right',[
        (i,s,s-1,*(pressure[s,j] for j in (3,2,0,1))) for i,s in enumerate(sites,1)])
