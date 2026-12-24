"""Price every remaining positive port term of box 126, then four companion boxes."""
from collections import Counter
from functools import lru_cache
from hashlib import file_digest
from subprocess import run

from a26_marked import ROOT, axes, check, divided, encode, filename, key, read, table
from a26_marked_prices import bank,hierarchy
from a27_marked import EXTRA, LEFT, RIGHT, LIMITS, best, join, reduce_profile, separate
import a28_d6 as origin
from a28_d6 import weights
import a31_d6 as earlier
from a31_d6 import PHYSICAL
import a32_d6 as previous

BOXES=(126,134,205,204,209)
MENUS=tuple((b,c) for b in BOXES for c in (1,3,9))
LIMIT=10
PANELS={'right':(1,earlier.RIGHT,(7,)*11),'base':(0,earlier.LEFT[:4],(4,4,5,4)),
        'bridge':(0,(813,735,960,1815),(7,7,2,6)),'six':(0,earlier.LEFT,())}


def normalize(ref,info):
    """Use three actual physical sites in the otherwise absent slots on 209."""
    if ref[0]!=209:return info
    n,k,ids,offers,q,forces,factors=info
    aliases={792:657,1296:1842,1560:634}
    check(set(aliases)<=set(ids) and not(set(aliases.values())&set(ids)),'wrong 209 columns')
    q=list(q)
    j=ids.index(2040)
    # A global color swap at a binary site leaves every detached cost
    # and whole-tree charge unchanged. Verify the resulting right match.
    q[j]=tuple((0,2,1,3)[c]for c in q[j])
    f=[tuple(sum(1<<j for j,t in enumerate(tip)if t==z) for z in (1,2))
       for tip in zip(*q,strict=True)]
    return n,k,[aliases.get(s,s)for s in ids],offers,q,f,factors


def premises(data):
    p=origin.sources(data)
    for n,folder in ((28,'larch3-A28-B28.6yV6R34x'),(30,'larch3-A30-B30.H0IyfLus'),
                     (31,'larch3-A31-B31.hrSfmI5A'),(32,'larch3-A32-B32.KvjqtxmH')):
        archive=data/folder/'d6'
        setattr(p,f'a{n}',archive)
        for record in (ROOT/f'publication/A{n}-B{n}/d6-marked.sha256').read_text().splitlines():
            digest,name=record.split()
            with (archive/name).open('rb') as stream:
                check(file_digest(stream,'sha256').hexdigest()==digest,'different d6 premise')
    infos={r:normalize(r,divided(p,r)) for r in MENUS}
    for ref,info in infos.items():
        n,k,ids,offers,q,forces,factors=info
        check(len(ids)<=128 and set(PHYSICAL)<=set(ids),'incompatible site list')
        def right(s):
            return tuple(c for i,c in enumerate(q[ids.index(s)])if factors[1][0]>>i&1)
        for a,b in ((657,634),(1842,634),(2040,192)):
            check(right(a)==right(b),'different right readings')
    return p,infos


def sites(info,ref):
    ids=info[2]
    targets=list(dict.fromkeys([ids[i]for i in axes(info,ref)]+[i for i in EXTRA if i in ids and (ref[0]!=209 or i!=657)]))
    return targets, list(dict.fromkeys(targets+list(PHYSICAL)))


def expand(p,infos,build):
    # A26 enumerates the same witness words regardless of which individual
    # ceilings it prints. Verify its entire old output as a prefix.
    for ref,info in infos.items():
        _,all_=sites(info,ref)
        lines=encode(info,ref).splitlines()
        lines[-1]=' '.join(map(str,(info[2].index(s) for s in all_)))
        path=build/filename(ref)
        with path.open('wb') as stream:
            run([build/'a26'],input=('\n'.join(lines)+'\n').encode(),stdout=stream,check=True)
        with path.open('rb') as raw,(p.a26/'charts'/filename(ref)).open('rb') as known:
            for a,b in zip(raw,known,strict=True):
                check(a==b or a.startswith(b.rstrip()+b' '),'different A26 chart')


def universe(p,infos):
    # Pure response ids depend only on a hierarchy colored by the indicated
    # columns. Enumerate even words whose final port count happens to be zero.
    groups={}
    for ref in infos:
        X,Y=set(),set()
        for x,y,d,limits in origin.charts(p,ref):
            X.add(x)
            Y.add(y)
        a,b=min(X),min(Y)
        groups[ref]=[(0,x,b)for x in sorted(X)]+[(0,a,y)for y in sorted(Y)]
    return {name:earlier.layout(infos,groups,j,cols) for name,(j,cols,_) in PANELS.items()}


def compact(nodes):
    return max(d for d,t,c in nodes)>LIMIT


