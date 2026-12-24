"""Reassemble A28 prices independently and account for all capped attempts."""
from argparse import ArgumentParser
from collections import Counter
from decimal import Decimal
from pathlib import Path
from a19_repack import check
from a28_reprice import ADDR, BANKS, Results, panel, read
from a28_pair import ARMS, LIMITS, STAGES, TRIAL, TIMES, MOMENT
from a28_tail import Budget

PASSES = ('double','equal','cover','joint')
STAGE = 'panel stage parents improved zeros remaining'
COST = 'panel arm attempts ok work space missing products slots peak worker_kib cpu_ns wall_ns'
MATCH = 'panel ceiling arm eligible attempts completed products slots cpu_ns gains reduction_pct remaining'
SCREEN = ('panel zero block_implies soft_implies eligible joint_ok '
          'joint_beats_cover cover_beats_joint joint_only cover_only '
          'events raised conditional')
PANEL = (('first',0,73),('rest',73,2092),('all',0,2092))


def rows(root,name,header,count):
    records = read(root/f'd10-price-{name}.tsv')
    check(len(records)==count and all(list(r)==header.split() for r in records),'bad '+name)
    return records


def assemble(root,data):
    incoming = panel(data)
    n = len(incoming)
    limits = rows(root,'limits',LIMITS,n)
    trials = rows(root,'trials',TRIAL,n*len(ARMS))
    times = rows(root,'times',TIMES,n*len(ARMS))
    moments = rows(root,'moments',MOMENT,n*2)
    budget = Budget()
    addresses = []
    for z,((k,m),limit) in enumerate(zip(incoming,limits,strict=True)):
        adr = tuple(map(str,(z+1,int(limit['rank']),*k)))
        check(tuple(limit[f] for f in ADDR.split())==adr,'limit address')
        readings = {}
        for j,arm in enumerate(ARMS):
            idx = z*len(ARMS)+j
            trial,time = trials[idx],times[idx]
            check(all(tuple(r[f] for f in (ADDR+' arm').split())==(*adr,arm)
                      for r in (trial,time)),'wrong measurement')
            check(0<=int(trial['products'])<=budget.products and
                  0<=int(trial['peak'])<=int(trial['slots'])<=budget.slots,
                  'work or space overrun')
            check(all(int(time[f])>=0 for f in ('worker_kib','cpu_ns','wall_ns')),'bad clock')
            if trial['status']=='ok':
                check(int(trial['tail'])>=0,'negative count')
            elif arm=='cover' and trial['tail']!='-':
                check(trial['tail']==readings['equal']['tail'],'invented cover fallback')
            else:
                check(trial['tail']=='-','uncertified price')
            readings[arm] = trial|time
        def apply(value,arm):
            x = readings[arm]['tail']
            return value if x=='-' else min(value,int(x))
        current = [m]
        for j,bank in enumerate(BANKS):
            r = moments[2*z+j]
            check(tuple(r[f] for f in (ADDR+' bank').split())==(*adr,bank),'wrong moment')
            current.append(apply(min(current[-1],int(r['bound'])),bank))
        scalar = apply(current[-1],'double')
        eq = apply(scalar,'equal')
        strip = apply(eq,'cover')
        joint = apply(scalar,'joint')
        current.extend([scalar,eq,strip,joint,min(strip,joint)])
        check(current==[int(limit[f]) for f in STAGES.split()],'incorrect parent cap')
        addresses.append((dict(zip(STAGES.split(),current,strict=True)),readings))
    return addresses


def summary(addresses):
    totals,costs,match = [],[],[]
    for name,start,end in PANEL:
        sites = addresses[start:end]
        for stage in STAGES.split():
            totals.append((name,stage,len(sites),sum(r[stage]<r['incoming'] for r,_ in sites),
                           sum(not r[stage] for r,_ in sites),sum(r[stage] for r,_ in sites)))
        for arm in ARMS:
            tested = [r[arm] for _,r in sites if int(r[arm]['cpu_ns'])>0]
            statuses = Counter(x['status'] for x in tested)
            fields = ('ok','work','space','missing')
            check(set(statuses)<=set(fields),'unknown attempt status')
            costs.append((name,arm,len(tested),*(statuses[f] for f in fields),
                          *(sum(int(x[f]) for x in tested) for f in ('products','slots')),
                          *(max((int(x[f]) for x in tested),default=0) for f in ('peak','worker_kib')),
                          *(sum(int(x[f]) for x in tested) for f in ('cpu_ns','wall_ns'))))
        eligible = [(r['soft'],t) for r,t in sites if int(t['joint']['cpu_ns'])>0]
        resources = ('products','slots','cpu_ns')
        caps = {f:min(sum(int(t[a][f]) for _,t in eligible) for a in PASSES) for f in resources}
        base = sum(r for r,_ in eligible)
        for label,check_fields in (('per-parent',()),('products',resources[:1]),
                                   ('space',resources[1:2]),('time',resources[2:]),('matched',resources)):
            for a in PASSES:
                selected = complete = gains = reduction = 0
                paid = Counter()
                for r,t in eligible:
                    trial = t[a]
                    spend = {f:int(trial[f]) for f in resources}
                    if any(paid[f]+spend[f]>caps[f] for f in check_fields):
                        break
                    paid.update(spend)
                    selected += 1
                    complete += int(trial['status']=='ok')
                    if trial['tail']!='-':
                        delta = max(0,r-int(trial['tail']))
                        gains += int(delta>0)
                        reduction += delta
                pct = format(Decimal(reduction)*100/max(1,base),'.8f')
                match.append((name,label,a,len(eligible),selected,complete,
                              *(paid[f] for f in resources),gains,pct,base-reduction))
    return totals,costs,match


def screening(root,addresses):
    from a28_reprice import PRICES
    receipts = read(root/'d10-prices.tsv')
    check(len(receipts)==2*len(addresses) and all(list(r)==PRICES.split() for r in receipts),
          'wrong event counts')
    out = []
    for label,start,end in PANEL:
        sites = addresses[start:end]
        reasons = Counter(t['joint']['status'] for _,t in sites)
        zeros,left,right = (reasons[k] for k in ('zero','block-implies','soft-implies'))
        active = len(sites)-zeros-left-right
        check(active==sum(int(t['joint']['cpu_ns'])>0 for _,t in sites),'attempt count')
        counts = [sum(test(r) for r,t in sites) for test in (
            lambda r:r['joint']<r['cover'],lambda r:r['cover']<r['joint'],
            lambda r:r['joint']<r['single']==r['cover'],
            lambda r:r['cover']<r['single']==r['joint'])]
        banks = receipts[2*start+1:2*end:2]
        check(all(r['bank']=='soft' for r in banks),'wrong event bank')
        rows = [sum(int(r[field]) for r in banks) for field in ('events','raised','triggers')]
        out.append((label,zeros,left,right,active,reasons['ok'],*counts,*rows))
    return out


def run(root,data,replay):
    addresses = assemble(root,data)
    result = (*summary(addresses),screening(root,addresses))
    for (name,fields),out in zip((('stages',STAGE),('cost',COST),('match',MATCH),('screen',SCREEN)),result,strict=True):
        table = Results(root/f'd10-price-{name}.tsv',fields,replay)
        for row in out:
            table.add(row)
        table.finish()
    print('A28 price checks',len(addresses),'positive',sum(r['best']>0 for r,t in addresses),
          'remaining',format(Decimal(sum(r['best'] for r,t in addresses)),'.10e'))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--check',action='store_true')
    a = p.parse_args()
    run(a.out,a.data,a.check)
