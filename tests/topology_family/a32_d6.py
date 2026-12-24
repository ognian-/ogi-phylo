"""Align the A31 left responses on the same d6 words and right bank."""
from collections import Counter
from hashlib import file_digest
from subprocess import PIPE, Popen, run

from a26_marked import ROOT, check, key, read, table
from a26_marked_prices import curve
from a28_d6 import MENUS, weights
import a31_d6 as prior

PRIORITIES=(8,13,12,20)
ORIGINAL=tuple(range(6))
FIVE=(0,1,2,3,5)
BRIDGE=(0,2,4,5)
LIMIT=14000000
COLORS=tuple((i>>8)&3 for i in range(4096))


def premises(data):
    p,infos,groups=prior.premises(data)
    p.a31=data/'larch3-A31-B31.hrSfmI5A/d6'
    for line in (ROOT/'publication/A31-B31/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        with (p.a31/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'different A31 receipt')
    return p,infos,groups


def mode(nodes,fixed):
    """Classify the last junction at 960 without observing other costs."""
    if fixed:return 'fixed',-1
    n,tips,children=nodes[-1]
    check(n>=4 and sum(COLORS[t]==2 for t in tips)==1
          and all(COLORS[t] in (1,2) for t in tips),'expected one exceptional tip')
    variable=[]
    for j in children:
        states={u for u,s,w in curve(nodes[:j+1],COLORS)}
        check(states<={1,3},'a second exceptional branch')
        if 3 in states:variable.append(j)
    check(len(variable)<=1,'multiple uncertain branches')
    return ('ambiguous',variable[0]) if variable else ('tip',-1)


def inventory(p,menus):
    kinds=[]
    with (p.a31/'d6-duo.txt').open() as stream:
        for nodes,line in zip(menus,stream,strict=True):
            n,*d=map(int,line.split())
            masks={m&3 for m in d[::3]}
            check({s&15 for s in d[1::3]}=={2} and masks<={1,3},'unexpected 960 marginal')
            method,child=mode(nodes,len(masks)==1)
            kinds.append(('constant' if n==1 else method,child,min(masks)))
    return kinds


def residual(p,ids):
    weights_={r:weights(p,r) for r in MENUS}
    vol=Counter()
    for r,rank,x,y,e,v in prior.details(p.a31):
        vol[ids[r,x]]+=weights_[r][e]*v[-1]
    return vol


def effort(nodes):
    # Work proxy for a five-site query at a single junction. Repeated
    # tip signatures form a run with count n. Each can be absent, or
    # assigned to one of the two daughters in the star recurrence.
    worst=0
    for degree,tips,children in nodes:
        size=3**len(children)
        for n in Counter(drop960(x,0)[0] for x in tips).values():
            size*=(n+1)*(n+2)//2
        worst=max(worst,size)
    return worst


def queries(p,ds):
    ids,menus=ds[0]
    kinds=inventory(p,menus)
    mass=residual(p,ids)
    aligned=set(prior.alignments(menus))
    order=sorted(set(range(len(menus)))-aligned,key=lambda i:(-mass[i],i))
    check(tuple(order[:4])==PRIORITIES,'changed priorities')
    groups={'bridge':[(i,'all') for i in range(len(menus))]}
    for label,keys in (('targets',order[:4]),('extension',order[4:])):
        tasks=[]
        for i in keys:
            mode_,child,_=kinds[i]
            if mode_=='constant':continue
            tasks.append((i,'all'))
            if mode_!='fixed':tasks.append((i,'solo'))
            if mode_=='ambiguous':tasks.append((i,'trim'))
        groups[label]=tasks
    # Finish 40 more requests in residual order, then use a less
    # expensive split inventory across the remaining hierarchies.
    rest=groups['extension']
    check(rest[39][0]!=rest[40][0],'partial hierarchy')
    groups['extension']=rest[:40]
    groups['budget']=[item for item in rest[40:] if effort(menus[item[0]])<=1_500_000]
    groups['child']=[(i,'child') for i in order if kinds[i][0]=='ambiguous']
    return menus,kinds,groups


def extract(nodes,part,child):
    """Select a rooted subhierarchy, keeping every named child exactly once."""
    if part=='all':return nodes
    if part=='solo':
        _,tips,children=nodes[-1]
        top=tuple(v for v in tips if COLORS[v]!=2)
        return [*nodes[:-1],(len(top)+len(children),top,children)]
    check(child>=0,'missing uncertain child')
    out=[]
    def visit(i):
        _,tips,children=nodes[i]
        if part=='trim' and i==len(nodes)-1:
            tips=tuple(v for v in tips if COLORS[v]!=2)
            children=tuple(k for k in children if k!=child)
        next_=tuple(visit(k) for k in children)
        out.append((len(tips)+len(next_),tips,next_))
        return len(out)-1
    visit(child if part=='child' else len(nodes)-1)
    return out


def header(label):
    caps={'bridge':(7,7,2,4),'child':prior.CAPS}.get(label,(4,4,5,4,4))
    return ' '.join(map(str,(len(caps),*caps)))+'\n'


def query(label,nodes,reverse=False):
    include={'bridge':BRIDGE,'child':ORIGINAL}.get(label,FIVE)
    rows=[str(len(nodes))]
    for n,t,c in nodes:
        if reverse:t,c=t[::-1],c[::-1]
        colors=[sum((x>>(2*j)&3)<<(2*i)for i,j in enumerate(include))for x in t]
        rows.append(' '.join(map(str,(len(t),len(c),*colors,*c))))
    return '\n'.join(rows)+'\n'


def measure(engine,out,design,label):
    """Bound the persistent star cache at deterministic ten-query boundaries."""
    menus,kinds,groups=design
    items=groups[label]
    stats=[]
    start=0
    with (out/f'd6-{label}.txt').open('w') as stream:
        while start<len(items):
            with Popen([engine],stdin=PIPE,stdout=stream,stderr=PIPE,text=True) as proc:
                proc.stdin.write(header(label))
                pos=start
                while pos<len(items):
                    batch=items[pos:pos+10]
                    for i,part in batch:
                        nodes=extract(menus[i],part,kinds[i][1])
                        proc.stdin.write(query(label,nodes))
                    proc.stdin.flush()
                    pos+=len(batch)
                    if len(batch)<10:break
                    note=proc.stderr.readline().split()
                    check(len(note)==4 and int(note[1])==pos-start,'missing native telemetry')
                    print(label,pos,*note[2:],flush=True)
                    if label=='budget' and int(note[2])>=LIMIT:break
                proc.stdin.close()
                summary=proc.stderr.read().split()
                check(proc.wait()==0 and len(summary)==3,'native response failed')
                stats.append((label,start,pos,*map(int,summary)))
                start=pos
    return stats


def acquisition(build,out,design):
    stats=[]
    for label in ('bridge','targets','child','extension','budget'):
        stats.extend(measure(build/'left',out,design,label))
    summaries(out,design,stats)


def summaries(out,design,stats):
    rows=[]
    for label in ('bridge','targets','child','extension','budget'):
        tasks=design[-1][label]
        entries=[r for r in stats if r[0]==label]
        check(entries[0][1]==0 and entries[-1][2]==len(tasks)
              and all(a[2]==b[1] for a,b in zip(entries,entries[1:])),
              'incomplete batch coverage')
        with (out/f'd6-{label}.txt').open('rb') as stream:
            sizes=[int(line.split(None,1)[0]) for line in stream]
        check(len(sizes)==len(tasks),'truncated profile')
        rows.append((label,len(set(i for i,_ in tasks)),len(tasks),sum(sizes),
                     *(sum(r[j]for r in entries) for j in (4,5))))
    table(out/'d6-profiles.tsv','profile keys requests cells star_cells products',rows)
    table(out/'d6-batches.tsv','profile start end star_cells products',
          [(*r[:3],*r[4:]) for r in stats])


def cells(line):
    n,*values=map(int,line.split())
    check(n*3==len(values),'malformed profile')
    it=iter(values)
    result={(m,s):w for m,s,w in zip(it,it,it,strict=True)}
    check(len(result)==n and all(w>0 for w in result.values()),'duplicate or zero cell')
    return result


def drop960(mask,score):
    return (mask&255)|((mask>>2)&768),(score&65535)|((score>>4)&983040)


def restore(mask,score,root):
    return ((mask&255)|(root<<8)|((mask&768)<<2),
            (score&65535)|(2<<16)|((score&983040)<<4))


def join5(x,y):
    mask=score=0
    for j in range(5):
        common=(x[0]&y[0])>>(2*j)&3
        state=common or ((x[0]|y[0])>>(2*j)&3)
        mask|=state<<(2*j)
        score+=((x[1]>>(4*j)&15)+(y[1]>>(4*j)&15)+(not common))<<(4*j)
    return mask,score


def fits5(item):
    return all((item[1]>>(4*i)&15)<=cap for i,cap in enumerate((4,4,5,4,4)))


def recover(nodes,kind,full,solo,trim,child):
    """Lift five scores and masks to six, with exact root ties at 960."""
    how,_,mark=kind
    if how=='fixed':
        return {restore(*cell,mark):n for cell,n in full.items()}
    rare,=(t for t in nodes[-1][1] if COLORS[t]==2)
    x=drop960(rare,0)
    ties=Counter()
    for branch,n in solo.items():
        cell=join5(x,branch)
        if fits5(cell):ties[cell]+=n
    if how=='ambiguous':
        for (m,s),w in child.items():
            if (m>>8&3)!=3:continue
            y=drop960(m,s)
            for branch,n in trim.items():
                # Erasing a neutral branch can expose the minority
                # at the root in either of these two additional ways.
                for cell in (join5(join5(x,y),branch),join5(y,join5(x,branch))):
                    if fits5(cell):ties[cell]+=n*w
    result={}
    for cell,n in full.items():
        t=ties.pop(cell,0)
        check(t<=n,'tie count exceeds its five-site cell')
        if t:result[restore(*cell,3)]=t
        if n>t:result[restore(*cell,1)]=n-t
    check(not ties,'orphan tie')
    return result


def aligned(out,build,design,expand=recover):
    menus,kinds,groups=design
    with (out/'d6-child.txt').open() as stream:
        child={i:cells(line)for (i,part),line in zip(groups['child'],stream,strict=True)}
    coverage=[]
    with (build/'aligned').open('w') as stream:
        for label in ('targets','extension','budget'):
            with (out/f'd6-{label}.txt').open() as data:
                inputs=iter(groups[label])
                for i,part in inputs:
                    check(part=='all','unpaired shortcut')
                    how=kinds[i][0]
                    full=cells(next(data))
                    solo=trim=None
                    if how!='fixed':
                        check(next(inputs)==(i,'solo'),'missing singleton case')
                        solo=cells(next(data))
                    if how=='ambiguous':
                        check(next(inputs)==(i,'trim'),'missing neutral case')
                        trim=cells(next(data))
                    result=expand(menus[i],kinds[i],full,solo,trim,child.get(i))
                    print(i,len(result),*(v for (m,s),w in sorted(result.items())
                                          for v in (m,s,w)),file=stream)
                    tied=sum(w for (m,s),w in result.items() if m>>8&3==3)
                    coverage.append((label,i,how,len(full),len(result),sum(full.values()),tied))
                check(not data.read(),'unrequested profile')
    table(build/'d6-aligned.tsv','profile key method cells5 cells6 recorded tied',coverage)


def solve(p,out,build,replay=False):
    target=build/'replay.tsv' if replay else out/'d6-rows.tsv'
    with target.open('wb') as stream,(build/'facts').open('rb') as data:
        run([build/'join',p.a28,p.a30,p.a31,out,build,str(int(replay))],
            stdin=data,stdout=stream,check=True)
    if replay:run(['cmp',target,out/'d6-rows.tsv'],check=True)


STAGES=('previous','s8','s13','s12','s20','target_bridge','target_six','priority',
        'bridge','both','five','six','joint')
ACTIONS=(('four_sites','target_bridge','bridge'),('all_buckets','bridge','-'),
         ('target_alignment','target_six','targets'),('combine','both','-'),
         ('five_sites','five','extension+budget+child'),('align','six','-'),
         ('all','joint','-'))
BANDS=prior.BANDS
SWEEP='rows s8 s13 s12 s20 target_bridge target_six priority bridge both five six joint zero'
ROW_HEADER=('box','class','rank','left','right','extra','key','recorded',*STAGES)


def details(out):
    with (out/'d6-rows.tsv').open() as stream:
        check(tuple(stream.readline().split())==ROW_HEADER,'different headings')
        for line in stream:
            b,c,i,x,y,e,k,known,*v=map(int,line.split())
            old,a,d,f,g,u,w,t,r,h,p,q,z=v
            check(0<=known<=z<=min(p,q,h) and h<=min(r,t) and p<=r<=u<=old
                  and t<=min(u,w) and q<=w<=old,'inconsistent associations')
            check(all(amount==(z if k==site else old)
                      for amount,site in zip((a,d,f,g),PRIORITIES,strict=True)),
                  'incorrect single-key price')
            check((u,w,t,h)==((r,q,z,z) if k in PRIORITIES else (old,old,old,r)),
                  'incorrect target coverage')
            yield (b,c),i,x,y,e,k,known,v


def key_totals(volumes,numbers,methods,out):
    def entry(i):
        old,bridge,five,six,new,known=volumes[i]
        return (i,methods[i],numbers[i],old,bridge,five,six,new,known,new-known)
    fields='key method rows previous bridge five six joint recorded residual'
    order=sorted(volumes,key=lambda i:(-volumes[i][-2],i))
    table(out/'d6-priorities.tsv',fields,[entry(i) for i in PRIORITIES])
    table(out/'d6-next.tsv',fields,[entry(i) for i in order[:24]])
    other=[i for i in order if methods[i]=='transport']
    table(out/'d6-unmeasured.tsv',fields,[entry(i) for i in other[:24]])
    totals=Counter()
    for i,m in methods.items():
        check(i in volumes,'missing left key')
        vals=entry(i)
        for j,n in enumerate((1,*vals[2:])):totals[m,j]+=n
    table(out/'d6-coverage.tsv','method keys '+fields.split('method ')[1],
          [(m,*(totals[m,j] for j in range(9)))for m in sorted(set(methods.values()))])


def categories(queries_,design):
    old=set(prior.alignments(queries_[0][1]))
    _,kinds,groups=design
    measured={i:label for label in ('targets','extension','budget')
              for i,part in groups[label] if part=='all'}
    return {i:('prior' if i in old else measured.get(i,how if how=='constant' else 'transport'))
            for i,(how,_,_) in enumerate(kinds)}


def report(p,out,queries_,design):
    methods=categories(queries_,design)
    volumes={i:[0]*6 for i in methods}
    numbers=Counter()
    previous=prior.details(p.a31)
    base={key(r):int(r['joint']) for r in read(p.a31,'d6-ledgers.tsv')}
    prices={(key(r),int(r['extra'])):r for r in read(p.a31,'d6-receipts.tsv')}
    n=len(STAGES)
    width=n+len(ACTIONS)
    amounts={k:[int(r['untouched'])]*width for k,r in prices.items()}
    at=[STAGES.index(field) for _,field,_ in ACTIONS]
    improved=[0]*len(ACTIONS)
    summary=Counter()
    money={r:weights(p,r) for r in MENUS}
    weighted={(r,b):[0]*n for r in MENUS for b in BANDS}
    number=0
    for ref,rank,x,y,e,i,known,v in details(out):
        a,b,c,d,h,old=next(previous)
        check((ref,rank,x,y,e,v[0])==(a,b,c,d,h,old[-1]) and
              queries_[0][0][ref,x]==i,'different A31 price or key')
        numbers[i]+=1
        for j,value in enumerate((v[0],v[8],v[10],v[11],v[-1],known)):
            volumes[i][j]+=money[ref][e]*value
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
        for j,item in enumerate((1,*(v[j]<v[0] for j in range(1,n)),v[n-1]==0)):
            summary[ref,b,j]+=item
    check(next(previous,None) is None,'unaccounted A31 row')
    key_totals(volumes,numbers,methods,out)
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
        work=sum(int(profiles[a]['products']) for a in algo.split('+')) if algo!='-' else 0
        start=sum(t[j] for t in progress)
        end=sum(t[j+1] for t in progress)
        actions.append((name,algo,work,number,improved[j],sum(t[j+1]<t[j] for t in progress),
                        start,end,start-end))
    check(actions[-1][-2]==totals[-1],'incumbent mismatch')
    table(out/'d6-actions.tsv',
          'action profile new_products rows improved classes before after saved',actions)
    print('d6 upper',totals[-1],flush=True)


def fresh(p,infos,groups,out,build):
    vol,prices=prior.collect(p,groups)
    ds=prior.designs(infos,groups,vol)
    design=queries(p,ds)
    acquisition(build,out,design)
    aligned(out,build,design)
    (out/'d6-aligned.tsv').write_bytes((build/'d6-aligned.tsv').read_bytes())
    prior.index_files(build,p,infos,groups,ds)
    prior.contexts(p,infos,groups,prices,ds,build)
    solve(p,out,build)
    report(p,out,ds,design)
    exposure(p,out,out)


def exposure(p,out,target):
    """Prioritize further menus without treating exposure as a predicted saving."""
    mass=Counter()
    for r in read(out,'d6-ledgers.tsv'):
        mass[p.refs[key(r)]]+=int(r['joint'])
    priced=Counter()
    for r in read(out,'d6-bands.tsv'):
        priced[key(r)]+=int(r['joint'])
    untouched=Counter()
    zero=Counter()
    for r in read(out,'d6-receipts.tsv'):
        ref=key(r)
        e=int(r['extra'])
        amount=int(r['untouched'])*weights(p,ref)[e]
        untouched[ref]+=amount
        if not e:zero[ref]+=amount
    rows=[]
    for ref,volume in sorted(mass.items(),key=lambda z:(-z[1],z[0])):
        if not volume:continue
        other=0 if ref in MENUS else volume
        check(priced[ref]+untouched[ref]+other==volume,'different exposure')
        rows.append((*ref,len(p.aliases[ref]),priced[ref],untouched[ref],zero[ref],other,volume))
    table(target/'d6-exposures.tsv',
          'box class aliases selected untouched untouched_zero_excess outside joint',rows)
