"""Reconstruct T31 decisions, including counterfactual order and the actual work caps."""
from collections import defaultdict
from itertools import product
from random import Random

from a15_founder import check, table
from a15_founder_native import read
from t28_live_report import ENDPOINT, endpoint, value
from t28_live_run import COST
from t30_live_report import KEYS, affordable, bill, key
from t31_forecast import LANES, REPLICATES, CAP, METHODS
from t31_live_open import GROUPS, FILES, save

PUBLISH = [*FILES,'t31-forecast-results.tsv','t31-forecast-gates.tsv',
           *['t31-live-'+k+'.tsv' for k in ('endpoints','audit','repairs','effects',
                                            'grants','budgets','summary','frontier','paired')]]
CAPS = ('quarter','half','full','first','release','all')
BASELINES = ('first','second','release','wait5')


def validate(c, offers, signatures):
    """Use the full-scan counts to audit the signed rule and vice versa."""
    g,lane,rep = idx = key(c)
    rows, sig = offers[idx], signatures[idx]
    check([r['name'] for r in rows] in (['a'],['a','b']), 'invalid candidate set')
    coin = Random(f'T31/order/{g}/{lane}/{rep//2}').randrange(2)
    rev = coin != rep % 2
    checks = ('high','low') if rev and len(rows)==2 else ('low','high')
    check(str(int(rev)) == sig['reversed'] and
          all(q['origin']==checks[k] and q['reversed']==sig['reversed'] for k,q in enumerate(rows)),
          'incorrect randomization')
    a,b = rows[0],rows[-1]
    for r in rows:
        used = int(r['used'],16)
        mask = int(r['mask'],16)
        check(not used & ~mask and mask.bit_count()==int(r['size']) and
              used.bit_count()==int(r['released']), 'invalid release mark')
    check(all(a[k]==b[k] for k in ('price','count','size')) and
          (rep >= 2 or a['rank']==b['rank']), 'unmatched pair')
    if len(rows)>1:
        check((int(a['mask'],16)>int(b['mask'],16)) == rev and a['mask']!=b['mask'], 'mask order')
        check(int(sig['outside'])==int(a['outside'])+int(b['outside']), 'incomplete rotation sets')
    delta = int(a['neutral'])-int(b['neutral'])
    check(delta == int(sig['delta']), 'different neutral difference')
    method = c['method']
    first,second = (b,a) if method=='reverse' else (a,b)
    if method=='reverse':
        delta = -delta
    draw = probes = credit = nni = switch = veto = 0
    selected = first['name']
    if method=='wait5':
        selected = '-'
    elif method in ('low','high','second'):
        if method=='second':
            selected = second['name']
        else:
            selected = next((r['name'] for r in rows if r['origin']==method),'a')
    elif method!='first' and len(rows)==2:
        switch = int(int(second['used'],16).bit_count() > int(first['used'],16).bit_count())
        if switch and method!='release':
            veto = int(delta >= 2)
            nni = int(sig['fee']) if method!='full' else int(a['full_fee'])+int(b['full_fee'])+1
        chosen = second if switch and not veto else first
        selected = chosen['name']
        draw = sum(int(r['sample']) for r in rows)
        probes = sum(int(r['probes']) for r in rows)+1
        credit = int(chosen['sample'])
    check(c['selected']==selected and
          tuple(int(c[k]) for k in ('switch','veto','draws','probes','credit','nni','screen')) ==
          (switch,veto,draw,probes,credit,nni,draw+probes+nni), 'invalid assignment or fee')
    if method=='veto':
        check(all(int(r['selected']) == int(r['name']==selected) for r in rows), 'changed proposal')


