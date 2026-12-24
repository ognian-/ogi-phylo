"""A33 parent and child handoff, with older branch and signed group receipts."""
from functools import lru_cache
from pathlib import Path
from types import SimpleNamespace
from collections import Counter

from a19_repack import check, pin, records
from a28_reprice import key
from a29_groups import GROUP
from a30_data import BASE as A29
from a31_audit import reconcile
from a31_frontier import SEED
from a32_join import A31
from a33_data import SIX, incoming as older, transferred as paid
from u29_exchange import A28
from u30_frontier import RESULT

A33 = 'larch3-A33-B33.E0k2xWC6/proof'
MAIN = (1466,586,1546,1440,936)
EXTRA = (1327,372,2106,497,828)
RETURN = (952,1527)
PANEL = MAIN+EXTRA+RETURN
RESERVE = (436,1273,461,519,1138,1084,26,30,344,1083,1324,813,1717,1284,
           1518,1963,743,1767,736,297,776,333)
SOURCE = {952:'main',1527:'next'}
FIVE = tuple((i,1) for i in (171,426,468,489,600)),5
OLDER = (586,1546,2106)
PINS = {
    A28+'/cuts/display/prices.tsv':'c68e1fb7074e13e7f7f06233645d852983c90639d75f08083a12443298deddbf',
    A28+'/cuts/display/d10-cuts-display.tsv':'f108bacb2662989f395cee22fa58675182b98bf847198968f042052018341ca1',
    A29+'/d10-groups.tsv':'fe745b4ae380120a77d01325045a4a6825bc5626bf9c05d6aa182710dce6e29c',
    A29+'/extension/d10-groups.tsv':'19fb5ce84c93091efa187d3bfe7c11db43b96c5a86c36e6180fbbd01472afdcc',
    A29+'/group-prices.tsv':'4989e5a584fd04a998ee4f797634a37209677eb8dffb24666f8ba92e4f4d5ea0',
    A29+'/extension/group-prices.tsv':'e58cd84fc30ff5ac86f34c77448e7afccb68d626694ef0d78375091a8a89ede5',
    A29+'/groups.tsv':'0d21671d76bf16e91fbb81ec5ec23f8eabd3d09539f6f6cbadc17e2e6bd6b63b',
    A29+'/extension/groups.tsv':'f2e6474063aed6f239f8dbe5a7fd28d869fe32fe85f341bc010b698ebdbd1da2',
}


@lru_cache(maxsize=1)
def incoming(data):
    src = data/A33
    manifest = Path(__file__).resolve().parents[2]/'publication/A33-B33/d10-proof.sha256'
    pin(manifest,'c28a19a41ea5c8dccab10959c18fc737eaeca9702045b3638b340dfd2103317b')
    for line in manifest.read_text().splitlines():
        digest,name = line.split()
        pin(src/name,digest)
    for name,digest in PINS.items():
        pin(data/name,digest)
    old,children = older(data)
    limits = list(records(src/'limits.tsv'))
    domains = list(records(src/'domains.tsv'))
    order = sorted(limits,key=lambda r:(-int(r['effective']),key(r)))
    live = {r['rank'] for r in limits if int(r['effective'])}
    check((len(limits),len(live),len(domains))==(2092,1440,1767)
          and tuple(int(r['rank']) for r in order[:32])==MAIN+EXTRA+RESERVE,'wrong A33 priorities')
    for row,prev in zip(limits,old,strict=True):
        check((row['rank'],key(row),row['incoming'])==(prev['rank'],key(prev),prev['effective'])
              and 0<=int(row['effective'])<=int(row['incoming']),'foreign A33 parent')
    for row,prior in zip(domains,(r for r in children if r['rank'] in live),strict=True):
        check(all(prior[k]==row[k] for k in ('rank','box','piece','parent','path','arithmetic')),
              'replaced A33 child')
    return limits,domains


@lru_cache(maxsize=1)
def display_seed(data):
    incoming(data)
    src = data/A28/'cuts/display'
    row, = (r for r in records(src/'d10-cuts-display.tsv') if r['rank']=='586')
    check((row['extra'],row['weak'],row['pending'])==('0','0','8'),'unexpected A28 stop')
    prices = [dict(wave='0',arm='seed',**r) for r in records(src/'prices.tsv') if r['rank']=='586']
    n,splits = int(row['nodes']),int(row['splits'])
    closed = n-splits
    last = (586,*key(row),0,'seed',0,0,0,0,n,row['pivots'],splits,closed,closed,8,8,0,0)
    z = dict(zip(RESULT.split(),map(str,last),strict=True))
    todo = ['0']
    reconcile(z,prices,todo,None)
    check(n==255 and len(todo)==8 and tuple(prices[0])==tuple(SEED.split()),'missing A28 cover')
    return SimpleNamespace(bank=[],pending=todo,last=z,stats=Counter(spent=n)),prices


@lru_cache(maxsize=1)
def saved(data):
    from a33_audit import all_visits
    states = all_visits(data/A33,data)
    result = {n:states[n] for n in SOURCE}
    result[586] = display_seed(data)[0]
    return result


@lru_cache(maxsize=1)
def transferred(data):
    incoming(data)
    prior = paid(data)
    return {n:[*prior[n],('five',FIVE)] for n in PANEL+RESERVE}


def signed_groups(data):
    for sub in ('','extension'):
        src = data/A29/sub
        for g,v in zip(records(src/'groups.tsv',GROUP.split()),records(src/'d10-groups.tsv'),strict=True):
            check(all(g[k]==v[k] for k in ('rank','path','group','mass')),'wrong A29 licence')
            if int(g['rank']) in OLDER:
                yield (int(g['rank']),g['path'],int(g['group'])),(g,int(v['final']))
