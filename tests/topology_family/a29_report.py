"""Recombine complete signed readings, keeping child bounds distinct from parent caps."""
from argparse import ArgumentParser
from collections import defaultdict
from decimal import Decimal
from pathlib import Path

from a19_repack import check, records
from a28_reprice import Results
from a29_data import Panel, RANKS, ledger
from a29_groups import groups
from a29_fallback import TIME as FALLBACK_TIME, TRIAL as FALLBACK_TRIAL
from a29_measure import ORDER, RELAXED, SIGNED, TICKET, TIMING, SUMMARY, RECEIPT, tasks
from a29_leaves import N,G,ARMS
from a29_price import EXTENSION

LABELS = [method+str(scale) for scale,method in ORDER]
SIGNED_LABELS = ['signed-'+m+str(t) for t in (8,4) for m in ('sum','joint')]
STEPS = LABELS+SIGNED_LABELS+['regroup','conditional','conditional-joint','positive']
ACTION = ('rank action calls complete products scans slots cpu_ms candidate '
          'before after reduction_pct')
STAGE = 'stage improved closed target_total effective'
LIMITS = 'rank box piece path incoming effective'
DOMAINS = 'position rank box piece parent path arithmetic'
CHILD = 'rank box piece parent path arithmetic signed regroup conditional final'
MATCH = ('scope budget method calls complete products scans slots cpu_ms '
         'updated target_total reduction_pct')
GROUPS = 'rank path group mass regroup conditional joint final'
PRIORITY = 'position rank box piece path children pct cumulative_pct effective'
LICENCES = 'bank proposals pairs gains active pivots'
COST = ('products','scans','slots','cpu_ns')


def fmt(x):
    return format(Decimal(x),'.7e') if x else '0'


def percent(v,b):
    return format(100*Decimal(b-v)/max(b,1),'.7f')


def trials(root,panel,local):
    prefix = 'group-' if local else ''
    def stream(name,fields):
        return iter(records(root/(prefix+name+'.tsv'),fields.split()))
    main = stream('trials',SUMMARY)
    terms = stream('terms',RECEIPT)
    timings = stream('times',TIMING)
    def cases(n):
        if not local:
            yield from tasks(panel,n)
            return
        for address,ids,_,_,m,_,_,poly in groups(panel,n):
            for method in ('third','joint'):
                yield (n,'signed',address[1],8,method+'-'+str(address[2])),poly,m

    def aligned(entry,expected):
        check(tuple(entry[k] for k in TICKET.split())==tuple(map(str,expected)),
              'trial escaped its parent')
    result = {}
    for n in panel.ranks:
        for ticket,poly,maximum in cases(n):
            trial,time = next(main),next(timings)
            aligned(trial,ticket)
            aligned(time,ticket)
            status = trial['status']
            spent = [int(trial[f]) for f in COST[:3]]
            cap = RELAXED if ticket[1]=='relaxed' else SIGNED
            if n in EXTENSION and local:
                cap = (5000000,24000000,2000000)
            check(status in ('ok','products','slots','scans')
                  and all(0<=a<=b for a,b in zip(spent,cap,strict=True)),
                  'foreign cap or status')
            done = int(trial['done'])
            check(int(trial['terms'])==len(poly) and 0<=done<=len(poly)
                  and (done==len(poly))==(status=='ok'),'incomplete signed receipt')
            basis = []
            products = scans = slots = 0
            for i,(z,m,need,ban) in enumerate(poly[:done],1):
                line = next(terms)
                aligned(line,ticket)
                check(int(line['index'])==i and int(line['sign'])==z,'wrong sign or term order')
                value = int(line['value'])
                check(value>=0 and (m is None or value<=m),'bad term upper')
                if ticket[1]=='audit':
                    check(value==m,'bad audit mass')
                basis.append(z*value)
                products += int(line['products'])
                scans += int(line['scans'])
                slots += int(line['slots'])
            if status=='ok':
                bound = sum(basis)
                check(bound==int(trial['tail']) and 0<=bound and
                      (maximum is None or bound<=maximum),'wrong signed upper')
                check([products,scans,slots]==spent,'unmatched charge')
            else:
                check(trial['tail']=='-' and ticket[1]!='audit','uncertified tail')
                bound = None
                basis = []
            check(ticket not in result and int(time['cpu_ns'])>=0,'duplicate receipt')
            result[ticket] = dict(tail=bound,basis=basis,scale=ticket[3],work=spent+[int(time['cpu_ns'])])
    for src in (main,terms,timings):
        check(next(src,None) is None,'unaccounted receipt')
    # Every completed simultaneous hit is also an equal-sum and marginal
    # hit on the same address. This holds separately before signing too.
    for (n,scope,path,scale,method),entry in result.items():
        name,sep,label = method.partition('-')
        if name!='joint' or entry['tail'] is None:
            continue
        for arm in ('sum','pair','third'):
            other = result.get((n,scope,path,scale,arm+sep+label))
            if other is None or other['tail'] is None:
                continue
            check(entry['tail']<=other['tail'] and
                  all(abs(a)<=abs(b) for a,b in zip(entry['basis'],other['basis'],strict=True)),
                  'joint dominance violated')
    return result


