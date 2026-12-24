"""Preregistered T34 eligibility, independent sample ranks and prospective charges."""
from random import Random

from a15_founder import check
from t19_replan import literal_tree
from t28_live_open import words
from t33_rule import name,decide,priority

START = 58101
FRESH = [('fresh' if g<8 else 'reserve',g,l) for g in range(10) for l in (0,1)]
REPEATS = [('repeat',g,l) for g,l in ((0,1),(2,0),(4,0),(5,1),(6,0),(6,1))]
SCOPES = FRESH+REPEATS
SCREENS = ('release','neutral','screen','optional','tolerance','wide')
TOLERANCES = dict(optional=0,tolerance=1,wide=2)
RETRIES = dict(first=1,two=2,three=3,four=4)
SEEDS = ('duo','any','pair','swap')
RESERVE = ('reserve',*SEEDS)
METHODS = (*SCREENS,*RETRIES,*RESERVE)
ENVELOPE = (1100000,580000,5000000)
LIMITS = dict(primary=(6000000,4000000,64000000),previous=(4000000,3000000,64000000),
              mid=(3000000,2500000,32000000),half=(3000000,2000000,32000000),
              tight=(2000000,1500000,16000000),
              unlimited=None,first=None,screen=None,tolerance=None,four=None,duo=None)


def plan(scope,pair):
    check(len(pair) in (1,2),'wrong offer count')
    flip = Random('T34/order/'+name(scope)).randrange(2)
    for i in range(4):
        index = (i%2 ^ i//2 ^ flip) if len(pair)==2 else 0
        yield name(scope)+'-'+str(i),index,pair[index]


def rank(trial,stage,n,ordinal=0):
    return Random(f'T34/{trial}/{stage}/{ordinal}').randrange(n)


def prediction(e,menu,held,optional,draws):
    old = decide(e,menu,held,draws)
    z = [int(x) for x in old['relative'].split(',')]
    price = 3*words(e)*len(optional)
    own = [len(literal_tree(t)&optional) for t,_,_ in draws]
    out = dict(old,optional_test=price,variable=int(min(z)!=max(z)),
               overlap=','.join(map(str,own)))
    for k,d in TOLERANCES.items():
        eligible = [i for i in range(4) if z[i]>=max(z)-d]
        cost = 8 if d else 0
        if len(eligible)>1:
            cost += len(eligible)*price+(len(eligible)-1)*(2 if d else 1)
        out[k] = 1+max(eligible,key=lambda j:(own[j],z[j]))
        out[k+'_fee'] = cost
        out[k+'_mask'] = sum(1<<i for i in eligible)
    return out


def fee(v,m):
    if m not in SCREENS:
        return 0
    base = int(v['draws'])+3
    if m=='release':
        return base+4*int(v['test'])
    if m=='screen':
        extra = int(v['tie'])
    elif m=='neutral':
        extra = 0
    else:
        extra = int(v[m+'_fee'])
    return base+int(v['scan'])+extra


def order(v,m):
    return [int(v[m])] if m in SCREENS else list(range(1,1+RETRIES.get(m,4)))


def reserve(m,i):
    a = (2 if m=='pair' else 1) if m in RESERVE and i>1 else 0
    return tuple(a*b for b in ENVELOPE)


def comparison(m,i):
    # T33 pays one extra room comparison per extra retry. A second
    # seed requires four scalar tests per extra candidate (price gap,
    # room gate and the two ranking keys). Charge one final comparison
    # with the incumbent when funding the alternative bundle.
    return (1+4*int(m in SEEDS)) if i>1 else 0


def choices(branch,paid,m):
    check(bool(paid),'empty prefix')
    get = lambda i:branch['grant2',i]
    champion = max(paid,key=lambda i:priority(get(i),'four'))
    def eligible(i):
        a,b = get(i),get(champion)
        return int(a['price'])==1+int(b['price']) and (
            m=='any' or int(a['room'])>int(b['room']))
    candidates = [i for i in paid if eligible(i)] if m in SEEDS else []
    alt = max(candidates,key=lambda i:(int(get(i)['room']),int(get(i)['count'])),default=0)
    return champion,alt


def regression(j,n):
    return Random(f'T34/regression/{j}/third').randrange(n)
