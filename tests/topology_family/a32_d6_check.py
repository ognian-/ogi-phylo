"""Verify the A32 witness accounting from the outside inward."""
from collections import Counter
from itertools import product
from subprocess import run

from a26_marked import check, key, read
from a28_d6 import MENUS
from a31_d6 import details as previous
from a32_d6 import ACTIONS, PRIORITIES, STAGES, SWEEP, details


def check_sums(p,groups,out):
    labels=STAGES
    last=previous(p.a31)
    # Reconstruct regional sums and the sequential incumbent directly
    # from named witness prices in their original rank and excess order.
    old={(key(r),int(r['extra'])):r for r in read(p.a31,'d6-receipts.tsv')}
    totals=Counter()
    changed=Counter()
    paths=Counter()
    num=Counter()
    summary=Counter()
    by_band=Counter()
    # Aggregate first by the original alias at each excess. The key
    # summaries exclude the terms that had no individual witness.
    factors=Counter()
    for (r,extra),receipt in old.items():
        for alias in p.aliases[r]:
            j=int(receipt['k'])+extra-p.meta[alias]
            if 0<=j<len(p.copies[alias]):
                factors[r,extra]+=p.ways[alias]*p.copies[alias][j]
    per_key={}
    for ref,rank,x,y,e,i,known,v in details(out):
        num[ref]+=1
        check(rank==num[ref],'reordered result')
        a,b,left,right,extra,row=next(last)
        check((a,b,left,right,extra)==(ref,rank,x,y,e),"different A31 identity")
        check((x,y,e)==groups[ref][rank-1][1:4] and v[0]==row[-1],'changed witness identity')
        values=dict(zip(labels,v,strict=True))
        record=per_key.setdefault(i,[0]*7)
        record[0]+=1
        for j,name in enumerate(('previous','bridge','five','six','joint'),1):
            record[j]+=factors[ref,e]*values[name]
        record[6]+=factors[ref,e]*known
        b='priced' if rank<=10000 else 'next' if rank<=20000 else 'rest'
        for name,value in values.items():
            totals[ref,e,name]+=value
            by_band[ref,e,b,name]+=value
        incumbent=v[0]
        for j,(_,field,_) in enumerate(ACTIONS):
            trial=values[field]
            if trial<incumbent:
                changed[j]+=1
                incumbent=trial
            paths[ref,e,j]+=incumbent
        check(incumbent==v[-1],'incomplete action path')
        stats=(1,*(values[f]<row[-1] for f in labels[1:]),not values['joint'])
        for j,value in enumerate(stats):summary[ref,b,j]+=value
    check(next(last,None) is None,"unused A31 row")
    check(num=={r:len(group) for r,group in groups.items()},'incomplete row census')
    sweep=read(out,'d6-sweep.tsv')
    check(len(sweep)==9 and {(key(r),r['ranks']) for r in sweep}==
          set(product(MENUS,('priced','next','rest'))),'different bands')
    for r in sweep:
        check(list(map(int,list(r.values())[3:]))==[summary[key(r),r['ranks'],i] for i in range(len(SWEEP.split()))],
              'wrong band total')
    known=set()
    expected=Counter()
    contributions=Counter()
    ranks=('priced','next','rest')
    for r in read(out,'d6-receipts.tsv'):
        ref=key(r)
        k,e=int(r['k']),int(r['extra'])
        prior=old[ref,e]
        check((ref,e) not in known and r['k']==prior['k'] and r['previous']==prior['joint']
              and r['untouched']==prior['untouched'],'different regional record')
        known.add((ref,e))
        unpriced=int(r['untouched'])
        for field in labels:
            check(unpriced+totals[ref,e,field]==int(r[field]),'different regional sum')
        for alias in p.aliases[ref]:
            i=k+e-p.meta[alias]
            if 0<=i<len(p.copies[alias]):
                weight=p.ways[alias]*p.copies[alias][i]
                for field in labels:
                    expected[alias,field]+=weight*int(r[field])
                    for band in ranks:
                        contributions[ref,band,field]+=weight*by_band[ref,e,band,field]
                for j in range(len(ACTIONS)):
                    expected[alias,j]+=weight*(unpriced+paths[ref,e,j])
    check(known==old.keys(),'uncovered region')
    for r,(ref,band) in zip(read(out,'d6-bands.tsv'),product(MENUS,ranks),strict=True):
        check((key(r),r['ranks'])==(ref,band) and
              all(int(r[f])==contributions[ref,band,f] for f in labels),'wrong band weights')
    baseline={key(r):int(r['joint']) for r in read(p.a31,'d6-ledgers.tsv')}
    ledger=read(out,'d6-ledgers.tsv')
    check(set(map(key,ledger))==baseline.keys() and len(ledger)==len(baseline),'missing alias')
    aggregate=Counter()
    progress=Counter()
    classes=Counter()
    for r in ledger:
        a=key(r)
        prev=baseline[a]
        def amount(field):
            return min(prev,expected[a,field]) if p.refs[a] in MENUS else prev
        for field in labels:
            n=amount(field)
            aggregate[field]+=n
            check(int(r[field])==n,'wrong class weight or cap')
        aggregate['classes']+=1
        aggregate['improved']+=int(r['joint'])<prev
        aggregate['zero']+=int(r['joint'])==0
        current=prev
        for j in range(len(ACTIONS)):
            v=amount(j)
            classes[j]+=v<current
            progress[j]+=v
            current=v
    final,=read(out,'d6-final.tsv')
    check(dict(aggregate)=={k:int(v) for k,v in final.items()},'global d6 mismatch')
    cost={r['profile']:int(r['products']) for r in read(out,'d6-profiles.tsv')}
    end=aggregate['previous']
    for j,(r,(name,field,algo)) in enumerate(zip(read(out,'d6-actions.tsv'),ACTIONS,strict=True)):
        start,end=end,progress[j]
        wanted=[name,algo,sum(cost.get(k,0) for k in algo.split('+')),sum(num.values()),changed[j],classes[j],start,end,start-end]
        check(list(r.values())==list(map(str,wanted)),'different work trajectory')
    check(end==aggregate['joint'],'last action not final')
    print('d6 ledger and action totals independently verified',flush=True)
    return per_key