def apply(current,x):
    return current if x is None else min(current,x)


def costs(readings):
    return tuple(sum(r['work'][i] for r in readings) for i in range(len(COST)))


def positive(root,mass):
    raw = iter(records(root/'leaf-trials.tsv'))
    times = iter(records(root/'leaf-times.tsv'))
    paid = []
    total = hit = 0
    for z in range(1,4):
        for method in ARMS:
            r,t = next(raw),next(times)
            check(all((int(line['rank']),int(line['group']),int(line['leaf']),line['method'])==
                      (N,G,z,method) for line in (r,t)),'foreign positive reading')
            v = None if r['value']=='-' else int(r['value'])
            check((v is None)==(r['status']!='ok'),'bad positive refusal')
            work = [int((r|t)[k]) for k in COST]
            check(all(0<=a<=b for a,b in zip(work[:3],SIGNED,strict=True)),
                  'positive work overrun')
            paid.append(dict(tail=v,work=work))
            if method=='mass':
                check(v is not None,'missing positive mass')
                total += v
                cap = v
            else:
                cap = apply(cap,v)
        hit += cap
    check(total==mass and next(raw,None) is None and next(times,None) is None,
          'unmatched positive pieces')
    return paid,hit


def fallbacks(root,local):
    raw = iter(records(root/'fallback.tsv',FALLBACK_TRIAL.split()))
    times = iter(records(root/'fallback-times.tsv',FALLBACK_TIME.split()))
    out = defaultdict(list)
    for (n,scope,path,scale,action),item in local.items():
        if item['tail'] is not None:
            continue
        method,label = action.split('-')
        r,t = next(raw),next(times)
        for row in (r,t):
            check((row['rank'],row['path'],row['group'],row['method'])==
                  (str(n),path,label,method),'wrong fallback owner')
        status = r['status']
        work = [int((r|t)[k]) for k in COST]
        check(status in ('ok','slots','scans','products') and work[-1]>=0 and
              all(0<=a<=b for a,b in zip(work[:3],RELAXED,strict=True)),
              'invalid fallback cost')
        v = None if r['tail']=='-' else int(r['tail'])
        check((status=='ok')==(v is not None) and (v is None or v>=0),
              'invalid fallback result')
        out[n].append(dict(group=int(label),work=work,tail=v))
    check(next(raw,None) is None and next(times,None) is None,'unmatched fallback')
    return out


