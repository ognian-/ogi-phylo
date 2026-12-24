"""Rejoin signed groups and siblings at a single frozen A29 parent cap."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a19_repack import check, records
from a19_repack_rows import parse_terms
from a28_reprice import Results
from a29_report import LIMITS, DOMAINS, STAGE, PRIORITY, fmt, percent
from a30_data import Panel, RANKS, ADDR
from a30_branch import summary
from a30_finish import improve
from a30_leaves import WAVE
from a30_measure import MENUS
from a30_read import primary, leaves, minimum, costs

ACTION = (ADDR+' action calls complete products scans slots cpu_ns '
          'group_before group_after parent_before parent_after reduction_pct')
CHILD = 'rank box piece parent path arithmetic incoming common combined positive final'
GROUP = ADDR+' terms mass common direct first combined positive final'
PIECES = ADDR+' pieces zero nonzero refused fallback products scans slots fit_ns cpu_ns sum'
MATCH = ('menu budget route tickets complete calls refused products scans slots cpu_ns '
         'updated target_total reduction_pct')
FIT = 'scope addresses proposals pairs gains paid strict pivots cpu_ns'
BRANCH = (ADDR+' roots positive split leaves depth zero refused products scans slots '
          'fit_ns cpu_ns before after')
ROUTES = ('direct','common','first')


def run_caps(p,groups):
    child = dict(p.initial)
    for n in RANKS:
        for x in p.children[n]:
            if p.initial[x]:
                values = [v for a,v in groups.items() if a[0]==n and a[4]==x[-1]]
                check(values,'lost a positive child')
                child[x] = min(child[x],sum(values))
    return child,{n:min(p.limits[n],sum(child[x] for x in p.children[n])) for n in RANKS}


def side(calls,adr,menu,route):
    entry = calls[adr,menu]
    if route=='first':
        return [entry[m] for m in ('common','refine') if m in entry]
    return [entry[route]]


def match(panel,calls):
    initial = sum(panel.limits[n] for n in RANKS)
    start = {g.address:g.mass for g in panel.groups}
    for menu in (*MENUS,'all'):
        offered = [(adr,m) for adr in start for m in MENUS if menu in ('all',m)]
        arms = {route:[(k,side(calls,*k,route)) for k in offered] for route in ROUTES}
        # A retrospective order issues every common query before the first
        # refinement. It uses the two separate observations of the first arm.
        arms['batch'] = arms['common']+[(k,[calls[k]['refine']]) for k in offered
                                       if 'refine' in calls[k]]
        # Match the two full policies. Show the common-only prefix against
        # those same ceilings as a diagnostic of the refinement expense.
        totals = [costs([r for k,rs in arms[route] for r in rs]) for route in ('direct','first')]
        shared = tuple(map(min,zip(*totals,strict=True)))
        for budget,dims in (('per-ticket',()),('products',(0,)),('cpu',(3,)),('matched',range(4))):
            for route,plan in arms.items():
                current = start.copy()
                accepted = []
                started,done = set(),set()
                for ticket,rs in plan:
                    bill = costs(accepted+rs)
                    if any(bill[j]>shared[j] for j in dims):
                        break
                    accepted.extend(rs)
                    started.add(ticket)
                    if any(r.value is not None for r in rs):
                        done.add(ticket)
                    adr = ticket[0]
                    current[adr] = minimum(current[adr],rs)
                caps = run_caps(panel,current)[1]
                value = sum(caps.values())
                yield (menu,budget,route,len(started),len(done),len(accepted),
                       sum(r.value is None for r in accepted),*costs(accepted),
                       sum(v<panel.limits[n] for n,v in caps.items()),value,percent(value,initial))


def licences(out,prefix,fitting):
    proposals = list(records(out/(prefix+'prices.tsv')))
    # Pairs and gains describe candidate rows, counted once per fit address.
    first = [r for r in proposals if r['bank']=='base']
    check(len(first)==len(fitting),'unaccounted licence')
    return (prefix.rstrip('-') or 'group',len(first),len(proposals),
            *(sum(int(r[k]) for r in first) for k in ('pairs','gains')),
            sum(int(r['active']) for r in proposals),
            sum(int(r['floor'])>sum(parse_terms(r['fee']).values()) for r in proposals),
            sum(int(r['pivots']) for r in proposals),
            costs(fitting)[-1])


def run(root,data,replay):
    panel = Panel(data)
    fitting,calls,audits = primary(root,panel)
    parts = leaves(root,panel)
    identifiers = {g.address:g for g in panel.groups}
    start = {g.address:g.mass for g in panel.groups}
    choices = {route:{a:minimum(m,[r for menu in MENUS for r in side(calls,a,menu,route)])
                       for a,m in start.items()} for route in ROUTES}
    current = start.copy()
    actions,stages,pieces = [],[],[]
    held = sum(v for n,v in panel.limits.items() if n not in RANKS)
    snapshots,history = {},{}

    def stage(label):
        child,parent = run_caps(panel,current)
        snapshots[label] = child
        history[label] = current.copy()
        value = sum(parent.values())
        stages.append((label,sum(v<panel.limits[n] for n,v in parent.items()),
                       sum(not v for v in parent.values()),value,held+value))
        return parent

    def update(adr,label,rows,bound):
        n = adr[0]
        before = run_caps(panel,current)[1][n]
        old = current[adr]
        current[adr] = min(old,bound)
        after = run_caps(panel,current)[1][n]
        actions.append((*adr,label,len(rows),sum(r.status in ('fit','ok') for r in rows),
                        *costs(rows),fmt(old),fmt(current[adr]),fmt(before),fmt(after),
                        percent(after,before)))

    initial = stage('A29')
    check(all(initial[n]==panel.limits[n] for n in RANKS),'changed initial cap')
    for adr,r in fitting.items():
        update(adr,'fit',[r],current[adr])
        update(adr,'mass-audit',[audits[adr]],current[adr])
    for method in ('common','direct','refine'):
        for adr in current:
            for menu in MENUS:
                r = calls[adr,menu].get(method)
                if r:
                    update(adr,menu+'-'+method,[r],minimum(current[adr],[r]))
        if method=='common':
            stage('common')
            check(current==choices['common'],'unmatched common trace')
    stage('combined')
    check(all(current[a]==min(choices['first'][a],choices['direct'][a]) for a in current),
          'unmatched route minimum')

    by_group = defaultdict(list)
    for a,(fit,rows,value) in parts.items():
        by_group[a[:-1]].append((fit,rows,value))
    check(tuple((a[0],a[-1]) for a in by_group)==WAVE,'changed positive selection')
    for adr,entries in by_group.items():
        fits = [f for f,rs,v in entries]
        probes = [r for f,rs,v in entries for r in rs]
        zero = sum(v==0 for f,rs,v in entries)
        value = sum(v for f,rs,v in entries)
        products,scans,slots,cpu = costs(probes)
        pieces.append((*adr,len(entries),zero,len(entries)-zero,
                       sum(r.value is None for r in probes),
                       sum(all(r.value is None for r in rs) for f,rs,v in entries),
                       products,scans,slots,costs(fits)[-1],cpu,value))
        update(adr,'positive-fit',fits,current[adr])
        update(adr,'positive',probes,value)
    stage('positive')
    arms,tails = summary(root,parts)
    branches = []
    for adr in by_group:
        roots = [k for k in parts if k[:-1]==adr]
        selected = {k:v for k,v in arms.items() if k[:-2]==adr}
        fits = [f for f,r in selected.values()]
        probes = [r for f,r in selected.values()]
        before = sum(parts[k][-1] for k in roots)
        after = sum(tails[k] for k in roots)
        products,scans,slots,cpu = costs(probes)
        count = len(selected)//2
        branches.append((*adr,len(roots),sum(parts[k][-1]>0 for k in roots),count,len(roots)+count,
                         max((len(k[-1]) for k in selected),default=0),
                         sum(not tails[k] for k in roots),sum(r.value is None for r in probes),
                         products,scans,slots,costs(fits)[-1],cpu,before,after))
        if selected:
            update(adr,'split-fit',fits,current[adr])
            update(adr,'split',probes,after)
    stage('split')
    extras,recovered = improve(root,parts,arms,tails)
    for adr in by_group:
        rows = [r for k,r in extras.items() if k[:-2]==adr]
        if rows:
            update(adr,'terminal',rows,sum(v for k,v in recovered.items() if k[:-1]==adr))
    best = stage('terminal')
    final = panel.limits.copy()
    final.update(best)
    child = snapshots['terminal']
    check(sum(final.values())==stages[-1][-1],'wrong global upper')

    grouped = [(*a,len(g.poly),g.mass,*(choices[k][a] for k in ('common','direct','first')),
                history['combined'][a],history['positive'][a],current[a])
               for a,g in identifiers.items()]
    children = [(n,*panel.keys[n],x[-1],m,panel.initial[x],
                 *(snapshots[k][x] for k in ('common','combined','positive')),child[x])
                for n in RANKS for x,(m,s,t) in panel.children[n].items()]
    limits = [(n,*panel.keys[n],panel.limits[n],v) for n,v in final.items()]
    ids = sorted((n for n in final if final[n]),key=lambda n:(-final[n],panel.keys[n]))
    order = {n:j for j,n in enumerate(ids,1)}
    domains = [(order[n],n,int(r['box']),int(r['piece']),r['parent'],r['path'],int(r['arithmetic']))
               for r in panel.domains if (n:=int(r['rank'])) in order]
    priorities = []
    total = sum(final.values())
    cumulative = 0
    for n in ids[:32]:
        cumulative += final[n]
        priorities.append((order[n],n,*panel.keys[n],sum(r[1]==n for r in domains),
                           percent(total-final[n],total),percent(total-cumulative,total),final[n]))
    fits = [licences(root,'',list(fitting.values())),
            licences(root,'leaf-',[f for f,rs,v in parts.values()]),
            licences(root,'branch-',[f for f,r in arms.values()])]
    for name,h,rows in [('limits',LIMITS,limits),('domains',DOMAINS,sorted(domains)),
                        ('d10-groups',GROUP,grouped),('d10-pieces',PIECES,pieces),
                        ('d10-branches',BRANCH,branches),
                        ('d10-licences',FIT,fits),('d10-priorities',PRIORITY,priorities),
                        ('d10-actions',ACTION,actions),('d10-stages',STAGE,stages),
                        ('d10-children',CHILD,children),('d10-match',MATCH,match(panel,calls))]:
        dest = Results(root/(name+'.tsv'),h,replay)
        for row in rows:
            dest.add(row)
        dest.finish()
    print('Price cap',fmt(stages[0][-1]),'to',fmt(total),len(ids),'parents',len(domains),'children')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check)
