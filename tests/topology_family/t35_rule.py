"""Frozen T35 samples, selection fees, ordered attempts and complete-set decisions."""
from random import Random

from a15_founder import check
from t33_rule import name,priority
from t34_rule import prediction as old,fee as base_fee,ENVELOPE

START = 59101
SCOPES = [('fresh' if g<8 else 'reserve',g,l) for g in range(10) for l in (0,1)]
ARCHIVE = ('0669e4005cb3f999d4b78293e7e55c395da82b6afa4192bd605d061416997476',
           '687a247a38fe0de68493c394cbf63b21faa8f0caec916489e50a3b261ece7d23',
           '72dcbbe2b485465d6e91979f9e9979f42224a5fc7ac783883710a3a22071766a',
           '7ecc0f970fff1840acb5c48c756645a5d564d3d56bf73f1e294091c016cb1296')
EXAMPLES = ('fresh-1-1-0','fresh-4-0-1')
RETRIES = dict(first=1,two=2,three=3,four=4)
SCREENS = ('screen','release','tolerance','wide')
EXTRA = ('retry','strict','protected','always')
ORDINARY = (*RETRIES,*SCREENS,*EXTRA)
STRATEGIES = ('blind','single','full','whole')
EXTENDED = tuple(t+'-'+k for t in ('early','late') for k in STRATEGIES)
METHODS = (*ORDINARY,*EXTENDED)
LIMITS = dict(primary=(6000000,4000000,64000000),previous=(4000000,3000000,64000000),
              mid=(3000000,2500000,32000000),half=(3000000,2000000,32000000),
              tight=(2000000,1500000,16000000),unlimited=None,first=None,
              tolerance=None,retry=None,four=None,**{'early-full':None,'late-full':None})


def plan(scope,pair):
    check(len(pair) in (1,2),'wrong offer count')
    flip = Random('T35/order/'+name(scope)).randrange(2)
    for i in range(4):
        index = (i%2 ^ i//2 ^ flip) if len(pair)==2 else 0
        yield name(scope)+'-'+str(i),index,pair[index]


def rank(trial,stage,n,ordinal=0):
    return Random(f'T35/{trial}/{stage}/{ordinal}').randrange(n)


def prediction(e,menu,held,optional,draws):
    v = old(e,menu,held,optional,draws)
    a,b = v['tolerance'],v['wide']
    hits = list(map(int,v['overlap'].split(',')))
    delta = hits[b-1]-hits[a-1]
    d = list(map(int,v['relative'].split(',')))
    check(a==b or (max(d)-d[b-1]==2 and delta>0),'wrong retry')
    # Share the four peak-minus-count differences and the release scans.
    # A threshold comparison per candidate, ranking among narrower ties
    # and one ordinal equality test complete the two decisions.
    shared = v['wide_fee']+4+2*(v['tolerance_mask'].bit_count()-1)+1
    return dict(v,changed=int(a!=b),extra_release=delta,retry_fee=shared)


def ordinary(v,m):
    if m in RETRIES:
        return list(range(1,1+RETRIES[m])),0
    if m in SCREENS:
        return [int(v[m])],base_fee(v,m)
    a,b = int(v['tolerance']),int(v['wide'])
    if m=='always':
        return [a,a%4+1],base_fee(v,'tolerance')+1
    check(m in EXTRA,'unknown policy')
    bill = sum(int(v[k]) for k in ('draws','scan','retry_fee'))+3+int(m=='strict')
    again = a!=b and (m!='strict' or int(v['extra_release'])>=2)
    return [a,b] if again else [a],bill


def shuffle(trial):
    items = list(ARCHIVE)
    Random('T35/archive/'+trial).shuffle(items)
    return items


def ordered(items,strategy):
    if strategy=='blind':
        return items[:1]
    if strategy=='whole':
        return items
    check(strategy in ('single','full'),'bad forecast')
    def key(r):
        return int(r[strategy+'_price']),-int(r[strategy+'_count'])
    return [min(items,key=key)]


def repeated(tag,j,n):
    return Random(f'T35/repeat/{tag}/{j}').randrange(n)
