"""Six-block steering with a refundable projection and paid triple diversity."""
from collections import Counter
from copy import copy
from functools import lru_cache
from itertools import combinations
from pathlib import Path
from random import Random
from time import process_time_ns,perf_counter_ns
import sys

from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import encode,nodes,pair,productions,project,leaves
from u30_run import rows
from u30_suffix import trace,expand
from u30_walk import Engine
from u31_spr import regrafts
from u31_windows import Local
from u32_blocks import Screened
from u32_center import orient
from u32_check import move_set
from u32_support import support,signature
from u35_steer import LIMITS,BASE,PRICES,TIMES,elapsed
from u36_inputs import Frame,GROUPS

POLICIES = ('blind','refund','clade','rule','triple','mixed')
REPORT = ('group region arm ceiling trials work sunk reads score ties gain witness '
          'novel_rule correct')
DETAIL = BASE+' triple_reads unique_restrictions additions'
SUMMARY = ('group arm ceiling runs trials work sunk reads gains amount correct '
           'win_rule loss_rule win_refund loss_refund novel_rule')


def triple_list(x,y):
    for a in leaves(x):
        for b in leaves(y):
            for c in leaves(63^(x|y)):
                yield min(a,b),max(a,b),c


@lru_cache(maxsize=945)
def features(t):
    return tuple(k for _,a,b in productions(t) for k in triple_list(a,b))


def truth(t):
    """Use literal shared-clade depths independently of the grammar recurrence."""
    clades = [m for m,*_ in nodes(t)]
    counts = {a|b:sum(m&(a|b)==a|b for m in clades) for a,b in combinations(leaves(63),2)}
    for abc in combinations(leaves(63),3):
        v = sorted((counts[a|b],a,b) for a,b in combinations(abc,2))
        check(v[0][0]==v[1][0]<v[2][0],'triple unresolved')
        _,a,b = v[2]
        yield a,b,sum(abc)^a^b


def projection(r,seed,token):
    bits = sorted(Random(token+'/focus').sample(list(r.tips),6))
    mapping = {b:1<<j for j,b in enumerate(bits)}
    def restrict(t):
        def visit(v):
            return (mapping[v[0]],) if len(v)==1 else pair(visit(v[1]),visit(v[2]))
        return visit(project(t,(sum(bits),)))
    p = copy(r)
    p.size,p.all,p.quota = 6,63,6<<5
    p.tips = {mapping[b]:r.tips[b] for b in bits}
    p.start = restrict(seed)
    p.score = p.price(p.start)
    del p.lower
    return p,restrict,sum(bits)


def mixed(rule,triple,period=4):
    a,b = iter(rule),iter(triple)
    seen = set()
    for j in range(len(rule)):
        v = next(t for t in (b if (j+1)%period==0 else a) if t not in seen)
        seen.add(v)
        yield v


