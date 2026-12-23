"""Reconcile licensed losses, scoped siblings and signed mass without importing the search."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a25_balance import key, require, rows, unique

PREVIOUS = 'larch3-A25-B25.utnRMJaI/proof'


def signed(row):
    def group(tag):
        text = row[tag]
        return frozenset() if text=='-' else frozenset(text.split(','))
    return group('required'), group('forbidden')


def check_balance(proof,data):
    old = data/PREVIOUS
    base = unique(old/'origins-17.tsv')
    counts = {k:int(r['effective']) for k,r in base.items()}
    ranked = sorted(counts,key=lambda k:(-counts[k],k))
    stages = []
    def stage(name):
        stages.append((name,len({k[0] for k,n in counts.items() if n}),sum(counts.values())))

    stage('A25')
    choices = unique(proof/'portfolio.tsv')
    require(list(choices)==ranked,'wrong initial priority')
    for k,r in choices.items():
        before,queue,outer,best,main,focus,after = (int(r[x]) for x in
            ('before','queue','outer','best','main','focus','joint'))
        require(counts[k]==before>=max(queue,outer,focus) and min(queue,outer)==best>=main
                and min(main,focus)>=after>=0,'invalid portfolio')
        counts[k] = after
    stage('intersection')
    modes = proof.parent/'modes'
    removed = set()
    for name,prefix in [('transfer','base'),('lift','lift'),('chain','chain'),('reserve','reserve')]:
        drop = set(unique(modes/(prefix+'-excluded.tsv')))
        require(drop<=counts.keys() and removed.isdisjoint(drop),'wrong exclusion scope')
        removed.update(drop)
        for k in drop:
            counts[k] = 0
        stage(name)
    require(removed==unique(modes/'excluded.tsv').keys(),'unmatched exclusion')
    actual = [(r['stage'],int(r['boxes']),int(r['effective'])) for r in rows(proof/'d10-frontier.tsv')]
    require(actual==stages,'wrong sequence of reductions')

    final,terms = check_leaves(old/'leaves-17.tsv',proof,counts,18,':',proof/'d10-boxes.tsv')
    print(f'Verified {len(base)} origins, {len(removed)} exclusions, {len(final)} surviving regions')
    return {k:int(r['effective']) for k,r in final.items()},terms


def check_leaves(basefile,proof,counts,level,delimiter,boxes):
    parents = {k:signed(row) for k,row in unique(basefile).items()}
    leaves = unique(proof/f'leaves-{level}.tsv')
    totals = Counter()
    seen = set()
    terms = Counter()
    for r in rows(proof/'filters.tsv'):
        x = key(r)
        require(x in leaves,'foreign indicator')
        a,b = signed(leaves[x])
        u,v = signed(r)
        coef,m = int(r['coefficient']),int(r['mass'])
        require(a<=u and b<=v and not u&v and coef and m>=0,'invalid term')
        token = (x,r['required'],r['forbidden'])
        require(token not in seen,'duplicate term')
        seen.add(token)
        totals[x] += coef*m
        terms[x] += 1
    final = unique(proof/f'origins-{level}.tsv')
    require(final.keys()==leaves.keys(),'missing branch')
    retained,siblings = Counter(),{}
    for x,r in final.items():
        k = (*x[:2],r['origin'])
        require(k in parents and (x==k or x[2].startswith(k[2]+delimiter)) and r['child']=='-'
                and r['filter'] in ('-',x[2]),'wrong leaf scope')
        need,ban = signed(leaves[x])
        a,b = parents[k]
        other = siblings.setdefault(k,[])
        require(a<=need and b<=ban and not need&ban and
                all(need&q or ban&p for p,q in other),'overlapping or escaped branch')
        other.append((need,ban))
        raw = int(leaves[x]['mass'])
        require((r['filter']=='-')==(x not in totals),'signed index')
        actual = raw if x not in totals else totals.pop(x)
        require(0<actual==int(r['effective'])<=raw,'incorrect signed count')
        retained[k] += actual
    require(not totals and dict(retained)=={k:m for k,m in counts.items() if m},'parent budget mismatch')
    box_counts = {int(r['box']):int(r['effective']) for r in rows(boxes)}
    require(box_counts=={b:sum(m for k,m in counts.items() if k[0]==b)
                         for b in {k[0] for k in counts}},'wrong boxes')
    return final,terms


def concentration(stage,counts,terms):
    """Price the same term caps on each frontier, including its filtered-out tail."""
    ranked = sorted(counts,key=lambda k:(-counts[k],k))
    for cap in (4,8,12,16,24,32,64,96,None):
        ids = [k for k in ranked if cap is None or terms[k]<=cap]
        for limit in (96,192,384,None):
            part = ids[:limit]
            yield (stage,cap or 'all',limit or 'all',len(part),sum(terms[k] for k in part),
                   sum(counts[k] for k in part),sum(counts.values()))


def check_refresh(proof,data):
    counts,terms = check_balance(proof,data)
    opening = sum(counts.values())
    candidates = sorted((k for k in counts if terms[k]<=12),key=lambda k:(-counts[k],k))
    work = proof/'refresh'
    acquired = list(rows(work/'acquired.tsv'))
    order = iter(rows(work/'order.tsv'))
    bills = list(rows(proof/'d10-refresh.tsv'))
    fields = ['closures','screens','queries','terms']
    purchases = {}
    def charge(r):
        delta = Counter({x:int(r[x]) for x in fields})
        require(min(delta.values())>=0,'negative bill')
        return delta
    def validate(r,arm,j,depth,ledger,paid):
        expect = [j,len(depth),j-len(depth),sum(not m for m in ledger.values())]
        expect += [paid[x] for x in fields]+[opening,sum(ledger.values())]
        require(r['arm']==arm and [int(v) for x,v in r.items() if x!='arm']==expect,'changed summary')
    for arm,width,limit in [('global',1,384),('local',1,256),('batch16',16,256),('breadth',128,256)]:
        keys = candidates if arm=='global' else candidates[:128]
        ledger,depth,paid = dict(counts),Counter(),Counter()
        j = 0
        while j<limit:
            group = [k for k in keys if ledger[k] and depth[k]<4]
            require(group,'empty queue')
            group.sort(key=lambda k:-ledger[k])
            for k in group[:min(width,limit-j)]:
                j += 1
                depth[k] += 1
                row = next(order)
                idx = purchases.setdefault((k,depth[k]),len(purchases)+1)
                r = acquired[idx-1]
                require(key(row)==key(r)==k and int(r['id'])==int(row['id'])==idx
                        and row['arm']==arm and j==int(row['step']) and
                        depth[k]==int(row['visit'])==int(r['visit']),'stale refresh priority')
                require(ledger[k]==int(r['before'])>=int(r['after'])>=0,'bad refreshed price')
                ledger[k] = int(r['after'])
                require(int(row['remaining'])==sum(ledger.values()),'wrong running total')
                paid.update(charge(r))
                if j%16==0:
                    validate(bills.pop(0),arm,j,depth,ledger,paid)
    require(not next(order,None) and len(acquired)==len(purchases) and len(bills)==1,'surplus operation')
    after,depth,paid = dict(counts),Counter(),Counter()
    for r in acquired:
        k = key(r)
        depth[k] += 1
        require(int(r['visit'])==depth[k] and after[k]==int(r['before']),'prefix discontinuity')
        after[k] = int(r['after'])
        paid.update(charge(r))
    validate(bills[0],'all',len(acquired),depth,after,paid)
    final,last_terms = check_leaves(proof/'leaves-18.tsv',work,after,19,'!',proof/'d10-final-boxes.tsv')
    expected = [('parent',len(counts),opening),('refreshed',len(final),sum(after.values()))]
    require([(r['stage'],int(r['domains']),int(r['effective'])) for r in rows(proof/'d10-final.tsv')]==expected,
            'invalid final ledger')
    print(f'Verified {len(purchases)} distinct visits and {len(final)} final regions')
    closing = {k:int(r['effective']) for k,r in final.items()}
    records = [('stage','max_terms','limit','regions','terms','selected','total'),
               *concentration('parent',counts,terms),*concentration('refreshed',closing,last_terms)]
    return ''.join('\t'.join(map(str,row))+'\n' for row in records).encode()


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('data',type=Path)
    modes = p.add_mutually_exclusive_group()
    modes.add_argument('--write-profile',action='store_true')
    modes.add_argument('--check-profile',action='store_true')
    args=p.parse_args()
    result = check_refresh(args.root,args.data)
    profile = args.root/'d10-concentration.tsv'
    if args.write_profile:
        with profile.open('xb') as f:
            f.write(result)
    if args.check_profile:
        require(profile.read_bytes()==result,'incorrect concentration profile')
