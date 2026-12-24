"""Reconcile conditional branches, prices, signed rows and all inherited addresses."""
from collections import Counter, defaultdict
from types import SimpleNamespace

from a19_repack import check, records
from a24_volume import Factors
from a28_reprice import Results, key
from a29_report import LIMITS, STAGE, PRIORITY, DOMAINS, fmt, percent
from a30_data import ADDR
from a30_read import aligned
from a31_audit import reconcile
from a31_report import PRESSURE, owner, pressure
from a32_audit import row
from a33_audit import INTEGER, all_visits
from a33_boxes import run as boxes
from a33_data import MAIN, EXTRA, incoming
from a33_frontier import BANK, RANKS, SEED, WORK, PROBE, JOIN, GROW
from a33_groups import panel, saved
from a33_meter import LABELS, BILL
from a33_price import run as common, CAP, COUNTS
from a33_refine import price as refine
from a33_screen import screen

PANEL = MAIN+EXTRA
LABELS_STAGE = ('A32','main','integer','tail','moments','signed','pieces','roots',
                'refine','boxes','coarse','middle','fine','A33')
TARGETS = 'rank box piece path '+' '.join(LABELS_STAGE)
GROUPS = ADDR+' terms regions live mass incoming common screened root final'
CHARGES = ('phase fits pivots paid_rows fit_ns tail_ns moment_ns products scans slots refused')
BOXWORK = 'boxes pivots fit_ns cells bounds bound_ns focused focused_pivots focused_ns used inner_nodes inner_pivots inner_ns inner_strict inner_complete'
SIGNED = 'rank groups exact refused tighter products slots cpu_ns'
CONTROL = ('rank box piece path groups decisions fits pivots fit_ns tail_ns moment_ns '
           'start hierarchy scalar moments both')


def damage(root,data):
    def reject(task):
        try:
            task()
        except AssertionError:
            return 1
        raise AssertionError('accepted damaged receipt')
    before = saved(data)[374]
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


def credits(root,states):
    for cohort,ranks in RANKS.items():
        logs = iter(records(root/cohort/'credit.tsv',BILL.split()))
        for n in ranks:
            state = states[n]
            for label in LABELS:
                q = next(logs)
                aligned(q,'rank box piece path source',(n,*key(state.last),label))
                num = int(q['installed'])
                paid = int(q['priced'])
                closures = int(q['closed'])
                if label=='all_new':
                    count = len(state.bank)-state.stats['inherited']
                elif label=='all_growth':
                    count = state.stats['six']+state.stats['grow']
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


def contrast(panel,billed,roots,initial,post):
    """Keep the original requests and their addresses fixed across readouts."""
    visits = Counter()
    seen = set()
    def quote(a,path,t,parent):
        if not t.cells:
            return (0,)*4
        cap = min(sum(c.upper for c in t.cells),Factors(297,t.need,frozenset()).total)
        tags = [cap]*4
        key = *a,0,path
        if key in billed.memo:
            (_,need,ban),(tail,moment,fees) = billed.memo[key]
            check((need,ban,fees)==(t.need,t.ban,t.fees) and key not in seen,'foreign comparison price')
            seen.add(key)
            if tail is not None:
                tags[1] = min(cap,tail)
            tags[2] = min(cap,moment)
            tags[3] = min(tags[1:3])
        now = tuple(min(x,y) for x,y in zip(parent,tags,strict=True))
        check(now[3]==t.cap,'changed node cap')
        if not t.kids:
            return now
        visits[a[0]] += 1
        children = [quote(a,k,q,now) for k,q in t.kids]
        combined = tuple(min(x,sum(column)) for x,*column in zip(now,*children,strict=True))
        check(combined[3]==t.upper(),'changed decision cap')
        return combined

    for n in panel.ranks:
        group = [a for a in roots if a[0]==n]
        if not group:
            continue
        def total(z):
            return min(panel.limits[n],sum(z))
        start = total(initial[a] for a in group)
        costs = [v for k,v in billed.charges.items() if k[0]==n]
        pivots = sum(v[1] for k,phase,v in billed.licences if k[0]==n)
        rows = [quote(a,'r',roots[a],(initial[a],)*4) for a in group]
        results = [total(v) for v in zip(*rows,strict=True)]
        check(post[n]==results[3]<=min(results[1:3])<=max(results[1:3])<=results[0]<=start,
              'invalid matched signed comparison')
        yield n,*panel.keys[n],len(group),visits[n],len(costs),pivots,*(sum(v[j] for v in costs)
            for j in range(3)),start,*results
    check(seen==billed.memo.keys(),'incomplete price comparison')


