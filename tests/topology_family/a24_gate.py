"""Exploratory pressure-only and pressure-first controls on the frozen second menus."""
from argparse import ArgumentParser
from collections import defaultdict, Counter
from pathlib import Path
from a19_repack import ARCHIVES, check, masks, parse, records, table, Proof, Screen
from a20_allpairs import key
from a23_overlay import read_polynomials
from a23_signed import volume
from a24_search import prior
from a24_portfolio import ARMS, PLAN, restrict_to
from a24_volume import margins


def choose(screen,v,menu,mass):
    floor,billings = 0,[]
    for r in menu:
        batch = parse(r['absent'])
        _,reason,_,_ = screen.close(v[0],v[1]|batch,True)
        amount = int(r['removable'])
        if reason in ('cross','debit'):
            floor = max(floor,amount)
        else:
            billings.append((amount,r['arm']))
    # Only one unknown price is allowed, and only if it can improve
    # a conclusion already available by arithmetic on the incidence graph.
    trial = max(billings,default=(0,'-'))
    return mass-floor, trial[1] if trial[0]>floor else '-'


def run(root,data):
    pool,_ = prior(data)
    common = read_polynomials(root/'common.tsv')
    screen = Screen(Proof(data),47)
    menus = defaultdict(list)
    for r in records(root/'menu.tsv',PLAN.split()):
        menus[key(r)].append(r)
    decisions = []
    for k,menu in menus.items():
        check(tuple(r['arm'] for r in menu)==ARMS,'changed menu')
        v = pool[k][0]
        m = int(menu[0]['before'])
        floor,trial = choose(screen,v,menu,m)
        batch = parse(next(r['absent'] for r in menu if r['arm']=='frequency'))
        def strict(group):
            return screen.close(v[0],v[1]|group,True)[1] in ('cross','debit')
        kept = batch
        calls = 1
        if strict(batch):
            costs = margins(common[k],batch,m)
            for x in sorted(batch,key=lambda x:(-costs[x],x)):
                calls += 1
                if strict(kept-{x}):
                    kept = kept-{x}
            check(strict(kept),'invalid trimmed core')
            mass = volume(restrict_to(v,common[k],kept))
        else:
            mass = m
        decisions.append((*k,m,floor,trial,calls,len(kept),masks(kept),mass))
    table(root/'gate.tsv','box piece path before free trial screens size core trimmed',decisions)
    prices = {(key(r),r['arm']):r for r in records(root/'tests.tsv')}
    paid,rows = [],[]
    for b,p,path,m,floor,arm,n,_,_,trim in decisions:
        k = b,p,path
        result = prices.get((k,arm))
        value = int(result['after']) if result else m
        used = int(result['pivots']) if result else 0
        paid.append((int(result is not None),used,min(floor,value)))
        rows.append((*k,m,floor,arm,used,min(floor,value),n,trim))
    table(root/'d10-gate.tsv','box piece path before free trial pivots gated screens trimmed',rows)
    print('gated',len(rows),sum(x[0] for x in paid),sum(x[1] for x in paid),
          'sizes',Counter(x[7] for x in decisions),'total screens',sum(r[-2] for r in rows),
          'retained',*[sum(r[i] for r in rows)/sum(r[3] for r in rows) for i in [4,7,9]])


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args = p.parse_args()
    run(args.root,args.data)