def prices(root,panel,n,main,local,retries):
    paths = {k[-1]:m for k,(m,s,t) in panel.children[n].items()}
    targets = dict(paths)
    now = panel.limits[n]
    actions,progress = [],{}
    def record(label,paid,candidate):
        nonlocal now
        after = min(now,candidate)
        a,b,c,t = costs(paid)
        actions.append((n,label,len(paid),sum(r['tail'] is not None for r in paid),a,b,c,
                        round(t/1e6),fmt(candidate),fmt(now),fmt(after),percent(after,now)))
        progress[label] = now = after

    for (scale,method),label in zip(ORDER,LABELS,strict=True):
        if n in EXTENSION and scale!=8:
            continue
        r = main[n,'relaxed','-',scale,method]
        record(label,[r],now if r['tail'] is None else r['tail'])
    banks = defaultdict(list)
    for scale in ((8,) if n in EXTENSION else (8,4)):
        for method in ('sum','joint'):
            paid = []
            for path in paths:
                r = main[n,'signed',path,scale,method]
                paid.append(r)
                targets[path] = apply(targets[path],r['tail'])
                if r['tail'] is not None:
                    banks[path].append(r['basis'])
            record('signed-'+method+str(scale),paid,sum(targets.values()))
    history = [targets.copy()]
    inner,owners = {},{}
    for adr,ids,_,_,mass,_,_,poly in groups(panel,n):
        path,g = adr[1:]
        values = [sum(basis[i-1] for i in ids) for basis in banks[path]]
        check(all(0<=z<=mass for z in values),'negative grouped reading')
        inner[g] = min([mass]+values)
        owners[g] = path
    group_history = [dict((adr[-1],mass) for adr,ids,_,_,mass,_,_,poly in groups(panel,n))]
    for label,method in (('regroup',None),('conditional','third'),('conditional-joint','joint')):
        paid = []
        if method:
            for g,path in owners.items():
                r = local[n,'signed',path,8,method+'-'+str(g)]
                paid.append(r)
                inner[g] = apply(inner[g],r['tail'])
        for path in paths:
            targets[path] = min(targets[path],sum(v for g,v in inner.items() if owners[g]==path))
        record(label,paid,sum(targets.values()))
        history.append(targets.copy())
        group_history.append(inner.copy())
    if n in EXTENSION:
        for r in retries:
            g = r['group']
            inner[g] = apply(inner[g],r['tail'])
        for path in paths:
            targets[path] = min(targets[path],sum(v for g,v in inner.items() if owners[g]==path))
        record('fallback',retries,sum(targets.values()))
    if n==N:
        paid,hit = positive(root,group_history[0][G])
        inner[G] = min(inner[G],hit)
        targets[owners[G]] = min(targets[owners[G]],
                                 sum(v for g,v in inner.items() if owners[g]==owners[G]))
        record('positive',paid,sum(targets.values()))
    else:
        progress['positive'] = now
    history[-1] = targets.copy()
    group_history.append(inner.copy())
    info = [(n,owners[g],g,*(h[g] for h in group_history)) for g in inner]
    children = [(n,*panel.keys[n],path,m,*(h[path] for h in history)) for path,m in paths.items()]
    return actions,progress,children,info


def matched(panel,main):
    rows = []
    # Replay the same ordered schedule at both prices, including every
    # failed call. Intersect the actual total bills for the prefix comparison.
    for scope in ('relaxed','signed'):
        arms = {}
        for method in ('sum','joint'):
            plans = []
            for n in panel.ranks:
                scales = (8,) if n in EXTENSION else ((8,4) if scope=='signed' else (4,8))
                for scale in scales:
                    paths = [k[-1] for k in panel.children[n]] if scope=='signed' else ['-']
                    for path in paths:
                        plans.append((n,path,main[n,scope,path,scale,method]))
            arms[method] = plans
        ceiling = tuple(map(min,zip(*(costs([r for _,_,r in plan]) for plan in arms.values()),
                                    strict=True)))
        # Supplemental order based solely on the original union of marks.
        # Trial times are inherited from the earlier execution order.
        width = {n:len(set().union(*(w.keys() for t,w in panel.certs[n]))) for n in panel.ranks}
        for budget,dims in (('per-call',()),('products',(0,)),('slots',(2,)),('cpu',(3,)),
                            ('matched',range(4)),('width-first',range(4))):
            for method,plan in arms.items():
                if budget=='width-first':
                    plan = sorted(plan,key=lambda t:(width[t[0]],panel.ranks.index(t[0]),t[2]['scale'],t[1]))
                counts = {n:panel.limits[n] for n in panel.ranks}
                before = sum(counts.values())
                children = {n:{k[-1]:m for k,(m,s,t) in panel.children[n].items()} for n in panel.ranks}
                accepted = []
                for n,path,r in plan:
                    bill = costs(accepted+[r])
                    if any(bill[i]>ceiling[i] for i in dims):
                        break
                    accepted.append(r)
                    if scope=='signed':
                        children[n][path] = apply(children[n][path],r['tail'])
                        counts[n] = min(counts[n],sum(children[n].values()))
                    else:
                        counts[n] = apply(counts[n],r['tail'])
                a,b,c,t = costs(accepted)
                after = sum(counts.values())
                rows.append((scope,budget,method,len(accepted),sum(r['tail'] is not None for r in accepted),
                             a,b,c,round(t/1e6),sum(counts[n]<panel.limits[n] for n in panel.ranks),
                             after,percent(after,before)))
    return rows