def check_tables(out,counts,design):
    import a31_d6 as prior
    menus,kinds,jobs=design
    check(counts.keys()==set(range(len(menus))),'incomplete key census')
    policy=['constant' if mode=='constant' else 'transport' for mode,_,_ in kinds]
    for i in prior.alignments(menus):policy[i]='prior'
    for label in ('targets','extension','budget'):
        for i,portion in jobs[label]:
            if portion=='all':
                check(policy[i]=='transport','invalid measured key')
                policy[i]=label
    rows={}
    sums=Counter()
    for i,fields in counts.items():
        cells=(*fields,fields[-2]-fields[-1])
        rows[i]=[i,policy[i],*cells]
        for j,c in enumerate((1,*cells)):sums[policy[i],j]+=c
    ordered=sorted(counts,key=lambda i:(-counts[i][-2],i))
    for label,indices in (('priorities',PRIORITIES),('next',ordered[:24]),
                          ('unmeasured',[i for i in ordered if policy[i]=='transport'][:24])):
        for r,i in zip(read(out,'d6-'+label+'.tsv'),indices,strict=True):
            check(list(r.values())==list(map(str,rows[i])),'different key ordering or price')
    for r,kind in zip(read(out,'d6-coverage.tsv'),sorted(set(policy)),strict=True):
        check(r['method']==kind and list(map(int,list(r.values())[1:]))==
              [sums[kind,j] for j in range(9)],'different coverage total')
    print('d6 left hierarchy order and coverage verified',flush=True)


def lifted(nodes,kind,full,solo,trim,child):
    """Build the lift in binary Sankoff coordinates, omitting 960."""
    how,_,mark=kind
    def unpack(cell,width=5):
        m,s=cell
        return tuple((m>>(2*j)&3,s>>(4*j)&15) for j in range(width))
    def minimize(x,y):
        result=[]
        for (u,p),(v,q) in zip(x,y,strict=True):
            a=p+q+int(not u&1)+int(not v&1)
            b=p+q+int(not u&2)+int(not v&2)
            result.append(((a<=b)+2*(b<=a),min(a,b)))
        return tuple(result)
    def item(word,color):
        values=word[:4]+((color,2),word[-1])
        return (sum(u<<(2*j)for j,(u,s)in enumerate(values)),
                sum(s<<(4*j)for j,(u,s)in enumerate(values)))
    counts=Counter({item(unpack(word),mark):n for word,n in full.items()})
    if how=='fixed':return counts
    def shift(word,n):
        if any(s>limit for (u,s),limit in zip(word,(4,4,5,4,4),strict=True)):return
        counts[item(word,1)]-=n
        counts[item(word,3)]+=n
    def without(word):
        return word[:4]+word[-1:]
    tip,=(without(unpack((t,0),6)) for t in nodes[-1][1] if t>>8&3==2)
    for word,n in solo.items():
        shift(minimize(tip,unpack(word)),n)
    if how=='ambiguous':
        for word,n in trim.items():
            rest=unpack(word)
            for cell,k in child.items():
                branch=unpack(cell,6)
                if branch[4][0]==3:
                    other=without(branch)
                    shift(minimize(rest,minimize(tip,other)),n*k)
                    shift(minimize(minimize(rest,tip),other),n*k)
    check(min(counts.values(),default=1)>=0,'infeasible Sankoff lift')
    return +counts


