"""Reconcile conditional branches, prices, signed rows and all inherited addresses."""
from collections import Counter, defaultdict
from types import SimpleNamespace

from a19_repack import check, records
from a28_reprice import Results, key
from a29_report import LIMITS, STAGE, PRIORITY, DOMAINS, fmt, percent
from a30_data import ADDR
from a30_read import aligned
from a31_audit import reconcile
from a31_report import PRESSURE, owner, pressure
from a32_audit import row
from a34_audit import INTEGER, all_visits, stage as audit
from a34_gates import run as boxes, BILL as BOXWORK
from a34_data import MAIN, EXTRA, RETURN, RESERVE, PANEL, incoming, saved
from a34_frontier import BANK, ALL, SEED, WORK, PROBE, JOIN, GROW
from a34_groups import panel
from a34_meter import labels, BILL
from a34_price import common, CAP, COUNTS
from a34_refine import price as refine, contrast, CONTROL, AUX
from a34_screen import screen
from a34_display import TESTS, WITNESS
from a34_projection import audit as projections, BILL as PROJECTIONS
from a34_reserve import run as reserve, CONTROL as QUICK

FULL = PANEL+RESERVE
LABELS_STAGE = ('A33','main','integer','returns','tail','moments','signed','pieces','roots',
                'refine','coarse','profiles','fine','conditional','reserve','A34')
TARGETS = 'rank box piece path '+' '.join(LABELS_STAGE)
GROUPS = ADDR+' terms regions live mass incoming common screened root final'
CHARGES = ('phase fits pivots paid_rows fit_ns tail_ns moment_ns products scans slots refused')
SIGNED = 'rank groups exact refused tighter products slots cpu_ns'


def damage(root,data):
    def reject(task):
        try:
            task()
        except AssertionError:
            return 1
        raise AssertionError('accepted damaged receipt')
    before = saved(data)[586]
    first = next(r for r in records(root/'main/visits.tsv') if r['rank']=='586')
    trail = [q for q in records(root/'main/prices.tsv',SEED.split()) if q['rank']=='586'][:int(first['spent'])]
    tested = 0
    for field in ('carried','recheck','open','closed','pending','pivots','splits','total_closed','spent'):
        change = dict(first,**{field:str(int(first[field])+1)})
        tested += reject(lambda:reconcile(change,trail,before.pending.copy(),before.last))
    for label in ('path','branch','rank'):
        change = [dict(trail[0],**{label:'wrong'}),*trail[1:]]
        tested += reject(lambda:reconcile(first,change,before.pending.copy(),before.last))
    tested += reject(lambda:reconcile(first,trail[:-1],before.pending.copy(),before.last))
    return tested


def credits(root,states):
    for cohort,ranks in ALL.items():
        logs = iter(records(root/cohort/'credit.tsv',BILL.split()))
        for n in ranks:
            state = states[n]
            for label in labels(cohort):
                q = next(logs)
                aligned(q,'rank box piece path source',(n,*key(state.last),label))
                num = int(q['installed'])
                paid = int(q['priced'])
                closures = int(q['closed'])
                if label=='all_new':
                    count = len(state.bank)-state.stats['inherited']
                elif label=='all_growth':
                    count = sum(state.stats[k] for k in ('six','five','grow','learned','colour'))
                elif label=='all_conditions':
                    count = state.stats['injected']+state.stats['display']
                elif label=='prior_quartet':
                    count = 3 if n==952 else 0
                else:
                    count = state.stats[label]
                check(num==count and 0<=int(q['dropped'])<=int(q['weakened'])<=closures<=paid<=state.stats['spent']
                      and closures<=state.stats['closed'] and paid<=int(q['weighted'])<=paid*num,
                      'incorrect dependency counts')
                yield (cohort,*q.values())
        check(next(logs,None) is None,'unread payment')


def measured(phase,book):
    counts = [sum(z) for z in zip(*book.charges.values(),strict=True)] if book.charges else [0]*8
    pivots = sum(entry[2][1] for entry in book.licences)
    return phase,len(book.charges),pivots,counts[-1],*counts[:-1]


def signed_work(root):
    stats = defaultdict(Counter)
    caps = {owner(r):int(r['relaxed']) for r in records(root/'d10-common.tsv') if int(r['incoming'])}
    for r,t in zip(records(root/'signed.tsv',COUNTS.split()), records(root/'signed-times.tsv'),strict=True):
        check(owner(r)==owner(t),'different charge')
        v = stats[int(r['rank'])]
        v['groups'] += 1
        v['cpu_ns'] += int(t['cpu_ns'])
        v['tighter'] += int(int(r['upper'])<caps[owner(r)])
        if r['status']=='ok':
            v['exact'] += 1
            v.update({k:int(r[k]) for k in ('products','slots')})
        else:
            v['refused'] += 1
    for n in PANEL:
        yield n,*(stats[n][k] for k in SIGNED.split()[1:])


