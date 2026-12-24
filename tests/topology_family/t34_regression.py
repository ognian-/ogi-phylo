"""Reapply the frozen rule to T33 fresh-2-0-1 and repeat the two realized purchases."""
from collections import Counter
from itertools import product

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import bill,paths
from t33_effects import vote
from t33_slack import select
from t34_bills import deploy,closed,NO_CAP
from t34_founders import T33
from t34_grants import EXAMPLE
from t34_rule import LIMITS,METHODS,TOLERANCES

FILES = ('t34-regression.tsv','t34-rematches.tsv')


def old_case(root):
    folder = root/T33
    v, = [z for z in read(folder/'live/t33-screens.tsv') if z['trial']==EXAMPLE]
    raw = [z for z in read(folder/'analysis/t33-readings.tsv') if z['trial']==EXAMPLE]
    measured = [{k:int(z[k]) for k in ('ordinal','neutral','optional','optional_fee')} for z in raw]
    for k,d in TOLERANCES.items():
        v[k],v[k+'_fee'],_ = select(measured,'optional',d)
    branch = paths(folder/'live')[EXAMPLE]
    check(v['tolerance']==2 and v['screen']=='1','lost T33 decision')
    for phase,pairs in [('grant2',[(629,73728,2),(630,110592,4)]),
                        ('purchase',[(629,147456,0),(630,442368,0)])]:
        check([tuple(int(branch[phase,i][k]) for k in ('price','count','room'))
               for i in (2,3)]==pairs,'lost purchased alternatives')
    return v,branch


def replay(root,out,dest):
    v,branch = old_case(root)
    base = []
    stats = Counter()
    rates = {m:closed(v,branch,m)[1] for m in METHODS}
    for cap,method in product(LIMITS,METHODS):
        limit = LIMITS[cap] or (NO_CAP if cap=='unlimited' else rates[cap])
        r = deploy(v,branch,method,cap,limit,stats,[])
        base.append(r)
    earlier = {z['method']:z for z in read(root/T33/'analysis/t33-primary.tsv')
               if z['trial']==EXAMPLE}
    actual = {z['method']:z for z in base if z['cap']=='primary'}
    for k in earlier.keys()&actual.keys():
        check(earlier[k]['winner']==actual[k]['winner'] and bill(earlier[k])==bill(actual[k]),
              'changed historical baseline')
    check((actual['duo']['price'],actual['duo']['count'],actual['duo']['promoted'])==(629,294912,3)
          and actual['four']['count']==147456,'missed recorded alternative')
    # Fixed panels are conditional repeats of the same pair. Only choose
    # among descendants for which we actually bought fresh third draws.
    inputs = {(z['trial'],int(z['ordinal'])):z for z in read(out/'live/regression.tsv')}
    runs = []
    for j in range(32):
        trial = f'regression-{j}'
        pair = dict(branch)
        for i in (2,3):
            pair['grant3',i] = inputs[trial,i]
        a,b = pair['grant3',2],pair['grant3',3]
        for m in ('tolerance','four','reserve','duo','any','pair','swap'):
            # Keep the original first and second receipts. The only new
            # actions are the conditional continuations of their purchases.
            r = deploy(v,pair,m,'primary',LIMITS['primary'],stats,[])
            check(r['best']==2 and r['alt'] in (0,3),'unregistered paired continuation')
            check(r['winner'] in {a['state'],b['state'],pair['grant2',2]['state'],
                                 pair['purchase',2]['state']},'unrelated historical successor')
            runs.append(dict(draw=j,method=m,champion=a['state'],candidate=b['state'],
                         base_price=a['price'],base_count=a['count'],alt_price=b['price'],
                         alt_count=b['count'],recovered=int(int(b['price'])<=629),
                         challenger=vote(b,a),realized=vote(r,a),**{k:r[k] for k in (
                         'attempts','phase','complete','promoted','winner','version','price','count',
                         'room','payment','tbr','profile','grammar_work','extra_tbr','extra_profile',
                         'extra_grammar')}))
    for f,data in zip(FILES,(base,runs),strict=True):
        save(dest/f,data)
    print('T34 regression',len(base),'historical budgets',len(runs),'conditional tests',flush=True)
