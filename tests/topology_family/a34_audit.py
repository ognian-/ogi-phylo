"""Reconcile signed addresses, row banks, topology covers, queue visits and work."""
from collections import Counter, defaultdict
from a33_audit import State

from a19_repack import check, records, parse
from a19_repack_rows import parse_terms
from a28_reprice import key
from a30_read import aligned
from a31_audit import reconcile
from a32_audit import row
from a34_data import A33, incoming, saved
from a34_display import TESTS, WITNESS, actual, row as condition
from a34_frontier import (RANKS,ALL,transfers,BUDGET,INITIAL,BANK,OFFER,RESULT,TIMES,POINT,SEED,
                          CUT,QUARTET,WORK,PROBE,GROW,JOIN)

INTEGER = ('cohort rank box piece path restored prices inherited transfers visits nodes pivots '
           'splits closed unresolved terminal offers seeds growth_tests growth_hits grow '
           'probes tested conflicts joins support quartet injected display setup_ns search_ns grow_ns join_ns '
           'separation_ns complete')


def stage(root,data,cohort):
    caps,_ = incoming(data)
    keys = {int(r['rank']):key(r) for r in caps}
    transfer = transfers(root,data,cohort)
    folder = root/cohort

    def rows(name,header):
        return iter(records(folder/(name+'.tsv'),header.split()))

    prices = rows('prices',SEED)
    points = rows('points',POINT)
    initial = rows('initial',INITIAL)
    bank_rows = rows('bank',BANK)
    records_by_type = {}
    for kind,name,columns,label in (('support','support',CUT,'body'),
                                    ('quartet','quartets','rank wave '+QUARTET,'terms'),
                                    ('join','joined',JOIN,'body'),('grow','grown',GROW,'row')):
        table = records_by_type[kind] = defaultdict(list)
        for q in rows(name,columns):
            if kind=='grow':
                body = tuple(parse_terms(q[label]).items())
                rhs = int(q['bound'])
                check(all(z==1 for i,z in body) and rhs==int(q['cells'])-1-int(q['floor'])
                      and rhs>int(q['paid']) and q['cases'] in ('one','two','three','union'),
                      'unlicensed projection')
                value = body,rhs
            else:
                value = row(q,label)
            table[int(q['rank']),int(q['wave'])].append(value)
    templates = list(records(data/A33/'d10-display.tsv'))
    tests = rows('tests',TESTS)
    stamp = rows('displays',WITNESS)
    added = records_by_type['display'] = defaultdict(list)
    for r in stamp:
        n,w = int(r['rank']),int(r['wave'])
        k = int(r['recipe'])
        check((w==0)==(k>0) and r['source']==('display' if w else 'injected') and
              0<=k<=len(templates),'unlicensed display lift')
        value = condition(int(r['site']),int(r['lower']),int(r['floor']),parse(r['marks']))
        check(value==row(r),'altered complement row')
        added[n,w].append((k,value) if not w else value)
    probes,work = rows('probes',PROBE),rows('work',WORK)
    offers = defaultdict(dict)
    visits = defaultdict(list)
    for r in rows('visits',RESULT):
        n = int(r['rank'])
        check(key(r)==keys[n],'wrong address')
        visits[n].append(r)
    for r in rows('offers',OFFER):
        n,w = int(r['rank']),int(r['wave'])
        check(w not in offers[n],'repeated offer')
        offers[n][w] = r
    charges = {}
    for r in rows('times',TIMES):
        z = int(r['rank']),int(r['wave']),r['phase']
        check(z not in charges and min(int(r[k]) for k in ('cpu_ns','wall_ns'))>0,'unpaid visit')
        charges[z] = int(r['cpu_ns'])
    results = {}
    for n in ALL[cohort]:
        total,grant,last = BUDGET[n]
        stats = Counter()
        base = saved(data).get(n)
        pending = base.pending.copy() if base else ['0']
        prev = base.last if base else None
        prior = base.stats['prior']+base.stats['spent'] if base else 0
        start = len(pending)
        stats['prior'] = prior
        bank = []

        def accept(source,wave,cuts):
            for cut in cuts:
                if cut not in bank:
                    q = next(bank_rows)
                    aligned(q,'rank wave source',(n,wave,source))
                    check(cut==row(q),'misapplied return')
                    bank.append(cut)
                    stats[source] += 1

        accept('inherited',0,base.bank if base else [])
        for label,cut in transfer[n]:
            accept(label,0,[cut])
        offered = dict(added.pop((n,0),[]))
        for k,r in enumerate(templates,1):
            t = next(tests)
            aligned(t,'rank recipe donor site requested',(n,k,r['rank'],r['site'],len(parse(r['condition']))))
            check(0<=int(t['free'])<=int(t['requested']) and
                  t['status'] in ('installed','unary','unavailable','crossing','unchanged'),
                  'unpaid display trial')
            if t['status']=='installed':
                cut = offered.pop(k)
                body,h = cut
                check(h==int(t['floor']) and int(t['free'])==len(body)-1 and
                      body[-1]==(int(t['site']),1) and len(body)>=3 and
                      all(v==h-int(t['lower']) and -i in parse(r['condition']) for i,v in body[:-1]),
                      'wrong display witness')
                accept('injected',0,[cut])
            else:
                check(int(r['rank'])!=n,'skipped original display witness')
        check(not offered,'unused display transfers')
        extra = len(bank)-stats['inherited']
        sig = (n,*keys[n],prior,0 if not prev else int(prev['total_closed']),start,
               0 if not prev else int(prev['point']),stats['inherited'],extra)
        aligned(next(initial),INITIAL,sig)
        stats['setup_ns'] = charges.pop((n,0,'setup'))
        for wave in range(1,last+1):
            required = prev is not None and int(prev['point'])
            if required:
                q = offers[n].pop(wave)
                x = parse_terms(q['physical'])
                pos = parse(q['displays'])
                z,w = next(probes),next(work)
                aligned(z,'rank wave',(n,wave))
                aligned(w,'rank wave',(n,wave))
                check(0<=int(z['lifted'])<=int(z['conflicts'])<=int(z['tested'])<=int(z['trials'])
                      and 0<=int(z['refused'])<=int(z['eligible']),'invalid probe')
                seeds = int(w['seeds'])
                check(seeds==int(z['eligible']) and int(w['joined'])==seeds*(seeds-1)//2 and
                      int(w['columns'])==180 and 0<=int(w['retained'])<=int(w['discovered']) and
                      int(w['trials'])==177*seeds+176*int(w['first'])+175*int(w['second']) and
                      int(w['final'])==(len(x)-3)*int(w['second']),'wrong packed work')
                stats.update(offers=1,probes=int(z['trials']),tested=int(z['tested']),
                             conflicts=int(z['conflicts']),seeds=seeds,growth_tests=int(w['trials']),
                             growth_hits=int(w['discovered']))
                stats['grow_ns'] += charges.pop((n,wave,'grow'))
                stats['join_ns'] += charges.pop((n,wave,'join'))
                stats['separation_ns'] += charges.pop((n,wave,'separate'))
                begin = len(bank)
                count = 0
                for source in ('grow','join','support','quartet','display'):
                    cuts = records_by_type[source].pop((n,wave),[])
                    check(all(actual(c,x,pos)<c[1] for c in cuts),
                          'nonseparating row')
                    if source=='join':
                        check(len(cuts)==int(z['lifted']),'unrecorded join')
                    if source=='grow':
                        check(len(cuts)==int(w['retained']),'unrecorded projection')
                    if n==952 and wave==1 and source=='quartet':
                        check(cuts==[row(r) for r in records(data/A33/'d10-terminal.tsv')],
                              'wrong carried quartets')
                    count += len(cuts)
                    accept(source,wave,cuts)
                check((count,len(bank)-begin)==(int(q['rows']),int(q['added'])),'wrong offers')
                if len(bank)==begin and not any(actual(c,x,pos)<c[1] for c in bank):
                    break
            r = visits[n][wave-1]
            check(int(r['wave'])==wave and int(r['rows'])==len(bank)
                  and r['arm']==('carry' if prev else 'seed') and int(r['invalid'])==int(bool(required)),
                  'wrong wave')
            spent = int(r['spent'])
            limit = min(grant,total-stats['spent'])
            check(0<spent<=limit and (spent==limit or r['point']=='1' or r['open']=='0'),
                  'unaccounted branch budget')
            trail = [next(prices) for _ in range(spent)]
            reconcile(r,trail,pending,prev)
            if int(r['point']):
                pt = next(points)
                aligned(pt,POINT.removesuffix(' vector'),tuple(trail[-1].values())[:7])
            stats['search_ns'] += charges.pop((n,wave,'search'))
            stats.update({k:int(r[k]) for k in ('spent','pivots','closed','splits')})
            stats['visits'] += 1
            prev = r
            if not pending or stats['spent']==total:
                break
        check(not offers.pop(n,{}) and stats['visits']==len(visits.pop(n,[])) and prev and
              len(pending)==start+stats['splits']-stats['closed'],'unmatched search')
        summary = (cohort,n,*keys[n],start,prior,stats['inherited'],extra,
                   *(stats[k] for k in ('visits','spent','pivots','splits','closed')),
                   len(pending),int(prev['point']),
                   *(stats[k] for k in ('offers','seeds','growth_tests','growth_hits','grow','probes',
                                        'tested','conflicts','join','support','quartet','injected',
                                        'display','setup_ns',
                                        'search_ns','grow_ns','join_ns','separation_ns')),int(not pending))
        results[n] = State(bank,pending,prev,stats,summary)
    check(not offers and not visits and not charges and not any(records_by_type.values()) and
          all(next(x,None) is None for x in (prices,points,initial,bank_rows,probes,work,tests)),'unused proofs')
    return results


def all_visits(root,data):
    return {n:s for name in RANKS for n,s in stage(root,data,name).items()}