def run(root,data,checking):
    caps,children = incoming(data)
    p = panel(data)
    old = p.limits
    keys = p.keys
    states = all_visits(root,data)
    states.update(audit(root,data,'reserve'))
    common_caps,base = common(root,data,'ledger',p,states)
    start,cells,effort = screen(root,data,p,common_caps,'ledger')
    billed,roots,first,post,stats,control = refine(root,data,'ledger',p,states,start,cells)
    envelope,bill = boxes(root,data,None,states,roots,post,p,'ledger')
    quick,settled,alternate = reserve(root,data,states,'ledger')
    tested = damage(root,data)

    def write(name,columns,lines):
        out = Results(root/(name+'.tsv'),columns,checking)
        for t in lines:
            check(len(columns.split())==len(t),'wrong '+name+' columns')
            out.add(t)
        out.finish()

    write('d10-projection-work',PROJECTIONS,projections(root,states))
    write('d10-box-work',BOXWORK,[tuple(bill[k] for k in BOXWORK.split())])
    write('d10-integer',INTEGER,[s.summary for s in states.values()])
    write('d10-payments','cohort '+BILL,credits(root,states))
    write('d10-work',CHARGES,[measured('common',base),measured('refine',billed),measured('reserve',quick)])
    write('d10-signed',SIGNED,signed_work(root))
    write('d10-pricing',CONTROL,contrast(p,billed,roots,start,post,control))
    write('d10-reserve-pricing',QUICK,alternate)
    write('d10-reading-work',AUX,((k,*(v[j] for j in AUX.split()[1:])) for k,v in stats.items()))
    for label,file,columns in [('growth','work',WORK),('probes','probes',PROBE),
                               ('rows','grown',GROW),('joins','joined',JOIN),
                               ('display-tests','tests',TESTS),('display','displays',WITNESS)]:
        write('d10-'+label,columns,(tuple(q.values()) for name in ALL
                                    for q in records(root/name/(file+'.tsv'),columns.split())))
    fresh = defaultdict(list)
    for label in ALL:
        for r in records(root/label/'bank.tsv',BANK.split()):
            if int(r['wave']):
                fresh[int(r['rank'])].append(row(r))
    def sites(walks):
        return (r for r in pressure(walks) if r[0]>0)

    write('d10-pressures',PRESSURE,sites({n:SimpleNamespace(bank=v) for n,v in fresh.items()}))
    write('d10-all-pressures',PRESSURE,sites(states))
    final = {a:node.upper() for a,node in roots.items()}
    write('d10-groups',GROUPS,((*g.address,len(g.poly),g.pieces,len(cells[g.address]),g.mass,
                                p.initial[g.address],common_caps[g.address],start[g.address],
                                first.get(g.address,0),min(final.get(g.address,0),envelope[-1][g.address[0]])) for g in p.groups))

    def apply(current,groups):
        result = current.copy()
        for n in PANEL:
            result[n] = min(current[n],sum(z for a,z in groups.items() if a[0]==n))
        return result

    levels = [old]
    for part in (MAIN,EXTRA,RETURN):
        levels.append(levels[-1]|{n:0 for n in part if not states[n].pending})
    searched = levels[-1]
    for stage in ('tail','relaxed','signed'):
        priced = {owner(r):int(r[stage]) if int(r['incoming']) else 0
                  for r in records(root/'d10-common.tsv',CAP.split())}
        levels.append(apply(searched,priced))
    levels.extend([apply(searched,values) for values in (start,first,final)])
    check(all(levels[-1][n]==post[n] for n in PANEL),'lost recombination')
    for wave in envelope:
        levels.append(old|wave)
    levels.append(levels[-1]|{n:0 for n in RESERVE if not states[n].pending})
    levels.append(levels[-1]|settled)
    sums = []
    last = old
    for tag,values in zip(LABELS_STAGE,levels,strict=True):
        check(values.keys()==last.keys() and
              all(0<=v<=last[n]<=old[n] and (n in FULL or v==old[n]) for n,v in values.items()),
              'lost incumbent')
        sums.append((tag,sum(values[n]<old[n] for n in FULL),sum(not values[n] for n in FULL),
                     sum(values[n] for n in FULL),sum(values.values())))
        print(tag,fmt(sums[-1][-1]),'improved',sums[-1][1],'closed',sums[-1][2],
              'reduction',percent(sums[-1][-1],sum(old.values())),flush=True)
        last = values
    write('d10-stages',STAGE,sums)
    write('d10-targets',TARGETS,((n,*keys[n],*(v[n] for v in levels)) for n in FULL))
    answer = levels[-1]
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