def run(root,data,checking):
    caps,children = incoming(data)
    p = panel(data)
    old = p.limits
    keys = p.keys
    states = all_visits(root,data)
    common_caps,base = common(root,data,'ledger')
    start,cells,effort = screen(root,data,p,common_caps,'ledger')
    billed,roots,leaves,first,post = refine(root,data,'ledger',p,states,start,cells)
    envelope,bill = boxes(root,data,None,states,roots,post,p,'ledger')
    tested = damage(root,data)

    def write(name,columns,lines):
        out = Results(root/(name+'.tsv'),columns,checking)
        for t in lines:
            check(len(columns.split())==len(t),'wrong '+name+' columns')
            out.add(t)
        out.finish()

    write('d10-box-work',BOXWORK,[tuple(bill[k] for k in BOXWORK.split())])
    write('d10-integer',INTEGER,[s.summary for s in states.values()])
    write('d10-payments','cohort '+BILL,credits(root,states))
    write('d10-work',CHARGES,[measured('common',base),measured('refine',billed)])
    write('d10-signed',SIGNED,signed_work(root))
    write('d10-pricing',CONTROL,contrast(p,billed,roots,start,post))
    for label,file,columns in [('growth','work',WORK),('probes','probes',PROBE),
                               ('rows','grown',GROW),('joins','joined',JOIN)]:
        write('d10-'+label,columns,(tuple(q.values()) for name in RANKS
                                    for q in records(root/name/(file+'.tsv'),columns.split())))
    fresh = defaultdict(list)
    for label in RANKS:
        for r in records(root/label/'bank.tsv',BANK.split()):
            if int(r['wave']):
                fresh[int(r['rank'])].append(row(r))
    write('d10-pressures',PRESSURE,pressure({n:SimpleNamespace(bank=v) for n,v in fresh.items()}))
    write('d10-all-pressures',PRESSURE,pressure(states))
    final = {a:node.upper() for a,node in roots.items()}
    write('d10-groups',GROUPS,((*g.address,len(g.poly),g.pieces,len(cells[g.address]),g.mass,
                                p.initial[g.address],common_caps[g.address],start[g.address],
                                first.get(g.address,0),final.get(g.address,0)) for g in p.groups))

    def apply(current,groups):
        result = current.copy()
        for n in PANEL:
            result[n] = min(current[n],sum(z for a,z in groups.items() if a[0]==n))
        return result

    main = old.copy()
    for n in MAIN:
        if not states[n].pending:
            main[n] = 0
    searched = main.copy()
    for n,state in states.items():
        if not state.pending:
            searched[n] = 0
    levels = [old,main,searched]
    for stage in ('tail','relaxed','signed'):
        priced = {owner(r):int(r[stage]) if int(r['incoming']) else 0
                  for r in records(root/'d10-common.tsv',CAP.split())}
        levels.append(apply(searched,priced))
    levels.extend([apply(searched,values) for values in (start,first,final)])
    check(all(levels[-1][n]==post[n] for n in PANEL),'lost recombination')
    for wave in envelope:
        levels.append(old|wave)
    sums = []
    last = old
    for tag,values in zip(LABELS_STAGE,levels,strict=True):
        check(values.keys()==last.keys() and
              all(0<=v<=last[n]<=old[n] and (n in PANEL or v==old[n]) for n,v in values.items()),
              'lost incumbent')
        sums.append((tag,sum(values[n]<old[n] for n in PANEL),sum(not values[n] for n in PANEL),
                     sum(values[n] for n in PANEL),sum(values.values())))
        print(tag,fmt(sums[-1][-1]),'improved',sums[-1][1],'closed',sums[-1][2],
              'reduction',percent(sums[-1][-1],sum(old.values())),flush=True)
        last = values
    write('d10-stages',STAGE,sums)
    write('d10-targets',TARGETS,((n,*keys[n],*(v[n] for v in levels)) for n in PANEL))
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