def native(design,name,build,target,reverse=False,only=None):
    if name in ('right','compact'):
        source='right'
        width=7 if name=='compact' else 11
        header=[width]
    else:
        source=name
        caps=PANELS[source][-1]
        width=len(caps)
        header=[width,*caps]
    engine=build/('right' if source=='right' else 'left')
    queries=0
    inp=build/(name+'.in')
    with inp.open('w') as stream:
        print(*header,file=stream)
        for i,nodes in design[source][1].items():
            if source=='right' and compact(nodes)!=(name=='compact'):continue
            if only is not None and i not in only:continue
            queries+=1
            print(len(nodes),file=stream)
            for degree,t,ch in nodes:
                if reverse:t,ch=t[::-1],ch[::-1]
                print(len(t),len(ch),*(c&((1<<(2*width))-1)for c in t),*ch,file=stream)
    with inp.open('rb') as stream,(target/f'd6-{name}.txt').open('wb') as out:
        with (target/f'{name}.log').open('wb') as log:
            run([engine],stdin=stream,stdout=out,stderr=log,check=True)
    print('d6 profile',name,queries,flush=True)


def inventory(design,infos,build,target,audit=False):
    # Every occurrence of a pure key has the same named volume.
    for j,label in enumerate(('six','right')):
        inventory_={}
        ids,menus=design[label]
        for (ref,x),i in ids.items():
            n=hierarchy(infos[ref][-1][j],x)[1]
            record=(int(compact(menus[i])),n) if j else (
                design['base'][0][ref,x],design['bridge'][0][ref,x],n)
            check(record==inventory_.setdefault(i,record),'mixed profile identity')
        with (build/f'map{j}').open('w') as stream:
            for i in range(len(menus)):print(*inventory_[i],file=stream)
    stats=[]
    for name in ('right','compact','base','bridge'):
        with (target/f'd6-{name}.txt').open('rb') as stream:
            sizes=[int(line.split(None,1)[0]) for line in stream]
        count=len(design[name][1]) if name in ('base','bridge') else sum(
            compact(n)==(name=='compact')for n in design['right'][1].values())
        check(count==len(sizes),'incorrect profile count')
        if audit:
            stats.append((name,count,sum(sizes)))
            continue
        batches=[list(map(int,(target/(part+name+'.log')).read_text().splitlines()[-1].split()))
                 for part in ('','extra-')]
        stats.append((name,count,sum(sizes),*map(sum,zip(*batches,strict=True))))
    if audit:
        for record,t in zip(stats,read(target,'d6-profiles.tsv'),strict=True):
            check(record==(t['profile'],int(t['keys']),int(t['cells'])),'wrong acquisition totals')
        return
    table(target/'d6-profiles.tsv','profile keys cells stars star_cells products',stats)


def paired_words(build,ref):
    with (build/filename(ref)).open('rb') as stream:
        for record in stream:
            if record.startswith(b'summary '):return
            x,y,d,*limits=map(int,record.split())
            yield x,y,d,limits
    raise ValueError('incomplete chart')


def ports(p,ref,info,build):
    """Recover A27 port contributions for the other boxes with the same exact cuts."""
    cols,_=sites(info,ref)
    queries=[info[4][info[2].index(s)] for s in cols]
    factors=info[-1]
    pair=[[cols.index(s)for s in group] for group in (LEFT,RIGHT)]
    words=[set(),set()]
    for x,y,d,c in paired_words(build,ref):
        words[0].add(x)
        words[1].add(y)
    answers=[]
    for factor,ws,indices,caps in zip(factors,words,pair,LIMITS,strict=True):
        menus={w:hierarchy(factor,w)[0]for w in sorted(ws)}
        answers.append(origin.fixed(build/'a27',[queries[i]for i in indices],caps,menus))
    @lru_cache(maxsize=100000)
    def lookup(j,w,terms):
        return reduce_profile(answers[j][w],LIMITS[j],terms)
    left,right=[bank(f,queries) for f in factors]
    money=weights(p,ref)
    last=max(money)
    rows=[]
    for x,y,d,limits in paired_words(build,ref):
        a,u=left(x)
        b,v=right(y)
        for e in range(min(d,last)+1):
            px,py,port=a,b,a*b
            caps=[t-e for t in limits[:len(cols)]]
            for l,r,cap in zip(u,v,caps,strict=True):
                both,lx,ry=separate(l,r,cap)
                port=min(port,both)
                px=min(px,lx)
                py=min(py,ry)
            if not port:continue
            reduced=[]
            for j,(w,other) in enumerate(((x,v),(y,u))):
                terms=tuple((caps[i]-best(other[i])[0],best(other[i])[1])for i in pair[j])
                reduced.append(lookup(j,w,terms))
            m,n=reduced
            if m is not None:px=min(px,sum(z[-1] for z in m))
            if n is not None:py=min(py,sum(z[-1] for z in n))
            port=min(port,px*py)
            if m is not None and n is not None:port=min(port,join(m,n,caps[pair[0][-1]]))
            if port and money[e]:rows.append((money[e]*port,x,y,e,port))
    return sorted(rows,reverse=True)


