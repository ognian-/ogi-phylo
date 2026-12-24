"""Hard vector caps and independent paid retries on the T32 histories."""
from collections import Counter, defaultdict
from fractions import Fraction
from itertools import product

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from u30_account import Account, key

METHODS = ('first','second','release','veto','fullscan')
TARIFFS = ('policy','conditional')
CAPS = {'quarter':(1000000,750000,16000000),'half':(2000000,1500000,32000000),
        'full':(4000000,3000000,64000000),'first':None,'release':None,'unlimited':None}
COST = ('tbr','profile','grammar_work')
FILES = ('t32-summary.tsv','t32-funding.tsv','t32-primary.tsv','t32-retries.tsv',
         'budgets.tsv','transactions.tsv')


def merit(r):
    return -int(r['price']),int(r['count'])


def category(v,matched):
    if v['cell']=='sentinel':
        return 'sentinel'
    if v['veto']=='1':
        return 'veto'
    if v['switch']=='0':
        return 'stay'
    return 'matched' if (v['group'],v['lane'],v['first'],v['cell']) in matched else 'unpaired'


def selection(v,method):
    return {'first':'a','second':'b','release':v['release'],'veto':v['choice'],
            'fullscan':v['choice']}[method]


def expenses(v,arm,method,tariff):
    extra = int(v['setup']) if tariff=='conditional' else 0
    credit = 0
    if method in ('release','veto','fullscan'):
        extra += int(v['draws'])+int(v['probes'])
        credit = int(arm['grant1']['sample'])
        if method!='release':
            extra += int(v['paired' if method=='veto' else 'full'])
    return extra,credit


def plan(v,pair,method,tariff,series):
    """Reuse only the already funded common prefix. Charge siblings separately."""
    branch = pair[selection(v,method)]
    states = [branch[k] for k in ('install','grant1','repair',*series)]
    extra,credit = expenses(v,branch,method,tariff)
    path = []
    total = [0,0,0]
    for r in states:
        stage = r['stage']
        old = branch[{'install':'base','grant1':'install','repair':'grant1','grant2':'repair'}[stage]]
        check(r['parent']==old['state'],'sibling chained into next grant')
        charge = [int(r[k])-int(old[k]) for k in COST]
        if stage=='install':
            charge[-1] += extra
        if stage=='grant1':
            charge[-1] -= credit
        check(min(charge)>=0 and any(charge), 'backwards or free transaction')
        for i,k in enumerate(charge):
            total[i] += k
        path.append((old,r,tuple(charge),tuple(total)))
    return path


def reject(a,receipt,cost,remaining):
    try:
        a.accept(receipt,cost,remaining)
    except AssertionError:
        return
    raise AssertionError('unsafe transaction')


def funded(v,path,method,tariff,name,cap,limit,stats,transactions):
    """An authorization for a fresh sibling must name the same repair, the
    new donor, unspent budget and retained incumbent. Test replay on all caps.
    """
    winner = path[0][0]
    stats['paths'] += 1
    spent = (0,0,0)
    grants = 0
    step = 'base'
    previous = None
    for old,r,delta,total in path:
        state = key(old['version'],winner['state'],winner['version'],r['state'],
                    tariff,method,name,cap,limit,spent)
        acct = Account(old['state'],old['grammar'],old['payment'],state)
        receipt = acct.address()
        if previous is not None:
            reject(acct,previous,0,0)
            stats['reused'] += 1
        for d in delta:
            if d:
                reject(acct,receipt,d,d-1)
                stats['short'] += 1
        # A wrong payment key must fail even with a zero nominal charge.
        alien = Account(old['state'],old['grammar'],'wrong',state)
        reject(alien,receipt,0,0)
        stats['wrong_payment'] += 1
        remaining = tuple(u-s for u,s in zip(limit,spent,strict=True))
        check(min(remaining)>=0,'overspent parent')
        if any(d>u for d,u in zip(delta,remaining,strict=True)):
            stats['stopped'] += 1
            break
        for d,u in zip(delta,remaining,strict=True):
            acct.accept(receipt,d,u)
        previous = receipt
        if r['stage']=='grant2':
            grants += 1
            # The first completed second grant becomes incumbent, including
            # its released rights. Keep that branch on an exact sibling tie.
            if grants==1 or merit(r)>merit(winner):
                winner = r
        else:
            winner = r
        spent = total
        step = r['stage']
        stats['committed'] += 1
        if cap=='full' and name=='best4' and tariff=='policy':
            transactions.append(dict(trial=v['trial'],method=method,parent=old['state'],
                                     receipt=receipt,action=r['state'],winner=winner['state'],
                                     take_tbr=delta[0],take_profile=delta[1],take_grammar=delta[2],
                                     tbr=spent[0],profile=spent[1],grammar=spent[2]))
    # Independently sum cumulative path bills at all affordable stages.
    fit = [x for x in path if all(a<=b for a,b in zip(x[3],limit,strict=True))]
    best = max([path[0][0],*[x[1] for x in fit]],key=merit)
    check(merit(best)==merit(winner) and spent==(fit[-1][3] if fit else (0,0,0)), 'cap drift')
    return dict(method=method,chosen=selection(v,method),price=int(winner['price']),
                count=int(winner['count']),stage=step,complete=int(len(fit)==len(path)),
                attempts=grants,winner=winner['state'],version=winner['version'],
                room=int(winner['room']),held=winner['held'],inherited=winner['inherited'],
                tbr=spent[0],profile=spent[1],grammar_work=spent[2])


