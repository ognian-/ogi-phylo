"""Pay two projected sites to order physical d10 root-window regrafts."""
from collections import Counter
from copy import copy
from random import Random
from time import process_time_ns

from a19_repack import check, records
from a28_reprice import Results
from a13_response_junction import Fitch
from u29_region import PUB, encode, pair
from u30_window import Source, Window
from u31_spr import regrafts
from u31_windows import shuffle
from u32_check import move_set

FOCUS = (489,600)
LIMITS = (1,4,16,64)
PANEL = 20
WIDTH = 14
MATCH = 'arm target site states counts distance'
KEY = 'source trial start'
INPUT = KEY+' pin size blocks initial score candidates oracle ties audit'
RESULT = KEY+' arm budget reads work best gain hits optimum improving witness'
PRICE = KEY+' candidate topology score'
QUEUE = KEY+' arm ordinal candidate first second'
TIME = KEY+' arm screen_ns read_ns'
SUMMARY = 'source start arm budget trials reads work gains wins losses ties optimal hits varying'


def sources(data):
    founder, = (r for r in records(PUB/'benchmark-founders.tsv') if r['case']=='d10')
    cold, = (r for r in records(PUB/'R21-replay.tsv') if r['case']=='d10' and r['panel']=='cold')
    base = Source(data/founder['source'],int(founder['initial_TOTAL']))
    check(base.pin==founder['source_sha256']=='3d35f25a2ef63e50ccb9531292ef08f10320b853ed7e6ca14e6cb6894886bcf9',
          'wrong founder')
    path = data/'larch3-r21.e5SIe8JE/candidate/panels/public/cold/d10/solution/witness.pb'
    solution = Source(path,int(cold['tree']),base.identity)
    check(solution.pin==cold['witness_sha256']=='660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc'
          and solution.width==base.width==667 and len(solution.f.leaves)==298,'wrong R21 solution')
    return {'founder':base,'witness':solution}


def columns(base):
    return [*zip(*(format(bits,'0667x') for bits in base.f.leaves.values()),strict=True)]


def signature(col):
    groups = {}
    return tuple(groups.setdefault(x,len(groups)) for x in col)


def counts(col):
    return tuple(sorted(Counter(col).values(),reverse=True))


def select(base):
    alignment = columns(base)
    patterns = {i:signature(c) for i,c in enumerate(alignment,1)}
    profile = {i:counts(c) for i,c in enumerate(alignment,1)}
    seen = {patterns[i] for i in FOCUS}
    yield 'proof',FOCUS,(0,0)
    for k in range(1,5):
        pair,delta = [],[]
        for target in FOCUS:
            row = profile[target]
            pool = [(sum(abs(a-b) for a,b in zip(row,v,strict=True)),i)
                    for i,v in profile.items() if len(v)==len(row) and patterns[i] not in seen]
            d,i = min(pool)
            seen.add(patterns[i])
            pair.append(i)
            delta.append(d)
        yield 'match'+str(k),tuple(pair),tuple(delta)


def window(base,kind,k):
    # Expose blocks without consulting site states, proof pressures or prices.
    rng = Random(f'A35/{kind}/{k}/blocks')
    blocks = [base.tree]
    while len(blocks)<WIDTH:
        options = [v for v in blocks if len(v)>1]
        chosen = rng.choices(options,weights=[v[0].bit_count() for v in options])[0]
        blocks.remove(chosen)
        blocks.extend(chosen[1:])
    blocks.sort()
    ids = {x[0]:1<<j for j,x in enumerate(blocks)}
    def restrict(node):
        if node[0] in ids:
            return (ids[node[0]],)
        return pair(restrict(node[1]),restrict(node[2]))
    local = Window(base,base.tree[0],blocks,restrict(base.tree))
    check(local.price(local.start)==local.full(local.start)==base.score,'bad boundary')
    return local


def projection(r,sites):
    """Two boundary charges. Each block's fixed interior drops out of its ranking."""
    profile = (r.above,*r.tips.values())
    cols = [[(bits >> (4*(r.base.width-i)))&15 for bits in profile] for i in sites]
    p = copy(r)
    p.f = Fitch(cols)
    p.tips = {m:x for m,x in p.f.leaves.items() if m}
    p.offset = 0
    p.above = p.f.leaves[0]
    return p


def oracle(r,start,seed):
    pool = regrafts(start)
    check(pool==move_set(start),'SPR neighbourhood mismatch')
    moves = sorted(pool)
    Random(seed).shuffle(moves)
    alt = copy(r)
    alt.compact()
    actual = [r.price(t) for t in (start,*moves)]
    check(actual==[alt.price(t) for t in (start,*moves)] and actual[0]==r.full(start),
          'changed physical score')
    return moves,actual[0],actual[1:]