def old_rows(p):
    groups={r:[]for r in origin.MENUS}
    with (p.a28/'d6-rows.tsv').open() as stream:
        next(stream)
        for line in stream:
            b,c,i,x,y,e,port=map(int,line.split()[:7])
            check(i==len(groups[b,c])+1,'old prefix order')
            groups[b,c].append((x,y,e,port))
    return groups


def complete(p,ref,info,build):
    if ref[0]!=126:return ports(p,ref,info,build)
    # Use the same A27 port order, retaining the entire positive list.
    width=origin.WIDTH
    try:
        origin.WIDTH=1_000_000
        return origin.rank(p,ref,build/'a27')
    finally:origin.WIDTH=width


def prior_bills(p):
    a32={(key(t),int(t['extra'])):t for t in read(p.a32,'d6-receipts.tsv')}
    bills={}
    for r in read(p.a27,'d6-receipts.tsv'):
        ref=key(r)
        if ref not in MENUS:continue
        e=int(r['extra'])
        if ref[0]==126:
            t=a32[ref,e]
            check(t['k']==r['k'],'changed regional offset')
            keep=int(t['joint'])-int(t['untouched'])
            raw=int(t['untouched'])
        else:
            check(r['port']==r['joint'],'old residual had extra reductions')
            keep,raw=0,int(r['port'])
        bills[ref,e]=(int(r['k']),keep,raw)
    return bills


def selection(p,ref,rows,prefix,bills):
    known=prefix.get(ref,[])
    check(len(known)==(160000 if ref[0]==126 else 0),'prior width')
    check([r[1:]for r in rows[:len(known)]]==known,'different original A28 ranks')
    chosen=rows[len(known):]
    totals=Counter()
    for w,x,y,e,n in chosen:totals[e]+=n
    for (r,e),(k,keep,raw)in bills.items():
        if r==ref:check(totals[e]==raw,'missing old port weight')
    print('d6 new ranks',*ref,len(chosen),flush=True)
    return chosen


def local_info(info,design,ref,independent):
    n,k,ids,offers,q,forces,factors=info
    slots=[tuple(j for j in range(len(q))if z>>j&1)for _,z in offers]
    ii=tuple(ids.index(s)for s in PHYSICAL)
    return [{x:earlier.encode_side(info,j,x,ii,slots,independent)
             for r,x in design[name][0] if r==ref}for j,name in enumerate(('six','right'))]


