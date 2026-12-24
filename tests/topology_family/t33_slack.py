"""Exploratory tolerances chosen after looking at the registered purchase misses."""
from collections import Counter,defaultdict
from itertools import product

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import deploy,paths
from t33_effects import COHORTS,member,mean,merit,vote,wtl
from t33_rule import LIMITS

FILES = ('t33-tolerance.tsv','t33-tolerance-summary.tsv')
RANGES = (0,1,2,3,'all')
BASIS = ('total','optional')
CAPS = ('primary','half','screen')


def select(rows,basis,allowance):
    # Only current sample features. Use neutral order again to break ties
    # after comparing the predicted overlaps on the surviving candidates.
    peak = max(r['neutral'] for r in rows)
    keep = [r for r in rows if allowance=='all' or peak-r['neutral']<=allowance]
    field,charge = ('predicted','test') if basis=='total' else ('optional','optional_fee')
    choice = max(keep,key=lambda r:(r[field],r['neutral']))
    cost = 0 if allowance==0 else 8
    if len(keep)>1:
        cost += sum(r[charge] for r in keep)+(1 if allowance==0 else 2)*(len(keep)-1)
    return choice['ordinal'],cost,len(keep)


def evaluate(out,dest):
    data = defaultdict(list)
    for r in read(dest/'t33-readings.tsv'):
        data[r['trial']].append({k:int(r[k]) for k in
                                 ('ordinal','neutral','predicted','test','optional','optional_fee')})
    replies = read(out/'live/t33-screens.tsv')
    decisions = {}
    for v in replies:
        trial = v['trial']
        for b,d in product(BASIS,RANGES):
            i,fee,k = decisions[trial,b,d] = select(data[trial],b,d)
            if b=='total' and d==0:
                check((i,fee)==(int(v['screen']),int(v['tie'])),'changed prior choice')
    baseline = {(r['trial'],r['cap'],r['method']):r for r in read(dest/'budgets.tsv')}
    ledger = paths(out/'live')
    stats,rows,sections = Counter(),[],[]
    for v in replies:
        trial = v['trial']
        branch = ledger[trial]
        for cap,b,d in product(CAPS,BASIS,RANGES):
            j,extra,k = decisions[trial,b,d]
            original = baseline[trial,cap,'screen']
            money = LIMITS[cap] or tuple(int(original['max_'+m]) for m in ('tbr','profile','grammar'))
            adjusted = dict(v,screen=j,tie=extra)
            r = deploy(adjusted,branch,'screen','diagnostic',money,stats,[])
            if b=='total' and d==0:
                check(original['winner']==r['winner'] and
                      all(int(original[m])==r[m] for m in ('tbr','profile','grammar_work')),
                      'charged baseline mismatch')
            item = dict(panel=v['panel'],trial=trial,cap=cap,basis=b,tolerance=d,selected=j,
                        changed=int(j!=int(v['screen'])),survivors=k,test=extra,
                        complete=r['complete'],price=r['price'],count=r['count'],room=r['room'],
                        tbr=r['tbr'],profile=r['profile'],grammar_work=r['grammar_work'],
                        screen=vote(r,original),four=vote(r,baseline[trial,cap,'four']))
            for name,key in [('grant2','second'),('purchase','purchase'),('grant3','winner')]:
                top = max(merit(branch[name,q]) for q in range(1,5))
                item[name] = int(r[key]==branch[name,j]['state'] and merit(branch[name,j])==top)
            rows.append(item)
    for cohort,cap,b,d in product(COHORTS,CAPS,BASIS,RANGES):
        batch = [r for r in rows if (r['cap'],r['basis'],r['tolerance'])==(cap,b,d) and member(r,cohort)]
        counts = ('complete','changed','grant2','purchase','grant3')
        means = ('tbr','profile','grammar_work','price','count','room')
        sections.append(dict(panel=cohort,cap=cap,basis=b,tolerance=d,n=len(batch),
                             **{k:sum(r[k] for r in batch) for k in counts},
                             **{'mean_'+k:mean(batch,k) for k in means},
                             screen_wtl=wtl(r['screen'] for r in batch),four_wtl=wtl(r['four'] for r in batch)))
    for f,items in zip(FILES,(rows,sections),strict=True):
        save(dest/f,items)
