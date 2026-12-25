"""Reissue A34 displays including site 156, then replay each carried branch."""
from collections import defaultdict
from dataclasses import dataclass
from time import process_time_ns

from a19_repack import check, records, parse
from a19_repack_rows import terms, parse_terms
from a27_events import coupling
from a27_soft import strengthen, Layers
from a28_cut_branch import Memory, stream
from a28_reprice import Results, key
from a28_tight import verify_rows
from a30_read import aligned
from a31_audit import reconcile
from a31_frontier import model, SEED, POINT
from a31_grid import compatible
from a33_data import transferred
from a33_grow import charge
from a34_data import A33, FIVE
from a34_display import row, checked, translate
from a34_price import transferable
from a34_projection import components
from a35_data import PANEL,CARRY,A34,incoming,history
from u29_exchange import A28
from u30_frontier import Cover, RESULT

ADDRESS = 'rank box piece path'
STAMP = ADDRESS+' cpu_ns'
BANK = ADDRESS+' source body rhs'
TEST = ADDRESS+' recipe donor site requested free status lower floor'
START = ADDRESS+' prior nodes pivots splits strict boxes terminal rows new156'


@dataclass
class State:
    bank:list
    labels:list
    pending:list
    last:dict
    model:tuple=None
    cover:object=None


def recipes(data):
    pool = [(int(r['rank']),int(r['site']),parse(r['condition'])) for r in
            records(data/A33/'d10-display.tsv')]
    entry, = (r for r in records(data/A34/'d10-display.tsv') if r['source']=='display')
    check((entry['rank'],entry['site'],entry['lower'],entry['floor'])==('1327','156','1','3'),
          'wrong extra display')
    return pool+[(1327,156,parse(entry['marks']))]


def transferred_rows(data):
    extra = transferable(data/A34)
    check(len(extra)==4,'changed inherited rows')
    return [('five',FIVE),*(('growth',v) for v in extra[:-1]),('component',extra[-1])]


def verify_extras(bank,extra):
    for label,(body,h) in extra:
        sites = tuple(i for i,v in body)
        check(all(v==1 for i,v in body),'unexpected global weights')
        need = charge(bank,sites)
        if label=='component':
            check(components(set(bank.proof.values(sites)),[])==2,'connected parent witness')
            need += 1
        check(h==need,'wrong global projection')


def make(base,n,soft,s,tests,install):
    tr = recipes(base)
    ix = {i:j for j,i in enumerate(s.b.copies)}
    p,events = verify_rows(s)
    other,count = coupling(s)
    check(count==events and other.bounds==p.bounds and other.bits==p.bits and
          other.rows==p.rows,'different event coupling')
    u = s.c.need
    strengthen(p,soft,s.b,u)
    floors = soft.evaluate(u)
    for recipe,(donor,i,marks) in enumerate(tr,1):
        more = marks-u
        lo = floors[ix[i]]-s.b.proof.floor[i]
        h = '-'
        if not compatible(u,marks):
            status = 'crossing'
        elif not more<=p.bits.keys():
            status = 'unavailable'
        elif len(more)<2:
            status = 'unary'
        else:
            h = soft.evaluate(u|marks)[ix[i]]-s.b.proof.floor[i]
            status = 'installed' if h>lo else 'unchanged'
        tests.add((n,*s.k,recipe,donor,i,len(marks),len(more),status,lo,h))
        if status=='installed':
            cut = row(i,lo,h,more)
            checked(p,ix,u,cut,soft,s.b)
            install('site156' if i==156 else 'display',cut)
    return p,ix


