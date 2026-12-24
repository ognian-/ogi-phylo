"""Combine integer exclusions and the repriced wave-19 caps, once per parent."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from a19_repack import check,table,records,pin
from a19_repack_rows import CAP,DEN
from a28_cut_branch import A27,address
from a28_cut_display import MAIN
from a28_cut_bridge import TRIALS
from a28_cut_round import panel as price_panel
from a28_cut_sparse import select, LIMIT


def tree(source, result, joint=False):
    """Count pending siblings as open even when the last visited node closes."""
    pending = ['0']
    weak = pivots = 0
    for _ in range(int(result['nodes'])):
        r = next(source)
        check(address(r)==address(result) and r['rank']==result['rank'],'wrong address')
        check(pending and pending.pop()==r['branch'],'incomplete price tree')
        pivots += int(r['pivots'])
        if joint:
            split = int(r['variable'])>=0
            strict = int(r['price'])>CAP*DEN
        else:
            check(r['bank']==result['bank'],'wrong cut bank')
            split = int(r['split'])!=0
            strict = int(r['numerator'])+int(r['bonus'])>CAP*DEN
        if split:
            check(not strict,'spurious children')
            pending.extend(r['branch']+q for q in 'RL')
        elif not strict:
            weak += 1
    if joint:
        check(weak==int(result['weak']) and len(pending)==int(result['pending']),'wrong open leaves')
    check((not weak and not pending)==bool(int(result['strict'])) and pivots==int(result['pivots'])
          and 0<int(result['nodes'])<=int(result['budget']),'unjustified whole-parent exclusion')


def verify(path,results,joint=False):
    src = iter(records(path))
    for r in results:
        tree(src,r,joint)
    check(next(src,None) is None,'unaccounted price')


def control():
    from copy import deepcopy
    p = dict(box='0',piece='1',rank='2',path='0',bank='m',pivots='1',bonus='0')
    source = [dict(p,split=int(branch=='0'),numerator=CAP*DEN+int(branch!='0'),branch=branch)
              for branch in ('0','0L','0R')]
    result = dict(p,nodes='3',budget='3',strict='1',pivots='3')
    tree(iter(source),result)
    for k in range(5):
        seq,r = deepcopy(source),result.copy()
        if k==0: r.update(nodes='2',budget='2',pivots='2')  # strict left, missing right
        if k==1: seq[-1]['numerator'] -= 1
        if k==2: seq[-1]['branch'] = '0L'
        if k==3: seq[0]['numerator'] += 1
        if k==4: seq[0]['piece'] = '2'
        try:
            tree(iter(seq),r)
        except (ValueError,RuntimeError,AssertionError):
            continue
        raise AssertionError('invalid tree accepted')
    print('Five invalid support ledgers rejected')


def rounded(cuts,proof,ranks,incoming,closed,dest):
    """Reconcile the extra work separately from the original capped comparison."""
    src = iter(records(cuts/'round.tsv'))
    trials = [(label,scale) for label,scales in (('block',(12,24)),('soft',(12,24)),('sum',(8,12)))
              for scale in scales]
    limits = {}
    summary = []
    for n in price_panel(cuts,proof):
        k = ranks[n]
        initial = incoming[k] if k not in closed else 0
        naive = best = initial
        arm,products,slots,hits,gains = '-',0,0,0,0
        for label,scale in trials:
            r = next(src)
            check(int(r['rank'])==n and address(r)==k and (r['bank'],int(r['scale']))==(label,scale),
                  'wrong rounding trial')
            work,space = int(r['products']),int(r['slots'])
            check(0<=work<=2500000 and 0<=space<=1000000,'price budget')
            products += work
            slots += space
            if r['status']!='ok':
                check(r['status'] in ('space','work') and r['tail']==r['naive_tail']=='-','unearned cap')
                continue
            hits += 1
            pair = int(r['naive']),int(r['compatible'])
            a,b = int(r['naive_tail']),int(r['tail'])
            check(0<=b<=a and 0<=pair[0]<=pair[1] and (a==b or pair[0]<pair[1]),'bad rounded prices')
            gains += b<a
            naive = min(naive,a)
            if b<best:
                arm,best = f'{label}-{scale}',b
        limits[k] = naive,best
        summary.append((n,*k,products,slots,hits,gains,arm,initial,naive,best))
    check(next(src,None) is None,'unaccounted rounded tail')
    table(dest/'d10-cuts-round.tsv',
          'rank box piece path products slots finished gains winner initial naive compatible',summary)
    src = iter(records(cuts/'sparse.tsv'))
    old = {(int(r['rank']),r['bank'],int(r['scale'])):r for r in records(cuts/'round.tsv')}
    summary = []
    for n in select(cuts,proof):
        k = ranks[n]
        initial = limits[k][1]
        same = best = initial
        winner,products,skipped,slots,hits,matches = '-',0,0,0,0,0
        for label,scale in trials:
            row = next(src)
            ref = old[n,label,scale]
            check(int(row['rank'])==n and address(row)==k and (row['bank'],int(row['scale']))==(label,scale)
                  and ref['compatible']==row['threshold'],'different sparse price')
            work,ignore,space = (int(row[c]) for c in ('products','skipped','slots'))
            check(0<=work<=LIMIT and 0<=space<=1000000 and ignore>=0,'sparse budget')
            products += work
            slots += space
            skipped += ignore
            if ref['status']=='ok':
                check(row['status']=='ok' and row['tail']==ref['tail'] and row['matched']=='1','wrong recount')
                matches += 1
            if row['status']!='ok':
                check(row['status'] in ('work','space') and row['tail']=='-','sparse refusal')
                continue
            hits += 1
            value = int(row['tail'])
            if work<=2500000:
                same = min(same,value)
            if value<best:
                winner,best = f'{label}-{scale}',value
        limits[k] += same,best
        summary.append((n,*k,products,skipped,slots,hits,matches,winner,initial,same,best))
    check(next(src,None) is None,'unaccounted sparse price')
    table(dest/'d10-cuts-sparse.tsv',
          'rank box piece path products skipped slots finished matched winner initial same effective',summary)
    return limits


def attribution(price,cuts,excluded,final,dest):
    """Keep the same acquired receipts when omitting one or more price arms."""
    supplements = defaultdict(list)
    for path in ('round.tsv','sparse.tsv'):
        for r in records(cuts/path):
            if r['status']=='ok':
                supplements[address(r)].append(int(r['tail']))
    rows = []
    for arm in 'incoming block soft single equal cover joint best'.split():
        after = [0,0,0]
        changed = 0
        for r in price:
            k = address(r)
            cap = int(r[arm])
            left = cap if k not in excluded else 0
            last = min([left,*supplements[k]])
            check(last>=final[k] and (arm!='best' or last==final[k]),'wrong attribution')
            after[0] += cap
            after[1] += left
            after[2] += last
            changed += last>final[k]
        rows.append((arm,*after,changed))
    table(dest/'d10-cuts-transfer.tsv','arm price_only with_exclusions with_supplements weaker',rows)


def continuation(data,receipt,dest):
    """Keep the original signed children, recording each scalar cap exactly once."""
    root = data/A27/'proof'
    for path,digest in (
        ('limits.tsv','c58a913e7a0101adceb7aafc4c2482aef9bba911a9dfa0da06be3f30a98badd9'),
        ('filters.tsv','6f7791019af2c6343c33a13c2d38ed068ff3804d6459bfaef9e2f55f0dc23825'),
        ('leaves-20.tsv','9e663c65d9ad53cf7304c614434958b3108325ac182845640190b058fa77edfc'),
        ('origins-20.tsv','7d2ed6d7ee18debe7cc263db541e0b0e9f661e21a2298b43e6544fd1fe5ac71f')):
        pin(root/path,digest)
    all_children = {address(r):int(r['children']) for r in records(root/'limits.tsv')}
    seen = set()
    children = defaultdict(list)
    for r in records(root/'origins-20.tsv'):
        k = address(r)
        p = *k[:2],r['origin']
        check(k not in seen and p in all_children,'misplaced descendant')
        seen.add(k)
        children[p].append((k[2],int(r['effective'])))
    check(len(seen)==3814 and all(len(children[k])==n for k,n in all_children.items()) and
          sum(len(children[r[1:4]]) for r in receipt)==2524,'changed wave-20 domains')
    ordered = sorted((r for r in receipt if r[-1]),key=lambda r:(-r[-1],r[1:4]))
    plan,queue = [],[]
    total = 0
    for i,r in enumerate(ordered,1):
        desc = children[r[1:4]]
        check(0<r[-1]<=sum(v for _,v in desc),'invalid parent volume')
        total += r[-1]
        plan.append((i,*r[:4],len(desc),r[-1],total))
        queue.extend((i,*r[:4],path,v) for path,v in desc)
    table(dest/'d10-cuts-priorities.tsv','position rank box piece path children effective cumulative',plan[:32])
    table(dest/'domains.tsv','position rank box piece parent path arithmetic',queue)
    print('Wave-20 domains',len(queue),'in',len(ordered),'wave-19 parents')


def collect(cuts,proof,data,dest):
    old = {address(r):int(r['effective']) for r in records(data/A27/'proof/limits.tsv') if int(r['effective'])}
    check(len(old)==2092,'wrong incoming ledger')
    price = list(records(proof/'d10-price-limits.tsv'))
    ranks = {int(r['rank']):address(r) for r in price}
    check(len(price)==len(ranks)==len(old) and set(old)==set(ranks.values()),'address census')
    ordered = sorted(old,key=lambda k:(-old[k],k))
    panel = list(records(cuts/'panel.tsv'))
    keys = [address(r) for r in panel]
    check(keys==ordered[:128] and all(int(r['incoming'])==old[address(r)] and
          ranks[int(r['rank'])]==address(r) for r in panel),'changed cuts panel')
    base = list(records(cuts/'base.tsv'))
    check([(r['rank'],address(r)) for r in base]==[(r['rank'],address(r)) for r in panel],'base panel')
    for r in base:
        check(int(r['denominator'])>0 and int(r['strict'])==
              (int(r['numerator'])>CAP*int(r['denominator'])),'wrong base decision')
    closed = defaultdict(set)
    closed['initial'] = {address(r) for r in base if int(r['strict'])}
    records1 = list(records(cuts/'branch-results.tsv'))
    check([(r['rank'],address(r),r['bank']) for r in records1]==
          [(r['rank'],address(r),arm) for i,r in enumerate(base) if not int(r['strict'])
           for arm in (('memory','held','direct') if i<32 else ('memory',))],'wrong branch schedule')
    verify(cuts/'branches.tsv',records1)
    studies = [('trial',records1)]
    for phase in ('first','later'):
        rows = list(records(cuts/phase/'results.tsv'))
        verify(cuts/phase/'support-prices.tsv',rows)
        studies.append((phase,rows))
    for phase,indices in (('display',MAIN),('bridge',TRIALS)):
        rows = list(records(cuts/phase/f'd10-cuts-{phase}.tsv'))
        check(list(dict.fromkeys(int(r['rank']) for r in rows))==list(indices),'changed joint panel')
        verify(cuts/phase/'prices.tsv',rows,True)
        studies.append((phase,rows))
    for phase,rows in studies:
        for r in rows:
            check(address(r)==ranks[int(r['rank'])] and r['strict'] in ('0','1'),'unrelated result')
            if int(r['strict']):
                closed[r['bank'] if phase=='trial' else phase].add(address(r))
    comparison = []
    incoming = {address(r):int(r['best']) for r in price}
    for size,arms in ((32,('direct','held','memory')),(128,('memory',))):
        for arm in arms:
            tests = [r for r in records1 if address(r) in keys[:size] and r['bank']==arm]
            passed = (closed['initial']|closed[arm])&set(keys[:size])
            check(len(tests)==len({address(r) for r in tests})==len(set(keys[:size])-closed['initial']),
                  'incomplete schedule')
            comparison.append((size,arm,len(tests),sum(int(r['nodes']) for r in tests),
                               sum(int(r['pivots']) for r in tests),sum(int(r['strict']) for r in tests),
                               len(passed),sum(old[k] for k in passed),sum(incoming[k] for k in passed)))
    table(dest/'d10-cuts-comparison.tsv','parents arm attempts nodes pivots strict with_base old_mass paired_mass',
          comparison)
    stages = ('initial','memory','held','direct','first','later','display','bridge')
    prices = rounded(cuts,proof,ranks,incoming,set().union(*closed.values()),dest)
    by_box = defaultdict(Counter)
    receipt = []
    for r in price:
        k = address(r)
        check(old[k]==int(r['incoming']) and 0<=incoming[k]<=old[k],'changed starting volume')
        summary = by_box[k[0]]
        summary['parents'] += 1
        summary['prior'] += old[k]
        summary['paired'] += incoming[k]
        v = incoming[k]
        for stage in stages:
            if k in closed[stage]:
                v = 0
            summary[stage] += v
        extra = prices.get(k,(v,v))
        simple,tight = extra[:2]
        same,best = extra[2:] or (tight,tight)
        check(0<=best<=same<=tight<=simple<=v,'increased final volume')
        summary['naive'] += simple
        summary['compatible'] += tight
        summary['same'] += same
        summary['effective'] += best
        summary['survivors'] += int(best>0)
        receipt.append((int(r['rank']),*k,old[k],incoming[k],
                        ','.join(i for i in stages if k in closed[i]) or '-',v,simple,tight,same,best))
    table(dest/'limits.tsv','rank box piece path A27 paired excluded after_cuts naive compatible same effective',
          sorted(receipt))
    columns = ('parents','prior','paired',*stages,'naive','compatible','same','effective','survivors')
    table(dest/'d10-cuts-boxes.tsv','box '+' '.join(columns),
          [(b,*(v[k] for k in columns)) for b,v in sorted(by_box.items())])
    seen, report = set(), []
    for stage in stages:
        add = closed[stage]-seen
        seen.update(add)
        report.append((stage,len(closed[stage]),len(add),len(seen),sum(old[k] for k in add),
                       sum(incoming[k] for k in add),sum(incoming[k] for k in old.keys()-seen),
                       sum(incoming[k]>0 for k in old.keys()-seen)))
    table(dest/'d10-cuts-union.tsv','stage excluded added unique old_mass paired_mass effective survivors',report)
    check(report[-1][-2]==sum(r[-5] for r in receipt),'combined residue')
    attribution(price,cuts,seen,{r[1:4]:r[-1] for r in receipt},dest)
    continuation(data,receipt,dest)
    print('A28 d10 remaining parents',sum(r[-1]>0 for r in receipt),'upper',sum(r[-1] for r in receipt))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('cuts','proof','data','dest'):
        p.add_argument(name,type=Path)
    a = p.parse_args()
    control()
    collect(a.cuts,a.proof,a.data,a.dest)
