"""Price repeated visits to three fixed banks with a common inside pass."""
from collections import defaultdict
from itertools import product
from pathlib import Path
import sys

from b29_reply_verify import emit, key_table, rows


def hindsight(interval, setup):
    # States are available at the start of a request. Pay before using
    # a new dense snapshot, forget it without charge. The best plan
    # need not hold a snapshot at the end of the prefix.
    cold, warm = 0, setup
    for scan,rent in interval:
        cold, warm = min(cold,warm)+scan, min(cold+setup,warm)+rent
    optimum = min(cold,warm)
    assert optimum==min(sum((rent+setup*(not i or not mask[i-1])) if mask[i] else scan
                           for i,(scan,rent) in enumerate(interval))
                        for mask in product((False,True),repeat=len(interval)))
    return optimum


def measure(sequence, requests, bill, group, fee):
    setup = bill['read_down'] + bill['outside']
    common = bill['read_up'] + bill['inside']
    rent = (setup*fee)//100
    clip = paid = buys = retires = scans = always = grow = 0
    have = False
    observed = {}
    interval = []
    for i, (q,g) in enumerate(requests):
        switch = i==0 or sequence[i]!=sequence[i-1]
        assert int(q['step'])==int(g['step'])==i and q['bank']==g['bank']==sequence[i]
        assert int(g['hit'])==int(q['hit'])==int(not switch)
        ids = [r for mask,r in group.items() if mask&(1<<int(sequence[i]))]
        scan = int(q['mark_reads'])+(sum(v['visits']+v['terms'] for v in ids) if switch else 0)
        if not switch:
            assert scan==0
        else:
            assert int(q['read_down'])<=sum(v['visits'] for v in ids)
            assert int(q['products'])<=sum(v['terms'] for v in ids)
        grow += sum(int(g[k]) for k in ('probes','mark_reads','read_down','products'))
        scans += scan
        always += rent
        interval.append((scan,rent))
        if not have:
            paid+=scan
            if switch:
                observed[sequence[i]]=scan
        else:
            paid+=rent
        lower = observed.get(sequence[i],0) if switch else 0
        assert lower<=scan
        clip = min(setup,max(0,clip+lower-rent))
        decision = 'keep'
        if clip==setup and not have:
            have = True
            paid += setup
            buys += 1
            decision = 'buy'
        elif not clip and have:
            have = False
            retires += 1
            decision = 'discard'
        best = hindsight(interval,setup)
        assert best<=min(scans,setup+always,paid)
        yield [i+1,scan,lower,rent,setup,clip,decision,buys,retires,int(have),
               common+scans,common+setup+always,common+paid,common+best,common+grow]


def run(root, out, labels, check=False):
    totals, history = [], []
    for chart in labels:
        folder=root[chart]
        raw=folder/chart
        work=key_table(raw/'work.tsv','stage','method')
        strata = defaultdict(dict)
        for q in rows(folder/'reply-strata.tsv'):
            if q['chart']==chart:
                strata[q['stage']][int(q['membership'])]={k:int(q[k]) for k in ('states','visits','terms')}
        seq = defaultdict(lambda:defaultdict(list))
        for q in rows(raw/'queries.tsv'):
            seq[q['stage'],q['sequence']][q['method']].append(q)
        assert len(seq)==6
        for (stage,order),data in seq.items():
            assert len(strata[stage])==8
            for fee in (0,10,25,40):
                series=list(measure(order,zip(data['minimal'],data['growing'],strict=True),
                                    work[stage,'full'],strata[stage],fee))
                assert len(series)==len(order)==6
                key = [chart,stage,order,fee]
                history.extend([*key,*r] for r in series)
                totals.append([*key, sum(r[6]=='buy' for r in series),sum(r[6]=='discard' for r in series),
                               int(series[-1][6]=='buy'),*(sum(r[12]<r[i] for r in series) for i in (10,11,13,14)),
                               *series[-1][10:]])
    key = 'chart stage order fee_percent '
    bills = 'scan dense credit offline growing_no_rent'
    emit(out/'cache-prefix.tsv',(key+'prefix direct lower rent setup balance action buys discards warm '+bills).split(),
         history,check)
    emit(out/'cache.tsv',(key+'bought discarded unused wins_scan wins_dense wins_offline wins_growing '+bills).split(),
         totals,check)


if __name__=='__main__':
    if not __debug__:
        sys.exit('assertions required')
    root,other,dest=map(Path,sys.argv[1:4])
    run({'B35':root,'B36':other},dest,('B35','B36'),'--check' in sys.argv)
