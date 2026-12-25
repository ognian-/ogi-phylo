"""Reconcile the A34 handoff, independent signed and integer caps and all 2,092 parents."""
from collections import Counter, defaultdict
from types import SimpleNamespace

from a19_repack import check, records
from a28_reprice import Results, key
from a29_report import LIMITS, STAGE, PRIORITY, DOMAINS, fmt, percent
from a31_report import PRESSURE, pressure, owner
from a32_audit import row
from a34_report import measured, CHARGES
from a35_audit import run as audit, damage, HEAD, CLOSE
from a35_credit import run as credits
from a35_data import PANEL,incoming
from a35_transfer import run as transfers
from a35_integer import COLUMNS
from a35_profiles import run as profiles, BILL
from a35_seed import build, TEST
from a35_signed import run as signed
from a34_reserve import CONTROL

STAGES = ('A34','seed','roots','refine','coarse','profiles','integer','rejoin','nested','A35')
TARGETS = 'rank box piece path '+' '.join(STAGES)


CURVE = ('decisions fits pivots paid_rows fit_ns tail_ns moment_ns products scans slots refused '
         'useful total')


def curve(root,issued,first,post):
    actions = list(records(root/'d10-actions.tsv'))
    paid = {(owner(r),r['route']):int(r['step']) for r in actions}
    bins = defaultdict(Counter)
    for k,phase,v in issued.licences:
        *a,j,path = k
        step = 0 if path=='r' else paid[tuple(a),path[:-1]]
        check(j==0 and (step==0)==(phase=='root'),'wrong split fee')
        u = issued.charges[k]
        bins[step].update(fits=1,pivots=v[1],paid_rows=u[-1])
        bins[step].update(dict(zip(CURVE.split()[4:-2],u[:-1],strict=True)))
    totals = Counter()
    previous = sum(first.values())
    for step,amount in enumerate([previous,*(int(r['total']) for r in actions)]):
        check(amount<=previous,'wrong cumulative action')
        totals.update(bins.pop(step,{}))
        totals['useful'] += int(amount<previous)
        yield step,*(totals[k] for k in CURVE.split()[1:-1]),amount
        previous = amount
    check(not bins and previous==sum(post.values()),'extra charges')


def run(root,data,checking):
    old_rows,children = incoming(data)
    states = build(root,data,'ledger')
    broken = damage(root,states)
    p,issued,roots,first,post,fees = signed(root,data,states,'ledger')
    old,keys = p.limits,p.keys
    seed = old|{n:0 for n,z in states.items() if not z.pending}
    early,work = profiles(root,states,roots,post,p,'ledger','start',data)
    after,summary,stack = audit(root,data,states,early[-1])
    credits(root,states,None,'ledger')
    late,charges = profiles(root,states,roots,after,p,'ledger','finish',data)

    def write(name,columns,lines):
        out = Results(root/(name+'.tsv'),columns,checking)
        for t in lines:
            check(len(columns.split())==len(t),'wrong '+name+' columns')
            out.add(t)
        out.finish()

    write('d10-box-work',BILL,[work,charges])
    write('d10-integer',HEAD,summary)
    write('d10-stack',CLOSE,stack)
    write('d10-work',CHARGES,[measured('live',issued)])
    write('d10-pricing',CONTROL,fees)
    write('d10-curve',CURVE,curve(root,issued,first,post))
    transfers(root,checking)
    write('d10-display-tests',TEST,(tuple(q.values()) for q in records(root/'seed-tests.tsv')))
    for name in ('work','probes','grown','joined','displays'):
        tag = 'growth' if name=='work' else name
        write('d10-'+tag,COLUMNS[name],(tuple(q.values()) for q in records(root/(name+'.tsv'))))
    fresh = defaultdict(list)
    for r in records(root/'bank.tsv'):
        if int(r['wave']):
            fresh[int(r['rank'])].append(row(r))
    def sites(walks):
        return (r for r in pressure(walks) if r[0]>0)

    write('d10-pressures',PRESSURE,sites({n:SimpleNamespace(bank=v) for n,v in fresh.items()}))
    write('d10-all-pressures',PRESSURE,sites(states))
    check(early[-1]==early[1],'unexpected early fitting')
    series = [old,seed,first,post,early[0],early[-1],after,late[0],late[1],late[2]]
    levels = [old|stage for stage in series]
    sums = []
    last = old
    for tag,values in zip(STAGES,levels,strict=True):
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
    check(tuple(old)==tuple(int(r['rank']) for r in old_rows),'reordered handoff')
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
    print(len(live),'positive parents',len(domains),'signed addresses',broken,'corruptions rejected')