def run(root,data,replay,extension=False):
    ranks = EXTENSION if extension else RANKS
    panel = Panel(root,data,ranks)
    main,local = (trials(root,panel,flag) for flag in (False,True))
    incoming,physical = ledger(data)
    if extension:
        # Keep every completed primary result. This panel is disjoint.
        prior = list(records(root.parent/'limits.tsv'))
        check(len(prior)==len(panel.limits),'incomplete primary ledger')
        for r in prior:
            n = int(r['rank'])
            value = int(r['effective'])
            check((int(r['box']),int(r['piece']),r['path'])==panel.keys[n] and
                  int(r['incoming'])==panel.limits[n] and 0<=value<=panel.limits[n] and
                  (n in RANKS or value==panel.limits[n]),'wrong primary ledger')
            panel.limits[n] = value
        check(len({r['rank'] for r in prior})==len(prior),'repeat primary rank')
    first = 'A29' if extension else 'A28'
    retries = fallbacks(root,local) if extension else {}
    steps = ([s for s in STEPS if not s.endswith('4') and s!='positive']+['fallback']
             if extension else STEPS)
    actions,stages,children,details = [],[],[],[]
    path = {}
    for n in ranks:
        rows,progress,sub,info = prices(root,panel,n,main,local,retries.get(n,[]))
        details.extend(info)
        actions.extend(rows)
        path[n] = {first:panel.limits[n],**progress}
        children.extend(sub)
    prior = sum(panel.limits.values())
    held = prior-sum(panel.limits[n] for n in ranks)
    for step in [first]+steps:
        value = sum(path[n][step] for n in ranks)
        stages.append((step,sum(path[n][step]<panel.limits[n] for n in ranks),
                       sum(not path[n][step] for n in ranks),value,held+value))
    final = panel.limits.copy()
    final.update({n:path[n][steps[-1]] for n in ranks})
    check(sum(final.values())==stages[-1][-1],'wrong global upper')
    limits = [(n,*panel.keys[n],panel.limits[n],final[n]) for n in panel.limits]
    ids = sorted((n for n in final if final[n]),key=lambda n:(-final[n],panel.keys[n]))
    order = {n:j for j,n in enumerate(ids,1)}
    domains = [(order[n],n,int(r['box']),int(r['piece']),r['parent'],r['path'],int(r['arithmetic']))
               for r in physical if (n:=int(r['rank'])) in order]
    licences = []
    sources = ('third','group-prices') if extension else ('third','group-prices','leaf-prices')
    for name in sources:
        proposals = list(records(root/(name+'.tsv')))
        licences.append((name,len(proposals),*(sum(int(r[k]) for r in proposals)
                          for k in ('pairs','gains','active','pivots'))))
    priorities = []
    total = sum(final.values())
    cumulative = 0
    for n in ids[:32]:
        cumulative += final[n]
        priorities.append((order[n],n,*panel.keys[n],sum(r[1]==n for r in domains),
                           percent(total-final[n],total),percent(total-cumulative,total),final[n]))
    for name,h,rows in [('limits',LIMITS,limits),('domains',DOMAINS,sorted(domains)),
                        ('d10-groups',GROUPS,details),('d10-licences',LICENCES,licences),
                        ('d10-priorities',PRIORITY,priorities),('d10-actions',ACTION,actions),('d10-stages',STAGE,stages),
                        ('d10-children',CHILD,children),('d10-match',MATCH,matched(panel,main))]:
        dest = Results(root/(name+'.tsv'),h,replay)
        for row in rows:
            dest.add(row)
        dest.finish()
    print('Price cap',fmt(prior),'to',fmt(sum(final.values())),len(ids),'parents',len(domains),'children')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    cli.add_argument('--extension',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check,a.extension)
