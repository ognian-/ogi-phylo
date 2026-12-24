"""Matched release contrasts, repeated actual outcomes and historical controls."""
from collections import defaultdict
from itertools import combinations

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t32_plan import T31
from t32_score import category, merit, make_pair, mass

FILES = ('t32-pairs.tsv','t32-matched.tsv','t32-effects.tsv','t32-variability.tsv',
         't32-sentinels.tsv','t32-room.tsv')


def signs(a,b):
    return (a>b)-(a<b)


def wtl(seq):
    return '/'.join(str(seq.count(k)) for k in (1,0,-1))


def treatment(v,pair,which):
    n = int(v['seconds'])
    a,b = pair['a'],pair['b']
    ga,gb = a['grant1'],b['grant1']
    fixed,other = a['repair'],b['repair']
    header = dict(trial=v['trial'],group=v['group'],lane=v['lane'],cell=v['cell'],first=v['first'],
                  category=which,weight=mass(v),neutral_delta=v['delta'],releases_a=int(ga['released'],16).bit_count(),
                  releases_b=int(gb['released'],16).bit_count(),fresh_a=ga['fresh'],fresh_b=gb['fresh'])
    def gain(x):
        return int(x['source_price'])-int(x['donor_price'])
    diffs = [(merit(a[i]),merit(b[i])) for i in range(1,n+1)]
    results = [signs(x,y) for x,y in diffs]
    scores = [x[0]-y[0] for x,y in diffs]
    return dict(**header,physical_a=gain(ga),physical_b=gain(gb),physical=gain(ga)-gain(gb),
                repaired=signs(merit(fixed),merit(other)),repair_gain=merit(fixed)[0]-merit(other)[0],
                initial=results[0],initial_gain=scores[0],wtl=wtl(results),
                score_wtl=wtl([signs(d,0) for d in scores]),score_gain=sum(scores),
                varying=int(len(set(results))>1),flips=int(min(results)<0<max(results)),
                both_prices=int(min(scores)<0<max(scores)))


def spread(v,arm,path,original):
    source = path['repair']
    seconds = [path[j] for j in range(1,int(v['seconds'])+1)]
    anchor = merit(source)
    returns = [merit(x) for x in seconds]
    p,q = min(returns),max(returns)
    def distinct(k):
        return len({r[k] for r in seconds})
    return dict(trial=v['trial'],offer=arm,group=v['group'],lane=v['lane'],
                stage='sentinel' if v['cell']=='sentinel' else 'fresh',parent=source['state'],
                version=source['version'],price=source['price'],count=source['count'],
                room=source['room'],samples=len(seconds),sources=distinct('source'),donors=distinct('donor'),
                earlier_sources=sum(r['source'] in original for r in seconds),
                improved=sum(x[0]>anchor[0] for x in returns),
                volume=sum(x[0]==anchor[0] and x>anchor for x in returns),
                worst_price=-p[0],worst_count=p[1],best_price=-q[0],best_count=q[1],
                values=len(set(returns)),prices=distinct('price'),rooms=distinct('room'),
                grammars=distinct('grammar'),payments=distinct('payment'),versions=distinct('version'),
                later_score=int(returns[0][0]<q[0]),later_any=int(returns[0]<q))


def aggregate(items,name):
    out = dict(panel=name,trials=len(items),varying=sum(r['varying'] for r in items),
               flips=sum(r['flips'] for r in items),score_flips=sum(r['both_prices'] for r in items))
    for k in ('physical','repaired','repair_gain','initial','initial_gain'):
        out[k+'_wtl'] = wtl([signs(r[k],0) for r in items])
    for k in ('wtl','score_wtl'):
        out['all_'+k] = '/'.join(str(sum(int(r[k].split('/')[i]) for r in items))
                                 for i in range(3))
    out['score_gain'] = sum(r['score_gain'] for r in items)
    return out