def trial(r,group,token,literal,results):
    cases,ends,prices,clocks = results
    key = group,r.name
    token += '/'+r.name
    cpu,wall = process_time_ns(),perf_counter_ns()
    e = Engine(r,False)
    _,state = e.execute('P')
    seed = e.boards['P'].best
    fan = sorted(regrafts(seed)-e.seen)
    Random(token+'/queue').shuffle(fan)
    clocks.append((*key,'P',0,*elapsed(cpu,wall)))
    cpu,wall = process_time_ns(),perf_counter_ns()
    p,restrict,mask = projection(r,seed,token)
    engine = Screened(p,p.score,216*p.quota)
    root, = engine.solve_center()
    lines,heads = trace([root])
    fee = engine.meter.total()+p.size
    clades,rules = support(lines,heads,64)
    clocks.append((*key,'projection',0,*elapsed(cpu,wall)))
    cpu,wall = process_time_ns(),perf_counter_ns()
    triples = Counter()
    additions = 0
    for (x,y),value in rules.items():
        for k in triple_list(x,y):
            triples[k] += value
            additions += 1
    clocks.append((*key,'triple-index',0,*elapsed(cpu,wall)))
    cpu,wall = process_time_ns(),perf_counter_ns()
    restricted = {t:restrict(t) for t in fan}
    clocks.append((*key,'restriction',0,*elapsed(cpu,wall)))
    keys = {
        'rule':lambda t:sum(rules[a,b] for m,a,b in productions(t)),
        'clade':lambda t:sum(clades[m] for m,a,b in productions(t) if m!=63),
        'triple':lambda t:sum(triples[k] for k in features(t))}
    queues = {'blind':fan,'refund':fan}
    ranks = {}
    for method,score in keys.items():
        cpu,wall = process_time_ns(),perf_counter_ns()
        ranks[method] = {t:score(restricted[t]) for t in fan}
        queues[method] = sorted(fan,key=ranks[method].__getitem__,reverse=True)
        clocks.append((*key,method+'-rank',0,*elapsed(cpu,wall)))
    cpu,wall = process_time_ns(),perf_counter_ns()
    queues['mixed'] = list(mixed(queues['rule'],queues['triple']))
    clocks.append((*key,'mixed-rank',0,*elapsed(cpu,wall)))
    visits = len(lines)+sum(z[3].count('/') for z in lines)+6
    cases.append((*key,state.score,encode(seed),e.meter.total(),len(fan),mask,p.size,fee-p.size,
                 p.score,root.cost,root.count,visits,len(fan)*4,len(fan)*5,signature(clades,rules),
                 len(fan)*20,len(set(restricted.values())),additions))
    for arm,reads in zip(POLICIES,(0,0,4,5,20,25),strict=True):
        cpu,wall = process_time_ns(),perf_counter_ns()
        queue = queues[arm]
        paid = {}
        value,witness,ties = state.score,seed,0
        setup = 0 if arm=='refund' else fee
        for limit in LIMITS:
            take = min(len(queue),limit+(fee-setup)//r.size)
            for t in queue[len(paid):take]:
                cost = paid[t] = r.price(t)
                if cost<value:
                    value,witness,ties = cost,t,0
                ties += cost==value
            clocks.append((*key,arm,limit,*elapsed(cpu,wall)))
            check(len(paid)==take and value==r.price(witness),'repeated price')
            unseen = len(paid.keys()-set(queues['rule'][:limit]))
            ends.append((*key,arm,limit,take,setup+take*r.size,take*r.size,reads*len(fan),value,
                         ties,state.score-value,encode(witness),unseen))
        prices.extend((*key,arm,i,encode(t),c,ranks['clade'][t],ranks['rule'][t],ranks['triple'][t])
                      for i,(t,c) in enumerate(paid.items(),1))

    # Offline labels play no part in selection.
    check(move_set(seed)-e.seen==set(fan),'different SPR candidates')
    ls = {t:p.price(t) for t in literal}
    opt = min(ls.values())
    winners = {t for t,v in ls.items() if v==opt}
    check(len(ls)==945 and len(winners)==root.count and opt==root.cost and
          winners=={orient(t,64) for t in expand(lines,heads,127)},'projection')
    check(clades==Counter(v[0] for t in winners for v in nodes(t))
          and rules==Counter((a,b) for t in winners for _,a,b in productions(t))
          and triples==Counter(k for t in winners for k in literal[t]),'frequency drift')
    for a,b,c in combinations(leaves(63),3):
        check(triples[a,b,c]+triples[a,c,b]+triples[b,c,a]==root.count,'triple support')


def run(frame,folder,dest,clock=True):
    frame.verify(folder)
    literal = {t:tuple(truth(t)) for t in catalogue(6)}
    check(len(literal)==945 and all(len(v)==20 and set(v)==set(features(t))
                                   for t,v in literal.items()),'triple mapping')
    cases,ends,prices,clocks = [],[],[],[]
    for group in GROUPS:
        for record in rows(folder/group/'inputs.tsv'):
            trial(Local(record),group,frame.label,literal,(cases,ends,prices,clocks))
    best = {(g,r['region']):int(r['optimum']) for g in GROUPS for r in rows(folder/g/'oracle.tsv')}
    report = [(*row,int(best[row[:2]]==row[8])) for row in ends]
    ref = {(g,name,arm,h):score for g,name,arm,h,_,_,_,_,score,*_ in ends}
    summary = []
    for group in ('all',*GROUPS):
        for arm in POLICIES:
            for h in LIMITS:
                block = [r for r in report if r[2:4]==(arm,h) and group in (r[0],'all')]
                def vs(other):
                    dif = [v[8]-ref[v[0],v[1],other,h] for v in block]
                    return sum(x<0 for x in dif),sum(x>0 for x in dif)
                summary.append((group,arm,h,len(block),*(sum(v[k] for v in block) for k in range(4,8)),
                    sum(v[10]>0 for v in block),sum(v[10] for v in block),sum(v[-1] for v in block),
                    *vs('rule'),*vs('refund'),sum(v[12] for v in block)))
    for book,header,body in [('projections',DETAIL,cases),('steering',REPORT,report),
                            ('prices',PRICES+' triple',prices),('queues',SUMMARY,summary)]:
        table(dest/f'u{frame.n}-{book}.tsv',header,body)
    if clock:
        table(dest/f'u{frame.n}-queue-time.tsv',TIMES,clocks)


if __name__=='__main__':
    run(Frame(None),*map(Path,sys.argv[1:]))
