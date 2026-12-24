"""Reconcile each exact cover, paid comparison, signed row cap and branch cut."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from types import SimpleNamespace

from a19_repack import check, records
from a28_reprice import Results, key
from a29_report import LIMITS, STAGE, PRIORITY, DOMAINS, fmt, percent
from a30_data import ADDR
from a30_read import aligned
from a31_audit import reconcile
from a31_report import PRESSURE, pressure
from a32_audit import all_visits, INTEGER, source, row
from a32_boxes import ledger
from a32_frontier import BANK, RANKS, SEED
from a32_join import MAIN, EXTRA, incoming
from a32_meter import BILL,ALL
from a32_live import endpoint,CHARGES
from a32_queue import run as queue, ARMS, ACTIONS
from a32_trace import TRACE, replay as history

TARGETS = ('rank box piece path incoming integer extension resumed queue boxes cut final')
ARMSCORE = 'arm rank decisions fits previous raw moment'
MEMBERS = ADDR+' previous delayed_raw delayed_moment online_raw online_moment union_raw union_moment'
WORK = ('arm decisions fits shared fit_ns tail_ns moment_ns products scans slots refused paid_rows '
        'previous raw moment')
BOXWORK = 'boxes pivots fit_ns cells bounds bound_ns'
PANEL = MAIN+EXTRA


def update(old,groups):
    return {n:min(v,sum(z for a,z in groups.items() if a[0]==n)) if n in MAIN else v
            for n,v in old.items()}


def projected(root,first,last):
    for cohort,ranks in RANKS.items():
        src = root/cohort/'credit.tsv'
        logs = iter(records(src,BILL.split()))
        for n in ranks:
            state = (last if cohort=='carry' else first)[n]
            for label in ALL:
                q = next(logs)
                aligned(q,'rank box piece path source',(n,*key(state.last),label))
                num = int(q['installed'])
                paid = int(q['priced'])
                closures = int(q['closed'])
                if label!='projected':
                    check(num==state.stats[label],'incorrect row bank')
                check(0<=int(q['dropped'])<=int(q['weakened'])<=closures<=paid<=state.stats['spent']
                      and closures<=state.stats['closed'] and paid<=int(q['weighted'])<=paid*num,
                      'incorrect dependency counts')
                yield (cohort,*q.values())
        check(next(logs,None) is None,'unread payment')


def measured(study,root,old):
    calls = Counter((r['arm'],int(r['rank'])) for r in records(root/'actions.tsv',ACTIONS.split()))
    joint = set.intersection(*(study.used[arm] for arm in ARMS))
    previous = sum(old[n] for n in MAIN)
    for arm in (*ARMS,'joint'):
        members = study.used[arm]
        costs = [sum(z) for z in zip(*(study.tickets.charges[k] for k in members),strict=True)]
        raw,complete = (study.raw,study.joined) if arm=='joint' else study.arms[arm]
        direct = update(old,raw)
        final = update(old,complete)
        spent = 0
        for n in MAIN:
            count = calls[arm,n] if arm!='joint' else '-'
            if arm!='joint':
                spent += count
            yield False,(arm,n,count,sum(k[0]==n for k in members),old[n],direct[n],final[n])
        yield True,(arm,spent if arm!='joint' else '-',len(members),len(joint),*costs,previous,
                    sum(direct[n] for n in MAIN),sum(final[n] for n in MAIN))


def damage(root,data,states):
    def reject(task):
        try:
            task()
        except AssertionError:
            return 1
        raise AssertionError('accepted damaged receipt')

    before = source(root,data)[1][374]
    first = next(records(root/'main/visits.tsv'))
    trail = list(records(root/'main/prices.tsv',SEED.split()))[:int(first['spent'])]
    tested = 0
    for field in ('carried','recheck','open','closed','pending','pivots','splits','total_closed','spent'):
        change = dict(first,**{field:str(int(first[field])+1)})
        tested += reject(lambda:reconcile(change,trail,before.pending.copy(),before.last))
    for label in ('path','branch','rank'):
        change = [dict(trail[0],**{label:'wrong'}),*trail[1:]]
        tested += reject(lambda:reconcile(first,change,before.pending.copy(),before.last))
    tested += reject(lambda:reconcile(first,trail[:-1],before.pending.copy(),before.last))
    return tested


def run(root,data,checking):
    caps,children = incoming(data)
    old = {int(r['rank']):int(r['effective']) for r in caps}
    keys = {int(r['rank']):key(r) for r in caps}
    study = queue(root,data,'ledger')
    first,carry = all_visits(root,data)
    current = {**first,**carry}
    boxes,bill = ledger(root,current,study,old,keys)
    end,charge = endpoint(root,data,current,study,boxes,'ledger')
    tested = damage(root,data,current)

    def write(name,columns,lines):
        out = Results(root/(name+'.tsv'),columns,checking)
        for t in lines:
            check(len(columns.split())==len(t),'wrong '+name+' columns')
            out.add(t)
        out.finish()

    write('d10-live-work',CHARGES,[charge])
    write('d10-box-work',BOXWORK,[tuple(bill[k] for k in BOXWORK.split())])
    write('d10-integer',INTEGER,[s.summary for s in (*first.values(),*carry.values())])
    write('d10-payments','cohort '+BILL,projected(root,first,carry))
    fresh = defaultdict(list)
    for label in RANKS:
        for r in records(root/label/'bank.tsv',BANK.split()):
            if int(r['wave']):
                fresh[int(r['rank'])].append(row(r))
    write('d10-pressures',PRESSURE,pressure({n:SimpleNamespace(bank=v) for n,v in fresh.items()}))
    write('d10-all-pressures',PRESSURE,pressure(current))
    menu,stats = [],[]
    for flag,entry in measured(study,root,old):
        (stats if flag else menu).append(entry)
    write('d10-queue',ARMSCORE,menu)
    write('d10-work',WORK,stats)
    write('d10-trace',TRACE,history(root,study,old))
    write('d10-groups',MEMBERS,((*a,v,*(s[a] for arm in ARMS for s in study.arms[arm]),
                                study.raw[a],study.joined[a]) for a,v in study.base.items()))

    def accepted(group):
        return {n:0 if n in group and not group[n].pending else value for n,value in old.items()}

    main = accepted({n:first[n] for n in MAIN})
    extension = accepted(first)
    resumed = accepted(current)
    raw = update(resumed,study.raw)
    settled = update(resumed,study.joined)
    one,answer = settled.copy(),settled.copy()
    for n,r in boxes.items():
        check(settled[n]==r[4],'wrong inherited row sum')
        one[n] = min(one[n],r[5])
        answer[n] = r[-2]
    cut = answer.copy()
    answer.update(end)
    stages = [('A31',old),('integer',main),('extension',extension),('resumed',resumed),
              ('queue_raw',raw),('queue',settled),('boxes',one),('cut',cut),('A32',answer)]
    sums = []
    last = old
    for tag,values in stages:
        check(values.keys()==last.keys() and
              all(0<=v<=last[n]<=old[n] and (n in PANEL or v==old[n]) for n,v in values.items()),
              'lost incumbent')
        sums.append((tag,sum(values[n]<old[n] for n in PANEL),sum(not values[n] for n in PANEL),
                     sum(values[n] for n in PANEL),sum(values.values())))
        print(tag,fmt(sums[-1][-1]),'improved',sums[-1][1],'closed',sums[-1][2],
              'reduction',percent(sums[-1][-1],sum(old.values())),flush=True)
        last = values
    write('d10-stages',STAGE,sums)
    write('d10-targets',TARGETS,((n,*keys[n],old[n],main[n],extension[n],resumed[n],settled[n],
                                  one[n],cut[n],answer[n]) for n in PANEL))
    write('limits',LIMITS,((n,*keys[n],old[n],answer[n]) for n in old))
    live = sorted([n for n in old if answer[n]],key=lambda n:(-answer[n],keys[n]))
    position = {n:k for k,n in enumerate(live,1)}
    totals,counts = Counter(),Counter()
    domains = []
    addresses = set()
    for r in children:
        n = int(r['rank'])
        sig = n,key(r)
        check(sig not in addresses and keys[n]==(*key(r)[:2],r['parent']) and int(r['arithmetic'])>0,
              'wrong signed child')
        addresses.add(sig)
        totals[n] += int(r['arithmetic'])
        if n in position:
            domains.append((position[n],n,r['box'],r['piece'],r['parent'],r['path'],r['arithmetic']))
            counts[n] += 1
    check(counts.keys()==position.keys() and all(0<=answer[n]<=v<=totals[n] for n,v in old.items()),
          'lost signed domain or cap')
    write('domains',DOMAINS,domains)
    total = sum(answer.values())
    write('d10-priorities',PRIORITY,
          ((position[n],n,*keys[n],counts[n],percent(total-answer[n],total),
            percent(total-sum(answer[j] for j in live[:position[n]]),total),answer[n]) for n in live[:32]))
    print(len(live),'positive parents',len(domains),'signed addresses',tested,'corruptions rejected')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check)