def build(root,data,mode):
    limits,_ = incoming(data)
    keys = {int(r['rank']):key(r) for r in limits}
    saved = history(data)
    ledger,fit = mode=='ledger',mode=='fit'
    names = ('seed-prices','seed-points','seed-tests','seed-times','seed-visits')
    def file(tag): return root/(tag+'.tsv')
    bank_rows = Results(file('seed-bank'),BANK,not fit)
    summary = Results(file('d10-starts'),START,not fit)
    if not ledger:
        s = model(data)
        soft = Layers(297,{i:s.b.proof.cols[i-1] for i in s.b.copies})
        prior = Memory(data/A28/'cuts/first/memory.tsv',None)
        verify_extras(s.b,transferred_rows(data))
        old = defaultdict(list)
        for q in records(data/A34/'reserve/prices.tsv',SEED.split()):
            old[int(q['rank'])].append(q)
        tests = Results(file(names[2]),TEST,not fit)
    else:
        tests = iter(records(file(names[2]),TEST.split()))
    if fit:
        times = Results(file(names[3]),STAMP,False)
        visits = Results(file(names[4]),RESULT,False)
    else:
        times = iter(records(file(names[3]),STAMP.split()))
        visits = iter(records(file(names[4]),RESULT.split()))
    prices,points = [stream(file(tag),schema,fit) for tag,schema in zip(names,(SEED,POINT))]
    paid = transferred(data)
    states = {}
    for n in PANEL:
        tick = process_time_ns()
        addr = n,*keys[n]
        bank,labels = [],[]
        def install(tag,cut):
            if cut not in bank:
                bank.append(cut)
                labels.append(tag)
                bank_rows.add((*addr,tag,terms(dict(cut[0])),cut[1]))
        for source,value in paid[n]+transferred_rows(data):
            install(source,value)
        if ledger:
            for j,(donor,i,marks) in enumerate(recipes(data),1):
                q = next(tests)
                aligned(q,ADDRESS+' recipe donor site requested',(*addr,j,donor,i,len(marks)))
                status = q['status']
                check(status in ('crossing','unavailable','unary','installed','unchanged'),
                      'bad display status')
                if status=='installed':
                    tag = 'site156' if i==156 else 'display'
                    # Recover the exact free marks from the paid body.
                    candidates = [r for r in records(file('seed-bank')) if int(r['rank'])==n
                                  and r['source']==tag and r['body'].endswith(','+str(i)+'=1')]
                    matches = [r for r in candidates if all(-k in marks for k in parse_terms(r['body']) if k<0)]
                    r, = matches
                    free = frozenset(-k for k in parse_terms(r['body']) if k<0)
                    check(len(free)==int(q['free']),'bad free marks')
                    install(tag,row(i,int(q['lower']),int(q['floor']),free))
        else:
            s.setup(n)
            check(s.k==keys[n],'wrong parent')
            p,ix = make(data,n,soft,s,tests,install)
            cover = Cover(p)
        count = len(bank)-labels.count('site156') if n in CARRY else len(bank)
        if n in CARRY:
            before = saved[n]
            check(bank[:count]==before.bank,'carried rows changed')
        if not ledger:
            for cut in bank[:count]:
                p.rows.append(translate(p,ix,s.c.need,cut))
            if n in CARRY:
                trail = iter(old[n])
                raw = cover.visit(s,p,prior,n,1,'seed',count,False,trail,iter(()),63)
                check(tuple(map(str,raw))==tuple(before.last.values()) and next(trail,None) is None
                      and [b for b,box in cover.stack]==before.pending,'lost prior price')
                for cut in bank[count:]:
                    p.rows.append(translate(p,ix,s.c.need,cut))
            else:
                raw = cover.visit(s,p,prior,n,1,'seed',count,fit,prices,points,63)
        if n in CARRY:
            last = before.last
            pending = before.pending.copy()
        else:
            if fit:
                visits.add(raw)
                last = dict(zip(RESULT.split(),map(str,raw),strict=True))
            else:
                last = next(visits)
            check(key(last)==keys[n] and int(last['rank'])==n and int(last['rows'])==len(bank)
                  and (int(last['spent'])==63 or int(last['point']) or int(last['complete'])),
                  'incomplete fresh pass')
            if ledger:
                pending = ['0']
                trail = [next(prices) for _ in range(int(last['spent']))]
                reconcile(last,trail,pending,None)
                if int(last['point']):
                    aligned(next(points),POINT.removesuffix(' vector'),tuple(trail[-1].values())[:7])
            else:
                check(tuple(map(str,raw))==tuple(last.values()),'different fresh visit')
                pending = [b for b,box in cover.stack]
        z = State(bank,labels,pending,last)
        if not ledger:
            p.frame = s
            z.cover = cover
            z.model = (p,cover.stack,s.c.need,s.c.ban,s.b)
        states[n] = z
        summary.add((*addr,int(n in CARRY),*(last[k] for k in ('spent','pivots','splits','closed')),
                     len(pending),last['point'],len(bank),labels.count('site156')))
        if fit:
            times.add((*addr,process_time_ns()-tick))
        else:
            t = next(times)
            aligned(t,ADDRESS,addr)
            check(int(t['cpu_ns'])>0,'unpaid start')
    for sheet in (summary,bank_rows):
        sheet.finish()
    if ledger:
        check(next(tests,None) is None,'unread display test')
    else:
        tests.finish()
    if fit:
        times.finish()
        visits.finish()
    else:
        check(all(next(it,None) is None for it in (prices,points,times,visits)),'unused seed')
    print('seeded',[(n,len(z.pending),len(z.bank),z.labels.count('site156')) for n,z in states.items()],flush=True)
    return states