def make_pair(path):
    arms = {'a':{},'b':{}}
    for r in path:
        k = int(r['ordinal']) if r['stage']=='grant2' else r['stage']
        check(k not in arms[r['offer']], 'duplicate event')
        arms[r['offer']][k] = r
    return arms


def compare(r,other,prefix):
    a,b = merit(r),merit(other)
    r[prefix+'_result'] = (a>b)-(a<b)
    r[prefix+'_score'] = a[0]-b[0]
    r[prefix+'_volume'] = a[1]-b[1] if a[0]==b[0] else 0


def mass(v):
    return Fraction(int(v['mass']),12*int(v['total'])) if int(v['mass']) else Fraction(0)


def summary(rows, series, mode, cap, method):
    w = [Fraction(r['weight'])/(4 if series=='each' else 1) for r in rows]
    check(sum(w)==1, 'non-unit mass')
    def avg(f):
        return sum(p*f(r) for p,r in zip(w,rows,strict=True))
    # Average the sibling responses within each sampled first pair.
    # With two first pairs in each cell, the unbiased design variance
    # for its mean is (response_1 - response_2)^2 / 4.
    def variance(f):
        batches = defaultdict(Fraction)
        for r,p in zip(rows,w,strict=True):
            batches[r['trial']] += p*f(r)
        groups = defaultdict(list)
        for trial,y in batches.items():
            groups[trial.rsplit('.',1)[0]].append(y)
        check(len(groups)==38 and all(len(x)==2 for x in groups.values()), 'not paired')
        return sum((x-y)**2 for x,y in groups.values())
    result = dict(series=series,tariff=mode,cap=cap,method=method,n=len(rows),
                  complete=sum(r['complete'] for r in rows),
                  attempts=sum(r['attempts'] for r in rows),
                  total_score=sum(r['price'] for r in rows),
                  at629=sum(r['price']==629 for r in rows))
    for k in (*COST,'price','count','attempts','complete'):
        result['expected_'+k] = avg(lambda r:r[k])
    result['p629'] = avg(lambda r:int(r['price']==629))
    for ref in ('first','release','one'):
        outcomes = [r[ref+'_result'] for r in rows]
        result[ref+'_wtl'] = '/'.join(str(outcomes.count(x)) for x in (1,0,-1))
        for k in ('score','result'):
            for case,name in ((1,'win'),(-1,'loss')):
                result[ref+'_'+k+'_'+name] = avg(lambda r:int(case*r[ref+'_'+k]>0))
        result[ref+'_delta'] = avg(lambda r:r[ref+'_score'])
        result[ref+'_score_variance'] = variance(lambda r:r[ref+'_score'])
        result[ref+'_volume'] = avg(lambda r:r[ref+'_volume'])
    return result


def score(out,dest):
    stats = defaultdict(Counter)
    paired = {(r['group'],r['lane'],r['first'],r['cell']) for r in read(out/'t32-strata.tsv')
              if r['mate']!='-'}
    paths = defaultdict(list)
    for r in read(out/'t32-states.tsv'):
        paths[r['trial']].append(r)
    ledger,transactions,primary,retries = [],[],[],[]
    indexed = defaultdict(list)
    for v in read(out/'t32-decisions.tsv'):
        typ = category(v,paired)
        pair = make_pair(paths[v['trial']])
        for tariff in TARIFFS:
            originals = {}
            views = [('one',(1,)),('two',(2,)),('three',(3,)),('four',(4,)),
                     ('best2',(1,2)),('best4',(1,2,3,4))]
            if typ=='sentinel':
                views.append(('best8',tuple(range(1,9))))
            for name,series in views:
                plans = {k:plan(v,pair,k,tariff,series) for k in METHODS}
                for cap,threshold in CAPS.items():
                    limits = threshold
                    if cap in ('release','first'):
                        limits = plans[cap][-1][-1]
                    done = {}
                    for k in METHODS:
                        maximum = limits or plans[k][-1][-1]
                        state = funded(v,plans[k],k,tariff,name,cap,maximum,
                                       stats[tariff,cap,k],transactions)
                        done[k] = dict(trial=v['trial'],group=v['group'],lane=v['lane'],
                                       category=typ,weight=str(mass(v)),series=name,tariff=tariff,
                                       cap=cap,**state)
                    for k,r in done.items():
                        if name=='one':
                            originals[cap,k] = r
                        compare(r,done['first'],'first')
                        compare(r,done['release'],'release')
                        compare(r,originals[cap,k],'one')
                        ledger.append(r)
                        if typ!='sentinel':
                            indexed[name,tariff,cap,k].append(r)
                            if len(series)==1:
                                indexed['each',tariff,cap,k].append(r)
                        if tariff=='policy' and cap=='full':
                            if name=='one':
                                primary.append(r)
                            if name in ('best2','best4','best8') and k in ('release','veto'):
                                retries.append(r)
    checks = []
    for (mode,cap,k),n in stats.items():
        checks.append(dict(tariff=mode,cap=cap,method=k,
                           **{name:n[name] for name in ('paths','stopped','committed','short',
                                                        'wrong_payment','reused')}))
    summaries = [summary(indexed[key],*key) for key in
                 product(('one','each','best2','best4'),TARIFFS,CAPS,METHODS)]
    for name,rows in zip(FILES,(summaries,checks,primary,retries,ledger,transactions),strict=True):
        save(dest/name,rows)