def issue(stream,info,design,ref,selected,sides,build):
    """Emit the actual word pair before its pure pricing context."""
    _,k,ids,offers,q,forces,factors=info
    ii=tuple(ids.index(s) for s in PHYSICAL)
    indexed=PHYSICAL+tuple(s for s in ids if s not in PHYSICAL)
    rename=tuple(indexed.index(s)for s in ids)
    masks=[sum(1<<rename[j] for j in range(len(q))if z>>j&1)for _,z in offers]
    _,cols=sites(info,ref)
    pos=tuple(cols.index(s) for s in PHYSICAL)
    cuts={(x,y):bytes(h[j] for j in pos) for x,y,d,h in paired_words(build,ref)}
    # Keep the original rank. Emit zero excess first, then the rest.
    head=160000 if ref[0]==126 else 0
    X,Y=sides
    order=sorted(range(len(selected)),key=lambda i:bool(selected[i][3]))
    for idx in order:
        _,x,y,e,port=selected[idx]
        a,b=X[x],Y[y]
        miss=((a[2]&b[3])|(a[3]&b[2]))&~(a[4]|b[4])
        available=2*len(q)-k-e-a[0]-b[0]-miss.bit_count()
        fees=tuple(f+g+int(bool(miss>>j&1))for f,g,j in zip(a[1],b[1],ii,strict=True))
        hard=tuple(cap-e for cap in cuts[x,y])
        E,F=(earlier.edges(s[5],miss,ids,rename) for s in (a,b))
        plans=[]
        for j,(gain,support) in enumerate(offers):
            debit=gain+2*support.bit_count()-a[7][j]-b[7][j]-(miss&support).bit_count()
            if debit>0:plans.extend((debit,masks[j]>>64,masks[j]%(1<<64)))
        check(available>=0 and min(hard)>=0,'infeasible positive port')
        line=(*ref,head+idx+1,x,y,e,0,port,design['six'][0][ref,x],design['right'][0][ref,y],
              available,*fees,*hard[:12],*a[6],*b[6],len(E),*(z for edge in E for z in edge),
              len(F),*(z for edge in F for z in edge),len(plans)//3,*plans,*hard[12:])
        stream.write(' '.join(map(str,line))+'\n')


def combine(first,second):
    result={}
    for label in PANELS:
        x,a=first[label]
        y,b=second[label]
        n=len(a)
        result[label]=({**x,**{r:n+i for r,i in y.items()}},{**a,**{n+i:v for i,v in b.items()}})
    return result


NAMES=('right','compact','base','bridge')


def merge(out,supplement):
    from shutil import copyfileobj,copyfile
    for name in NAMES:
        with (out/f'd6-{name}.txt').open('ab') as stream:
            with (supplement/f'd6-{name}.txt').open('rb') as raw:copyfileobj(raw,stream)
        copyfile(supplement/f'{name}.log',out/f'extra-{name}.log')


def alignments(p,infos,design,prefix,build,independent=False):
    """Transfer A31 and A32's exact six-site responses by colored hierarchy identity."""
    groups={r:[(0,*w)for w in words]for r,words in prefix.items()}
    old={r:infos[r]for r in origin.MENUS}
    vol,_=earlier.collect(p,groups)
    ds=earlier.designs(old,groups,vol)
    query=previous.queries(p,ds)
    sub=build/'lift'
    sub.mkdir(exist_ok=True)
    if independent:
        from a32_d6_check import lifted
        previous.aligned(p.a32,sub,query,expand=lifted)
    else:previous.aligned(p.a32,sub,query)
    check((sub/'d6-aligned.tsv').read_bytes()==(p.a32/'d6-aligned.tsv').read_bytes(),
          'wrong lifted inventory')
    ids,menus=ds[0]
    mapping={}
    for word,i in ids.items():
        new=design['six'][0][word]
        check(new==mapping.setdefault(i,new),'different colored key')
    check(len(mapping)==len(set(mapping.values()))==len(menus),'mixed hierarchy')
    with (build/'aligned').open('w') as stream:
        with (p.a31/'d6-left.txt').open() as raw:
            for i,line in zip(earlier.alignments(menus),raw,strict=True):
                print(mapping[i],line,end='',file=stream)
        with (sub/'aligned').open() as raw:
            for line in raw:
                i,data=line.split(None,1)
                print(mapping[int(i)],data,end='',file=stream)
    print('d6 retained 100 + 1444 six-coordinate profiles',flush=True)


OBSERVED=('previous','right_only','bridge','base','margins','flow','joint')
ROW_HEADER=('box','class','rank','left','right','extra','left_key','right_key',
            'compact','aligned','context','reused',*OBSERVED)


def price(p,infos,design,out,build,replay):
    inventory(design,infos,build,out,audit=replay)
    old=old_rows(p)
    alignments(p,infos,design,old,build,replay)
    bills=prior_bills(p)
    with (build/'facts').open('w') as stream:
        for ref,info in infos.items():
            ranked=complete(p,ref,info,build)
            selected=selection(p,ref,ranked,old,bills)
            sides=local_info(info,design,ref,replay)
            issue(stream,info,design,ref,selected,sides,build)
            del sides,selected,ranked
    path=build/'replay.tsv' if replay else out/'d6-rows.tsv'
    with (build/'facts').open('rb') as stream,path.open('wb') as target:
        run([build/'join',out,build,str(int(replay))],check=True,stdin=stream,stdout=target)
    if replay:
        run(['cmp',path,out/'d6-rows.tsv'],check=True)
        print('d6 independent pricing replay passed',flush=True)


def campaign(data,out,build,mode):
    from a33_d6_check import reverse, verify
    from a33_d6_literal import literal, threshold_controls
    from a33_d6_tail import calculate
    from a33_d6_report import report
    literal(build)
    threshold_controls()
    p,infos=premises(data)
    if mode!='check':
        calculate(p,infos,build,out,mode)
        expand(p,infos,build)
        first=universe(p,{r:i for r,i in infos.items()if r[0]!=209})
        second=universe(p,{r:i for r,i in infos.items()if r[0]==209})
        design=combine(first,second)
        if mode=='full':
            extra=build/'stage'
            extra.mkdir()
            for group,target in ((first,out),(second,extra)):
                for name in NAMES:native(group,name,build,target)
            merge(out,extra)
            price(p,infos,design,out,build,False)
            report(p,out)
        reverse(build,out,design)
        price(p,infos,design,out,build,True)
    verify(p,out)