def budget(name, group):
    if name == 'all':
        return None
    if name in ('release','first'):
        choice,path = group[name]
        return bill(path[-1],choice)
    return tuple(x//{'quarter':4,'half':2,'full':1}[name] for x in CAP)


def compare(ids, name, group, sig):
    cap = budget(name,group)
    reached = {k: affordable(*pair,cap) for k,pair in group.items()}
    for k in METHODS:
        c,path = group[k]
        r = reached[k]
        tbr,profile,grammar = bill(r,c)
        out = dict(zip(KEYS,ids,strict=True))
        out.update(stream=sig['stream'],reversed=sig['reversed'],cap=name,method=k,chosen=c['selected'],
                   stage=r['stage'],price=r['price'],count=r['count'],tbr=tbr,profile=profile,
                   grammar=grammar,net_screen=grammar-int(r['grammar']),
                   nni=int(c['nni']) if r['stage']!='base' else 0,
                   complete=int(r['stage']=='grant2'),key=r['key'])
        for baseline in BASELINES:
            a,b = value(r),value(reached[baseline])
            out[baseline+'_price'] = b[0]-a[0]
            out[baseline+'_result'] = (a>b)-(a<b)
            out[baseline+'_volume'] = a[1]-b[1] if a[0]==b[0] else '-'
        yield out


def brief(rows):
    def total(k):
        return sum(int(r[k]) for r in rows)
    out = dict(cap=rows[0]['cap'],method=rows[0]['method'],trials=len(rows),complete=total('complete'),
               score=total('price'),at629=sum(int(r['price'])==629 for r in rows),
               tbr=total('tbr'),profile=total('profile'),grammar=total('grammar'),
               net_screen=total('net_screen'),nni=total('nni'))
    for b in BASELINES:
        losses = [r[b+'_price'] for r in rows]
        out[b+'_price'] = sum(losses)
        out[b+'_price_wins'] = sum(x<0 for x in losses)
        out[b+'_price_losses'] = sum(x>0 for x in losses)
        outcomes = [r[b+'_result'] for r in rows]
        out[b+'_wtl'] = '/'.join(str(outcomes.count(x)) for x in (1,0,-1))
        out[b+'_volume'] = sum(r[b+'_volume'] for r in rows if r[b+'_volume'] != '-')
    return out


def forecast(ids, offers, group, sig, effects):
    out = dict(zip(KEYS,ids,strict=True))
    a,b = offers[0],offers[-1]
    peak = max(value(group[k][1][-1]) for k in ('first','second'))
    def state(k,at):
        return next(r for r in group[k][1] if r['stage']==at)
    def gain(k):
        r = state(k,'grant1')
        return int(r['source_price'])-int(r['donor_price'])
    def best(k):
        return value(group[k][1][-1])
    c = group['veto'][0]
    out.update(stream=sig['stream'],reversed=sig['reversed'],offers=len(offers),
               first=a['origin'],delta=sig['delta'],native_delta=gain('first')-gain('second'),
               first_gain=gain('first'),second_gain=gain('second'),
               first_release=a['released'],second_release=b['released'],switch=c['switch'],veto=c['veto'],
               choice=c['selected'],reverse=group['reverse'][0]['selected'],
               informative=int(best('first')!=best('second')),best_price=-peak[0],best_count=peak[1],
               signed_work=c['nni'],full_work=group['full'][0]['nni'])
    for k in METHODS:
        if k!='wait5':
            out[k+'_hit'] = int(best(k)==peak)
    for r,eff in zip(offers,effects,strict=True):
        check((r['name'],r['used'],r['released']) == (eff['name'],eff['predicted_mask'],
              eff['predicted']), 'misaligned prediction')
    return out


def selection_summary(label, rows):
    def total(k):
        return sum(int(r[k]) for r in rows)
    active = [r for r in rows if int(r['informative'])]
    out = dict(panel=label,runs=len(rows),pairs=sum(r['offers']==2 for r in rows),
               low_first=sum(r['first']=='low' for r in rows),switches=total('switch'),vetoes=total('veto'),
               informative=len(active),reversed_choices=sum(r['choice']!=r['reverse'] for r in rows),
               signed=total('signed_work'),full=total('full_work'))
    for k in METHODS:
        if k!='wait5':
            out[k+'_hits'] = total(k+'_hit')
            out[k+'_informative'] = sum(r[k+'_hit'] for r in active)
    return out


def panels(rows):
    yield 'all',rows
    for s in ('shared','independent'):
        yield s,[r for r in rows if r['stream']==s]
    for k in ('0','1'):
        yield ('low_first','high_first')[int(k)],[r for r in rows if r['reversed']==k]


def frontier(groups):
    """Report each change in relative outcomes as common caps advance."""
    clock = 192000000
    def ticks(c,path):
        return {max(v*(clock//l) for v,l in zip(bill(r,c),CAP,strict=True)):value(r) for r in path}
    def at(events,t):
        return events[max(k for k in events if k<=t)]
    for m,ref in [('veto','first'),('veto','release'),('veto','full'),('release','first')]:
        both = [(ticks(*g[m]),ticks(*g[ref])) for g in groups]
        bounds = sorted({t for pair in both for path in pair for t in path if t<=clock} | {clock+1})
        previous = None
        for lo,hi in zip(bounds,bounds[1:]):
            endpoints = [(at(a,lo),at(b,lo)) for a,b in both]
            result = dict(score_gain=sum(a[0]-b[0] for a,b in endpoints),
                          wins=sum(a>b for a,b in endpoints),losses=sum(a<b for a,b in endpoints),
                          score_wins=sum(a[0]>b[0] for a,b in endpoints),
                          score_losses=sum(a[0]<b[0] for a,b in endpoints))
            if previous!=result:
                if previous is not None:
                    yield dict(method=m,reference=ref,first_tick=start,last_tick=lo-1,**previous)
                start,previous = lo,result
        yield dict(method=m,reference=ref,first_tick=start,last_tick=clock,**previous)


def summarize(live,dest):
    def data(stem):
        return read(live / ('t31-'+stem+'.tsv'))
    offers,effects,paths = defaultdict(list),defaultdict(list),defaultdict(list)
    for r in data('forecast-offers'):
        offers[key(r)].append(r)
    for r in data('live-effects'):
        effects[key(r)].append(r)
    sig = {key(r):r for r in data('forecast-signatures')}
    decisions = data('forecast-choices')
    choices = {(key(r),r['method']):r for r in decisions}
    check(len(choices)==len(decisions) and set(choices)==set(product(offers,METHODS)), 'missing policy')
    for r in decisions:
        validate(r,offers,sig)
    for r,tag in zip(data('live-actions'),data('live-labels'),strict=True):
        check(all(r[k]==tag[k] for k in (*KEYS,'arm','offer','stage','price','count')), 'label drift')
        check(int(r['grammar']) == sum(int(r[k]) for k in COST[2:]), 'bill mismatch')
        path = paths[key(r),r['arm'],r['offer']]
        check(not path or value(r)>=value(path[-1]), 'uphill path')
        path.append(r|tag)
    check(len(paths)==GROUPS*LANES*REPLICATES+sum(len(v) for v in offers.values()),
          'incomplete controls')
    endpoints = []
    for ((g,lane,rep),arm,name),path in paths.items():
        record = endpoint(g,arm,name,path)
        endpoints.append([g,lane,rep,*record[1:]])
    table(dest/'t31-live-endpoints.tsv',ENDPOINT.replace('group ','group lane replicate '),endpoints)
    groups,results,budgets,totals = {},[],[],[]
    for ids in product(range(GROUPS), range(LANES), range(REPLICATES)):
        group = groups[ids] = {}
        for k in METHODS:
            c = choices[ids,k]
            arm = 'wait5' if k=='wait5' else 'refill'
            group[k] = c,paths[ids,arm,c['selected']]
            check(group[k][1][-1]['stage']=='grant2', 'incomplete horizon')
        results.append(forecast(ids,offers[ids],group,sig[ids],effects[ids]))
        for cap in CAPS:
            budgets.extend(compare(ids,cap,group,sig[ids]))
    by_group = []
    for cap,method in product(CAPS,METHODS):
        part = [r for r in budgets if r['cap']==cap and r['method']==method]
        check(len(part)==GROUPS*LANES*REPLICATES,'missing trajectory')
        for label,subset in panels(part):
            totals.append(dict(panel=label,**brief(subset)))
        if method=='veto':
            for g in range(GROUPS):
                by_group.append(dict(group=g,**brief([r for r in part if r['group']==g])))
    gates = [selection_summary(k,v) for k,v in panels(results)]
    for name,body in [('live-frontier',list(frontier(groups.values()))),('forecast-results',results),
                      ('forecast-gates',gates),('live-budgets',budgets),('live-summary',totals),
                      ('live-paired',by_group)]:
        save(dest/f't31-{name}.tsv',body)
