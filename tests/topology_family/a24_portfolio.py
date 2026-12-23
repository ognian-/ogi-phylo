"""Price independently locked orders on the survivors of the first proof."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from a19_repack import ARCHIVES, check, masks, parse, pin, records, table
from a19_repack_branch import Queue
from a20_allpairs import key
from a22_signed import pack, product
from a23_priority import load
from a23_overlay import FILTER, term_rows, read_polynomials
from a23_signed import prefix, volume
from a24_search import PREV, PANEL, prior, rank, clipped, engine, finish, prune
from a24_volume import margins

ARMS = ('conditional','initial','frequency','shuffle')
PLAN = 'box piece path arm before candidates held terms hits removable score preferred absent'
PRICES = 'box piece path arm preferred strict pivots before after'
TARGET = Path(__file__).resolve().parents[2]/'publication/A24-B24'


def history(data):
    pool = Counter()
    for line in (TARGET/'d10-transfer.sha256').read_text().splitlines():
        digest, name = line.split()
        path = data/PREV/'proof'/name
        pin(path,digest)
        last = {}
        for r in records(path):
            if r['question'] != 'first' and r['strict'] == '1':
                last[key(r)] = r['absent']
        for k, members in last.items():
            pool[k[0],parse(members)] += 1
    return pool


def recipes(original, available, costs, pool, k):
    chosen = Counter()
    for (box, mask), n in pool.items():
        if mask <= available:
            chosen[mask] += n*(5 if box == k[0] else 1)
    popularity = Counter()
    for mask,n in chosen.items():
        for x in mask:
            popularity[x] += n
    priority = sorted(available,key=lambda x:(costs[x],x))
    arm = dict(conditional=priority, initial=[x for x in original if x in available],
               frequency=sorted(priority,key=lambda x:-popularity[x]),
               shuffle=sorted(priority,key=lambda x:sha256(f'A24/{k}/{x}'.encode()).digest()))
    for name in ARMS:
        batch = frozenset(arm[name][:(len(available)+1)//2])
        hits = sum(n for mask,n in chosen.items() if mask <= batch)
        yield name,batch,hits


def plan(root,data):
    priors = history(data)
    pool, filters = prior(data)
    traces = defaultdict(list)
    for r in records(root/'trials-initial.tsv'):
        traces[key(r)].append(r)
    totals = Counter()
    for v,origin,_,_,m in load(root,'initial').values():
        totals[origin] += m
    plans, terms = [], []
    for r,k in zip(records(root/'initial-order.tsv'),rank(pool)[:PANEL],strict=True):
        check(key(r)==k,'unexpected parent')
        v,_,_,label,_ = pool[k]
        seq = [int(x,16) for x in r['order'].split(',')] if r['order']!='-' else []
        active = parse(r['active'])
        a = pack(prefix(v,seq,traces[k]))
        current = prune(product(clipped(v,filters,label),a))
        m = volume(current)
        check(m == totals[k],'prefix lost a portion')
        if not m:
            continue
        terms.extend(term_rows(k,current))
        available = set(seq)-active
        costs = margins(current,available,m)
        choices = []
        for arm,batch,hits in recipes(seq,available,costs,priors,k):
            # This is known before asking whether the complement is impossible.
            loss = volume(product(current,{(v[0],v[1]|batch):1}))
            check(0 <= loss <= m,'wrong removable mass')
            choices.append((arm,hits,loss,(1+hits)*loss,masks(batch)))
        selected = max(choices,key=lambda r:r[3])[0]
        for arm,hits,loss,score,no in choices:
            plans.append((*k,arm,m,len(available),len(active),len(current),hits,loss,score,int(arm==selected),no))
        if len(plans)%48 == 0:
            print('planned',len(plans)//4,'terms',len(terms),flush=True)
    table(root/'menu.tsv',PLAN,plans)
    table(root/'common.tsv',FILTER,terms)


def test(root,data,fit):
    pool,_ = prior(data)
    bank, solver = engine(data,fit)
    q = Queue(bank,root,solver,'second')
    out = []
    for j,r in enumerate(records(root/'menu.tsv',PLAN.split()),1):
        k = key(r)
        start = q.pivots
        strict,_ = q.trial(k,pool[k][0][:2],r['arm'],set(),parse(r['absent']))
        before = int(r['before'])
        out.append((*k,r['arm'],r['preferred'],int(strict),q.pivots-start,before,
                    before-strict*int(r['removable'])))
        if j%48==0:
            print('trials',j,q.calls,q.pivots,flush=True)
    finish(q)
    if not fit:
        table(root/'tests.tsv',PRICES,out)


def restrict_to(v, terms, batch):
    if not batch:
        return {}
    return prune(product(terms,{v[:2]:1, (v[0],v[1]|batch):-1}))


def evaluate(root,data):
    pool,_ = prior(data)
    results, issued = defaultdict(dict), {}
    for z,r in zip(records(root/'tests.tsv',PRICES.split()),records(root/'menu.tsv',PLAN.split()),strict=True):
        k = key(r)
        check(key(z)==k and z['arm']==r['arm'] and z['before']==r['before'],'misaligned controls')
        results[k][r['arm']] = z
        issued[k,r['arm']] = parse(r['absent'])
    terms = read_polynomials(root/'common.tsv')
    check(results.keys()==terms.keys(),'missing control')
    stats, filters, rows = defaultdict(list), [], []
    for k,menu in results.items():
        check(tuple(menu)==ARMS,'missing order')
        preferred, = [a for a in menu if int(menu[a]['preferred'])]
        best = min(menu,key=lambda a:int(menu[a]['after']))
        v = pool[k][0]
        current = terms[k]
        before = mass = volume(current)
        for arm,r in menu.items():
            after = int(r['after'])
            check(before==int(r['before']) and 0<=after<=before,'bad order count')
            entry = (1,int(r['strict']),int(r['pivots']),int(after<before),before,after)
            stats[arm].append(entry)
            if arm==preferred:
                stats['predicted'].append(entry)
            if arm==best:
                stats['oracle'].append(entry)
            if int(r['strict']) and after < before and mass:
                trial = restrict_to(v,current,issued[k,arm])
                price = volume(trial)
                check(price<=min(mass,after),'invalid pooled gain')
                if (price,len(trial)) < (mass,len(current)):
                    mass,current = price,trial
        stats['pooled'].append((len(menu),sum(int(r['strict']) for r in menu.values()),
                                sum(int(r['pivots']) for r in menu.values()),int(mass<before),before,mass))
        filters.extend(term_rows(k,current))
        rows.append((*k,preferred,best,before,*(menu[a]['after'] for a in ARMS),
                     menu[preferred]['after'],menu[best]['after'],mass,len(current)))
    table(root/'second.tsv',FILTER,filters)
    table(root/'d10-policy.tsv','policy roots queries strict pivots reduced before after',
          ((a,len(vec),*map(sum,zip(*vec))) for a,vec in stats.items()))
    table(root/'d10-by-root.tsv','box piece path chosen best before '+' '.join(ARMS)+' predicted oracle pooled terms',rows)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('stage', choices=['plan','fit','test','evaluate'])
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args = p.parse_args()
    if args.stage in ('test','fit'):
        test(args.root,args.data,args.stage=='fit')
    else:
        (plan if args.stage=='plan' else evaluate)(args.root,args.data)
