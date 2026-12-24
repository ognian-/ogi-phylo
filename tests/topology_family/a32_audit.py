"""Reconcile branch addresses, active rows, dates and costs without a numerical solver."""
from collections import Counter, defaultdict
from dataclasses import dataclass

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a28_reprice import key
from a30_read import aligned
from a31_audit import audit, reconcile
from a31_frontier import NEXT, SEED, POINT, TIMES
from a32_join import A31, LIFTS, TRANSFER, lift, incoming, PROBE, JOIN
from a32_frontier import BUDGET, RANKS, BANK, OLD, INITIAL, OFFER, RESULT, CUT, QUARTET

INTEGER = ('cohort rank box piece path restored prices inherited transfers visits nodes pivots '
           'splits closed unresolved terminal offers probes tested conflicts joins support quartet '
           'setup_ns search_ns join_ns separation_ns complete')


def row(q,label='body'):
    return tuple(parse_terms(q[label]).items()),int(q['rhs'])


@dataclass
class State:
    bank:list
    pending:list
    last:dict
    stats:Counter
    summary:tuple


def source(root,data):
    caps,domains = incoming(data)
    keys = {int(r['rank']):key(r) for r in caps}
    old = audit(data/A31,data,keys,NEXT,'extension')
    transfer = {}
    saved = records(root/'d10-transfer.tsv',TRANSFER.split())
    for r,s in zip((u for u in caps if int(u['effective'])),saved,strict=True):
        n = int(r['rank'])
        aligned(s,'rank box piece path',(n,*keys[n]))
        bank = []
        for g in LIFTS:
            site = g[-1]
            check(0<=int(s[f'free_{site}'])<=int(s[f'blocking_{site}']),'bad blocker count')
            if not int(s[f'free_{site}']):
                bank.append(lift(*g))
        transfer[n] = bank
    return keys,old,transfer


def stage(root,data,cohort,sources,parents=None):
    keys,old,transfer = sources
    folder = root/cohort
    total,grant,last = BUDGET[cohort]

    def rows(name,header):
        return iter(records(folder/(name+'.tsv'),header.split()))

    prices = rows('prices',SEED)
    points = rows('points',POINT)
    initial = rows('initial',INITIAL)
    bank_rows = rows('bank',BANK)
    records_by_type = {}
    for kind,name,columns,label in (('support','support',CUT,'body'),
                                    ('quartet','quartets','rank wave '+QUARTET,'terms'),
                                    ('join','joined',JOIN,'body')):
        table = records_by_type[kind] = defaultdict(list)
        for q in rows(name,columns):
            table[int(q['rank']),int(q['wave'])].append(row(q,label))
    probes = rows('probes',PROBE)
    offers = defaultdict(dict)
    visits = defaultdict(list)
    for r in rows('visits',RESULT):
        visits[int(r['rank'])].append(r)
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
    for n in RANKS[cohort]:
        stats = Counter()
        base = parents[n] if parents else old[n] if n in OLD else None
        pending = base.pending.copy() if base else ['0']
        prev = base.last if base else None
        if parents:
            saved = base.stats['prior']+base.stats['spent']
        else:
            saved = sum(int(t['spent']) for t in base.visits) if base else 0
        start = len(pending)
        stats['prior'] = saved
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
        accept('transfer',0,transfer[n])
        sig = (n,*keys[n],saved,0 if not prev else int(prev['total_closed']),start,
               0 if not prev else int(prev['point']),stats['inherited'],stats['transfer'])
        aligned(next(initial),INITIAL,sig)
        stats['setup_ns'] = charges.pop((n,0,'setup'))
        for wave in range(1,last+1):
            required = prev is not None and int(prev['point'])
            if required:
                q = offers[n].pop(wave)
                x = parse_terms(q['physical'])
                z = next(probes)
                aligned(z,'rank wave',(n,wave))
                check(0<=int(z['lifted'])<=int(z['conflicts'])<=int(z['tested'])<=int(z['trials'])
                      and 0<=int(z['refused'])<=int(z['eligible']),'invalid probe')
                stats.update(offers=1,probes=int(z['trials']),tested=int(z['tested']),
                             conflicts=int(z['conflicts']))
                stats['join_ns'] += charges.pop((n,wave,'join'))
                stats['separation_ns'] += charges.pop((n,wave,'separate'))
                begin = len(bank)
                count = 0
                for source in ('join','support','quartet'):
                    cuts = records_by_type[source].pop((n,wave),[])
                    check(all(sum(x.get(i,0)*v for i,v in b)<h for b,h in cuts),
                          'nonseparating row')
                    if source=='join':
                        check(len(cuts)==int(z['lifted']),'unrecorded join')
                    count += len(cuts)
                    accept(source,wave,cuts)
                check((count,len(bank)-begin)==(int(q['rows']),int(q['added'])),'wrong offers')
                if len(bank)==begin and not any(sum(x.get(i,0)*v for i,v in b)<h for b,h in bank):
                    break
            r = visits[n][wave-1]
            check(int(r['wave'])==wave and key(r)==keys[n] and int(r['rows'])==len(bank)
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
        summary = (cohort,n,*keys[n],start,saved,stats['inherited'],stats['transfer'],
                   *(stats[k] for k in ('visits','spent','pivots','splits','closed')),
                   len(pending),int(prev['point']),
                   *(stats[k] for k in ('offers','probes','tested','conflicts','join','support','quartet',
                                        'setup_ns','search_ns','join_ns','separation_ns')),int(not pending))
        results[n] = State(bank,pending,prev,stats,summary)
    check(not offers and not visits and not charges and not any(records_by_type.values()) and
          all(next(x,None) is None for x in (prices,points,initial,bank_rows,probes)),'unused proofs')
    return results


def all_visits(root,data):
    sources = source(root,data)
    first = {n:s for name in RANKS if name!='carry' for n,s in stage(root,data,name,sources).items()}
    extra = stage(root,data,'carry',sources,first)
    return first,extra
