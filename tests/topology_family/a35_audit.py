"""Reconcile visits, terminal signatures and per-parent work without an LP solver."""
from collections import Counter,defaultdict

from a19_repack import check, records, parse
from a19_repack_rows import parse_terms
from a28_reprice import key
from a30_read import aligned
from a31_audit import reconcile
from a31_frontier import SEED, POINT
from a32_audit import row
from a34_display import actual, row as condition
from a35_data import PANEL,CARRY
from a35_colour import Study
from a35_integer import COLUMNS, TIME, BUDGET, WAVES, order

HEAD = ('rank box piece path replay seed installed carried visits nodes pivots splits strict boxes '
        'terminal offers proposals prior_colour colour grow join support quartet new_display '
        'seeds growth_tests pairs tested conflicts start_ns setup_ns search_ns grow_ns join_ns '
        'separate_ns complete')
CLOSE = 'rank box piece path branch terminal'


def run(root,data,states,previous):
    study = Study(root,data,None,'ledger')
    old = study.earlier()
    rows = {name:iter(records(root/(name+'.tsv'),fields.split())) for name,fields in COLUMNS.items()}
    bills = iter(records(root/'times.tsv',TIME.split()))
    prices = iter(records(root/'prices.tsv',SEED.split()))
    points = iter(records(root/'points.tsv',POINT.split()))
    extra = {}
    for kind in ('support','quartets','joined','grown','displays'):
        table = extra[kind] = defaultdict(list)
        for q in rows[kind]:
            n,w = int(q['rank']),int(q['wave'])
            if kind=='grown':
                value = tuple(parse_terms(q['row']).items()),int(q['bound'])
                check(all(z==1 for i,z in value[0]) and value[1]==int(q['cells'])-1-int(q['floor'])
                      and value[1]>int(q['paid']) and q['cases'] in ('one','two','three','union'),
                      'unlicensed growth')
            else:
                value = row(q,'terms' if kind=='quartets' else 'body')
            if kind=='displays':
                check(value==condition(int(q['site']),int(q['lower']),int(q['floor']),parse(q['marks']))
                      and q['source']=='display' and q['recipe']=='0','wrong lifted floor')
            if kind=='quartets':
                for _ in range(int(q['cases'])):
                    t = next(rows['cases'])
                    aligned(t,'rank wave hub i j',(n,w,q['hub'],q['i'],q['j']))
            table[n,w].append(value)
    stats = {}
    starts = iter(records(root/'seed-times.tsv'))
    for n,z in states.items():
        t = next(starts)
        check(key(t)==key(z.last) and int(t['rank'])==n,'wrong address')
        stats[n] = Counter(replay=63 if n in CARRY else 0,
                           seed=0 if n in CARRY else int(z.last['spent']),
                           installed=len(z.bank),carried=len(z.pending),start_ns=int(t['cpu_ns']))
    after = previous.copy()
    for n in order(previous):
        z,v = states[n],stats[n]
        bank = z.bank
        def add(source,cuts):
            for cut in cuts:
                if wave:
                    check(actual(cut,x,present)<cut[1],'unseparated offer')
                if cut not in bank:
                    r = next(rows['bank'])
                    aligned(r,'rank wave source',(n,wave,source))
                    check(cut==row(r),'wrong installed cut')
                    bank.append(cut)
                    z.labels.append(source)
                    v[source] += 1
        def pay(phase):
            r = next(bills)
            aligned(r,'rank wave phase',(n,wave,phase))
            check(int(r['cpu_ns'])>0,'unpaid search')
            v[phase+'_ns'] += int(r['cpu_ns'])
        wave = 0
        add('prior_colour',old)
        pay('setup')
        for wave in range(2,2+WAVES):
            if int(z.last['point']):
                r = next(rows['offers'])
                aligned(r,'rank wave',(n,wave))
                x = parse_terms(r['physical'])
                present = parse(r['displays'])
                start = len(bank)
                v['offers'] += 1
                colour = study.request('live',n,wave,x)
                add('colour',colour)
                count = len(colour)
                work,probe = next(rows['work']),next(rows['probes'])
                aligned(work,'rank wave',(n,wave))
                aligned(probe,'rank wave eligible',(n,wave,work['seeds']))
                v.update(seeds=int(work['seeds']),growth_tests=int(work['trials']),
                         pairs=int(probe['trials']),tested=int(probe['tested']),conflicts=int(probe['conflicts']))
                for field,kind in (('grow','grown'),('join','joined'),('support','support'),
                                   ('quartet','quartets'),('new_display','displays')):
                    more = extra[kind].pop((n,wave),[])
                    if field in ('grow','join'):
                        check(len(more)==int(work['retained'] if field=='grow' else probe['lifted']),
                              'wrong offer size')
                    add(field,more)
                    count += len(more)
                v['proposals'] += count
                check(int(r['rows'])==count and len(bank)-start==int(r['added']),'wrong offer')
                for phase in ('grow','join','separate'):
                    pay(phase)
                if start==len(bank):
                    break
            visit = next(rows['visits'])
            aligned(visit,'rank box piece path wave arm rows',(n,*key(z.last),wave,'carry',len(bank)))
            grant = BUDGET-v['nodes']
            amount = int(visit['spent'])
            trail = [next(prices) for _ in range(amount)]
            reconcile(visit,trail,z.pending,z.last)
            check(0<amount<=grant and (amount==grant or int(visit['point']) or not z.pending)
                  and visit['invalid']==visit['recheck'],'wrong grant')
            z.last = visit
            if int(visit['point']):
                aligned(next(points),POINT.removesuffix(' vector'),tuple(trail[-1].values())[:7])
            v.update(visits=1,nodes=amount,pivots=int(visit['pivots']),splits=int(visit['splits']),
                     strict=int(visit['closed']))
            pay('search')
            if not z.pending or v['nodes']==BUDGET:
                break
        if not z.pending:
            after[n] = 0
    check(not any(extra.values()) and all(next(it,None) is None for it in
          (*rows.values(),starts,bills,prices,points)),'unread search receipt')
    study.finish()
    summary,stacks = [],[]
    for n in PANEL:
        z,v = states[n],stats[n]
        v.update(boxes=len(z.pending),terminal=int(z.last['point']),complete=int(not z.pending))
        check(v['carried']+v['splits']-v['strict']==len(z.pending),'bad open balance')
        addr = n,*key(z.last)
        summary.append((*addr,*(v[k] for k in HEAD.split()[4:])))
        stacks.extend((*addr,b,int(i==len(z.pending)-1 and v['terminal'])) for i,b in enumerate(z.pending))
    return after,summary,stacks


def damage(root,states):
    """The light ledger must reject alterations to outstanding branch names and bills."""
    visit = next(records(root/'visits.tsv'))
    n = int(visit['rank'])
    raw = iter(records(root/'prices.tsv'))
    rows = [next(raw) for _ in range(int(visit['spent']))]
    parent = states[n]
    def rejects(line,trail):
        try:
            reconcile(line,trail,parent.pending.copy(),parent.last)
        except AssertionError:
            return 1
        raise AssertionError('accepted changed visit')
    tests = rejects(visit,rows[:-1])
    for key in ('rank','branch','path'):
        tests += rejects(visit,[dict(rows[0],**{key:'changed'}),*rows[1:]])
    for key in ('spent','pivots','closed','open','splits','carried','recheck','total_closed','pending'):
        tests += rejects(dict(visit,**{key:str(int(visit[key])+1)}),rows)
    return tests
