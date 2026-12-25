"""Audit support of each frozen price and drop the assigned rows without refitting."""
from collections import Counter,defaultdict

from a19_repack import check, records
from a19_repack_rows import CAP,DEN,parse_terms
from a28_cut_display import prove
from a28_reprice import Results, key
from a30_read import aligned
from a31_frontier import SEED
from a35_data import PANEL,CARRY

HEAD = 'rank box piece path source installed signed used priced weighted strict weakened dropped'
TRACK = ('component','site156','growth','display','prior_colour','colour','grow','join',
         'support','quartet','new_display','all')


def run(root,states,before,mode):
    ledger = mode=='ledger'
    path = root/'d10-payments.tsv'
    out = Results(path,HEAD,mode!='fit')
    cards = iter(records(path,HEAD.split())) if ledger else None
    timetables = defaultdict(dict)
    for r in records(root/'bank.tsv'):
        n = int(r['rank'])
        cut = tuple(parse_terms(r['body']).items()),int(r['rhs'])
        timetables[n][cut] = int(r['wave'])
    signed = defaultdict(list)
    for r in records(root/'live-prices.tsv'):
        signed[int(r['rank'])].append(r)
    news = defaultdict(list)
    for name in ('seed-prices','prices'):
        for r in records(root/(name+'.tsv'),SEED.split()):
            news[int(r['rank'])].append(r)
    for n in PANEL:
        z = states[n]
        count = len(z.bank)
        first = count-len(timetables[n])
        addr = n,*key(z.last)
        fixed = {tag:{j for j,label in enumerate(z.labels) if label==tag} for tag in TRACK}
        fixed['all'] = set(range(count))
        totals = defaultdict(Counter)
        for r in signed[n]:
            start = int(r['rows'])-first
            keys = {k-start for k in parse_terms(r['weights']) if k>=start}
            check(len(keys)==int(r['active']) and int(r['gains'])==first,'foreign signed bank')
            for tag,index in fixed.items():
                paid = keys&index
                if paid:
                    totals[tag].update(signed=1,used=len(paid))
        if not ledger:
            p,_,need,ban,b = z.model
            cost = [*b.copies.values()] + [0]*(len(p.bounds)-len(b.copies))
            block = len(p.rows)-count
            stack = before[n].copy() if n in CARRY else [('0',p.bounds)]
            for r in news[n]:
                name,box = stack.pop()
                check((n,*key(r))==addr and r['branch']==name,'misplaced price')
                weights = parse_terms(r['dual'])
                value = int(r['price'])
                check(prove(b.base,cost,p.rows,box,weights)==value,'wrong ordinary dual price')
                keys = {k-block for k in weights if k>=block}
                check(all(timetables[n].get(z.bank[j],0)<=int(r['wave']) for j in keys),
                      'duals on future conditions')
                alternatives = {}
                for tag,index in fixed.items():
                    paid = frozenset(keys&index)
                    if not paid:
                        continue
                    v = totals[tag]
                    v.update(priced=1,weighted=len(paid))
                    if value<=CAP*DEN:
                        continue
                    if paid not in alternatives:
                        loose = {j:w for j,w in weights.items() if j-block not in paid}
                        alternatives[paid] = prove(b.base,cost,p.rows,box,loose)
                    alt = alternatives[paid]
                    v.update(strict=1,weakened=int(alt<value),dropped=int(alt<=CAP*DEN))
                j,k = int(r['variable']),int(r['cut'])
                if j<0:
                    if value<=CAP*DEN:
                        stack.append((name,box))
                else:
                    lo,hi = box[j]
                    check(lo<=k<hi,'wrong split')
                    left,right = box.copy(),box.copy()
                    left[j],right[j] = (lo,k),(k+1,hi)
                    stack.extend([(name+'R',right),(name+'L',left)])
            check(stack==z.model[1],'unreconciled price stack')
        strict = sum(int(r['price'])>CAP*DEN for r in news[n])
        for tag,index in fixed.items():
            v = totals[tag]
            fields = (*addr,tag,len(index),v['signed'],v['used'])
            if ledger:
                r = next(cards)
                aligned(r,' '.join(HEAD.split()[:8]),fields)
                v.update({k:int(r[k]) for k in HEAD.split()[8:]})
            check(0<=v['dropped']<=v['weakened']<=v['strict']<=v['priced']<=len(news[n])
                  and v['strict']<=strict and v['priced']<=v['weighted']<=len(index)*v['priced'],
                  'wrong ordinary credit')
            out.add((*fields,*(v[k] for k in HEAD.split()[8:])))
    out.finish()