def reverse(build,out,design):
    import a32_d6 as prices
    menus=design[0]
    with (build/'reverse.in').open('w') as stream:
        stream.write(prices.header('bridge'))
        for nodes in menus:stream.write(prices.query('bridge',nodes,True))
    with (build/'reverse.in').open('rb') as src,(build/'reverse.out').open('wb') as dst:
        with (build/'reverse.log').open('wb') as log:
            run([build/'left'],stdin=src,stdout=dst,stderr=log,check=True)
    run(['cmp',build/'reverse.out',out/'d6-bridge.txt'],check=True)
    print('d6 reversed four-site profiles',len(menus),flush=True)


def verify_profiles(build,out,design):
    import a32_d6 as prices
    from a32_d6_literal import native
    menus,kinds,groups=design
    rows=[(r['profile'],int(r['start']),int(r['end']),0,int(r['star_cells']),int(r['products']))
          for r in read(out,'d6-batches.tsv')]
    # Reconstruct the cache flush schedule and input/output totals.
    for r,s in zip(rows,rows[1:]):
        if r[0]==s[0]:
            check(r[0]=='budget' and r[2]%10==0 and r[4]>=prices.LIMIT,
                  'unexpected budget boundary')
    prices.aligned(out,build,design,expand=lifted)
    run(['cmp',build/'d6-aligned.tsv',out/'d6-aligned.tsv'],check=True)
    # A full six-column recurrence bypasses the lift on one real
    # hierarchy from each of its three branches.
    wanted={12:'fixed',45:'tip',1455:'ambiguous'}
    with (build/'aligned').open() as stream:
        for line in stream:
            i,text=line.split(None,1)
            i=int(i)
            if i in wanted:
                check(kinds[i][0]==wanted.pop(i),'wrong direct test')
                check(native(build/'left','child',menus[i])==prices.cells(text),
                      'different native six-site response')
    check(not wanted,'missing direct control')
    for r in read(out,'d6-profiles.tsv'):
        label=r['profile']
        entries=[v for v in rows if v[0]==label]
        tasks=groups[label]
        check(entries[0][1]==0 and entries[-1][2]==len(tasks)
              and all(a[2]==b[1] for a,b in zip(entries,entries[1:])),
              'batch coverage')
        with (out/f'd6-{label}.txt').open() as stream:
            counts=[len(prices.cells(line))for line in stream]
        check(len(counts)==len(tasks),'missing query results')
        totals=[len(set(i for i,part in tasks)),len(counts),sum(counts),
                sum(v[4]for v in entries),sum(v[5]for v in entries)]
        check(totals==list(map(int,list(r.values())[1:])), 'profile totals')
    print('d6 independently lifted all measured profiles and compared direct 12 45 1455',flush=True)


def audit(p,infos,groups,out,build,deep):
    import a32_d6 as prices
    import a31_d6 as prior
    counts=check_sums(p,groups,out)
    prices.exposure(p,out,build)
    run(['cmp',build/'d6-exposures.tsv',out/'d6-exposures.tsv'],check=True)
    if not deep:return
    vol,old=prior.collect(p,groups)
    ds=prior.designs(infos,groups,vol)
    design=prices.queries(p,ds)
    check_tables(out,counts,design)
    reverse(build,out,design)
    verify_profiles(build,out,design)
    prior.index_files(build,p,infos,groups,ds)
    prior.contexts(p,infos,groups,old,ds,build,True)
    common(build)
    prices.solve(p,out,build,True)
    print('d6 charged subsets, directional covers and max-flow replay passed',flush=True)


def common(build):
    # Different physical words can lead to the same pure pricing request.
    # Strip only the reference, rank and the two physical words. Require
    # every cap, original excess, charge and both profile ids to match.
    counts=Counter()
    with (build/'facts').open('rb') as stream:
        for record in stream:
            box,menu,rank,x,y,body=record.split(None,5)
            if menu==b'1':counts[body]+=1
            if menu==b'3':counts[body]-=1
    check(len(counts)==160000 and not any(counts.values()),'different companion contexts')
    print('d6 menus 1 and 3 share all 160000 pricing contexts',flush=True)