def run(root,data,mode):
    if mode=='ledger':
        return audit(root)
    checking = mode=='check'
    def sheet(name,head):
        return Results(root/(name+'.tsv'),head,checking)
    matches = sheet('d10-match',MATCH)
    inputs = sheet('d10-windows',INPUT)
    prices = sheet('steer-prices',PRICE)
    queues = sheet('steer-order',QUEUE)
    output = sheet('steer-result',RESULT)
    costs = None if checking else sheet('steer-times',TIME)
    values = sources(data)
    plans = list(select(values['founder']))
    for arm,pair,delta in plans:
        for i,j,d in zip(FOCUS,pair,delta,strict=True):
            c = counts(columns(values['founder'])[j-1])
            matches.add((arm,i,j,len(c),','.join(map(str,c)),d))
    for label,base in values.items():
        check(list(select(base))==plans,'different physical alignment')
        seen = set()
        k = 0
        while len(seen)<PANEL:
            k += 1
            r = window(base,label,k)
            blocks = ','.join(format(t[0],'x') for t in r.blocks)
            if blocks in seen:
                continue
            seen.add(blocks)
            for tag,start in [('native',r.start),('shuffle',shuffle(WIDTH,f'A35/{label}/{k}/mix'))]:
                key = label,k,tag
                moves,initial,actual = oracle(r,start,f'A35/{label}/{k}/{tag}/order')
                target = min(initial,min(actual))
                for i,(t,z) in enumerate(zip(moves,actual,strict=True)):
                    prices.add((*key,i,encode(t),z))
                verified = set()
                for arm,pair,_ in [*plans,('blind',(),()),('refund',(),())]:
                    tick = process_time_ns()
                    if pair:
                        a,b = (projection(r,[j]) for j in pair)
                        raw = [(a.price(t),b.price(t)) for t in moves]
                        order = sorted(range(len(moves)),key=lambda i:sum(raw[i]))
                    else:
                        order = list(range(len(moves)))
                    screen = process_time_ns()-tick
                    for j,i in enumerate(order):
                        queues.add((*key,arm,j,i,*(raw[i] if pair else ('-','-'))))
                    tick = process_time_ns()
                    old = 0
                    bill = 2*len(moves)
                    reads = []
                    for budget in LIMITS:
                        count = budget+(bill//667 if arm=='refund' else 0)
                        reads.extend(r.price(moves[i]) for i in order[old:count])
                        old = count
                    paid = process_time_ns()-tick
                    if costs:
                        costs.add((*key,arm,screen,paid))
                    check(reads==[actual[i] for i in order[:count]],'bad paid score')
                    for budget in LIMITS:
                        q = budget+(bill//667 if arm=='refund' else 0)
                        work = WIDTH*(667*q+(bill if pair else 0))
                        subset = reads[:q]
                        best = min(initial,min(subset))
                        witness = -1 if best==initial else order[subset.index(best)]
                        if witness>=0 and witness not in verified:
                            check(best==r.full(moves[witness]),'failed graft recount')
                            verified.add(witness)
                        output.add((*key,arm,budget,q,work,best,initial-best,subset.count(target),
                                    int(best==target),sum(v<initial for v in subset),witness))
                inputs.add((*key,base.pin,WIDTH,blocks,encode(start),initial,len(moves),target,
                            actual.count(target),len(verified)))
        print('physical',label,len(seen),k,flush=True)
    for t in (inputs,prices,matches,queues,output,costs):
        if t:
            t.finish()
    return audit(root,checking)


def audit(root,checking=True):
    """Recover every paid prefix from the matched arms and shared full readout."""
    inputs = list(records(root/'d10-windows.tsv',INPUT.split()))
    prices = iter(records(root/'steer-prices.tsv',PRICE.split()))
    queues = iter(records(root/'steer-order.tsv',QUEUE.split()))
    costs = iter(records(root/'steer-times.tsv',TIME.split()))
    output = Results(root/'steer-result.tsv',RESULT,True)
    arms = ('proof','match1','match2','match3','match4','blind','refund')
    stats = {}
    check(len(inputs)==4*PANEL and len({tuple(r[k] for k in KEY.split()) for r in inputs})==len(inputs),
          'wrong physical sample')
    for r in inputs:
        key = tuple(r[k] for k in KEY.split())
        def take(it,*rest):
            q = next(it)
            check(tuple(q.values())[:3+len(rest)]==(*key,*map(str,rest)),'physical address mismatch')
            return q
        n = int(r['candidates'])
        actual = [int(take(prices,i)['score']) for i in range(n)]
        initial = int(r['score'])
        target = min(initial,min(actual))
        check(int(r['oracle'])==target and int(r['ties'])==actual.count(target) and
              len(r['blocks'].split(','))==int(r['size'])==WIDTH,'bad physical reference')
        verified = set()
        gains = {}
        for arm in arms:
            fee = take(costs,arm)
            check(min(int(fee[t]) for t in ('screen_ns','read_ns'))>0,'unpaid physical test')
            rows = [take(queues,arm,j) for j in range(n)]
            guided = arm in arms[:5]
            order = [int(z['candidate']) for z in rows]
            fees = {i:int(z['first'])+int(z['second']) for i,z in zip(order,rows,strict=True) if guided}
            check(order==sorted(range(n),key=lambda i:fees.get(i,0)),'wrong steering permutation')
            for budget in LIMITS:
                reads = budget+(2*n//667 if arm=='refund' else 0)
                work = WIDTH*(667*reads+(2*n if guided else 0))
                subset = [actual[i] for i in order[:reads]]
                best = min(initial,min(subset))
                witness = -1 if best==initial else order[subset.index(best)]
                if witness>=0:
                    verified.add(witness)
                gain = initial-best
                hits = subset.count(target)
                output.add((*key,arm,budget,reads,work,best,gain,hits,int(best==target),
                            sum(v<initial for v in subset),witness))
                if arm=='proof':
                    gains[budget] = gain
                diff = gains[budget]-gain
                for source,start in ((key[0],key[2]),('all','all')):
                    z = stats.setdefault((source,start,arm,budget),Counter())
                    z.update(trials=1,reads=reads,work=work,gains=gain,wins=int(diff>0),
                             losses=int(diff<0),ties=int(diff==0),optimal=int(best==target),hits=hits,
                             varying=int(len(set(fees.values()))>1))
        check(len(verified)==int(r['audit']),'wrong witness count')
    check(all(next(it,None) is None for it in (prices,queues,costs)),'extra trial')
    output.finish()
    dst = Results(root/'d10-steer.tsv',SUMMARY,checking)
    for key,v in stats.items():
        dst.add((*key,*(v[k] for k in SUMMARY.split()[4:])))
    dst.finish()
    return stats