def outcomes(root,out,dest):
    old = read(root/T31/'live/t31-live-actions.tsv')
    earlier = {r['source'] for r in old if r['source']!='-'}
    prior = {(r['lane'],r['offer']):r for r in old if
             (r['group'],r['replicate'],r['stage'],r['arm'])==('3','3','grant2','refill')}
    matches = {(r['group'],r['lane'],r['first'],r['cell']) for r in read(out/'t32-strata.tsv')
               if r['mate']!='-'}
    votes = read(out/'t32-decisions.tsv')
    records = read(out/'t32-states.tsv')
    grouped = defaultdict(list)
    for r in records:
        grouped[r['trial']].append(r)
    actions,diagnostics,controls,sentinels = [],[],[],[]
    contexts = defaultdict(list)
    for v in votes:
        arm = make_pair(grouped[v['trial']])
        item = treatment(v,arm,category(v,matches))
        actions.append(item)
        for name,path in arm.items():
            observation = spread(v,name,path,earlier)
            diagnostics.append(observation)
            if v['cell']=='sentinel':
                history = prior[v['lane'],name]
                agreement = sum(merit(path[j])==merit(history) for j in range(1,9))
                sentinels.append(dict(lane=v['lane'],offer=name,
                                      selected=int(name==v['choice']),original_score=history['price'],
                                      original_count=history['count'],same_result=agreement,
                                      improved=observation['improved'],volume=observation['volume'],
                                      score_wtl=item['score_wtl'],wtl=item['wtl'],
                                      scores=','.join(path[j]['price'] for j in range(1,9)),
                                      counts=','.join(path[j]['count'] for j in range(1,9))))
            else:
                contexts[v['group'],v['lane']].append((path,observation))
    indexed = {r['trial']:r for r in actions}
    for v in votes:
        if v['veto']!='1' or v['cell']=='sentinel':
            continue
        x = indexed[v['trial']]
        y = indexed[v['trial'].replace('v.','c.')]
        check(y['category']=='matched' and all(x[k]==y[k] for k in
              ('group','lane','first','releases_a','releases_b')), 'control changed release counts')
        controls.append(dict(trial=x['trial'],control=y['trial'],group=x['group'],lane=x['lane'],
                             order=x['first'],a=x['releases_a'],b=x['releases_b'],
                             delta=x['neutral_delta'],control_delta=y['neutral_delta'],
                             gain=x['physical'],control_gain=y['physical'],
                             first=x['initial'],control_first=y['initial'],
                             wtl=x['wtl'],control_wtl=y['wtl'],
                             scores=x['score_wtl'],control_scores=y['score_wtl'],
                             excess_gain=x['score_gain']-y['score_gain']))
    check(len(controls)==28,'incomplete control set')
    effects = []
    for kind in ('veto','matched','unpaired','stay'):
        rows = [r for r in actions if r['category']==kind]
        effects.append(aggregate(rows,kind))
        for g in ('3','5'):
            subset = [r for r in rows if r['group']==g]
            if subset:
                effects.append(aggregate(subset,kind+'-g'+g))
    equality = []
    for (g,b),cases in contexts.items():
        stats = defaultdict(int)
        for path,r in cases:
            stats['anchors'] += 1
            for k in ('values','prices','versions','rooms','payments','grammars'):
                stats[k] += r[k]>1
            for k in ('improved','volume','later_score','later_any'):
                stats[k] += r[k]
            for a,c in combinations([path[i] for i in range(1,5)],2):
                stats['siblings'] += 1
                if merit(a)==merit(c):
                    stats['equal'] += 1
                    stats['different_grammar'] += a['grammar']!=c['grammar']
                if a['grammar']==c['grammar']:
                    stats['same_grammar'] += 1
                    stats['different_payment'] += a['payment']!=c['payment']
                    stats['different_room'] += a['room']!=c['room']
        fields = ('anchors values prices versions rooms payments grammars improved volume later_score '
                  'later_any siblings equal different_grammar same_grammar different_payment different_room')
        equality.append(dict(group=g,lane=b,**{k:stats[k] for k in fields.split()}))
    for name,rows in zip(FILES,(actions,controls,effects,diagnostics,sentinels,equality),strict=True):
        save(dest/name,rows)
