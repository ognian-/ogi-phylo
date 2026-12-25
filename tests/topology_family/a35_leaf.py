"""Expose each tip explicitly when the 14-block screens are all constant."""
from collections import Counter
from random import Random
from time import process_time_ns

from a19_repack import check, records
from a28_reprice import Results
from a30_read import aligned
from a35_steer import sources, select, LIMITS
from u29_region import combine, nodes, pair

KEY = 'source tip'
TIP = KEY+' reduced native original scatter oracle ties witnesses'
SCORE = KEY+' edge score changes'
TRIAL = KEY+' start arm budget reads work best gain hits optimum improving witness'
TIME = KEY+' start arm screen_ns read_ns'
SUMMARY = 'source start arm budget trials varying reads work gains wins losses ties optimal hits'
N = 591


def remove(tree,tip):
    a,b = tree[1:]
    if b[0]&tip:
        a,b = b,a
    if a[0]==tip:
        return b,b[0]
    part,edge = remove(a,tip)
    return pair(part,b),edge


def insert(tree,tip,edge):
    if tree[0]==edge:
        return pair(tree,(tip,))
    if not tree[0]&edge:
        return tree
    return pair(insert(tree[1],tip,edge),insert(tree[2],tip,edge))


class Moves:
    """Remove one original tip and compute messages on both sides of every edge."""
    def __init__(self,base,tip):
        self.base,self.tip = base,tip
        self.tree,original = remove(base.tree,tip)
        self.edges = list(nodes(self.tree))
        ids = [t[0] for t in self.edges]
        self.native = ids.index(original)
        check(len(ids)==len(set(ids))==N and insert(self.tree,tip,original)==base.tree,
              'wrong leaf neighbourhood')
        self.f = f = base.f
        self.leaf = f.leaves[tip]
        down,up = {},{self.tree[0]:(f.leaves[0],0)}
        for t in reversed(self.edges):
            down[t[0]] = (f.leaves[t[0]],0) if len(t)==1 else combine(f,down[t[1][0]],down[t[2][0]])
        for t in self.edges:
            if len(t)==3:
                for x,y in (t[1:],t[:0:-1]):
                    up[x[0]] = combine(f,up[t[0]],down[y[0]])
        self.sides = [(down[i],up[i]) for i in ids]
        self.reduced = combine(f,*self.sides[0])[1]

    def price(self,i):
        merged = combine(self.f,*self.sides[i])
        check(merged[1]==self.reduced,'rerooted bill changed')
        return combine(self.f,merged,(self.leaf,0))[1]

    def marginal(self,i,shift):
        a,b = self.sides[i]
        x,y,z = ((w>>shift)&15 for w in (a[0],b[0],self.leaf))
        return int(not ((x&y or x|y)&z))

    def verify(self,i):
        tree = insert(self.tree,self.tip,self.edges[i][0])
        def visit(t):
            if len(t)==1:
                return self.f.leaves[t[0]],0
            return combine(self.f,visit(t[1]),visit(t[2]))
        return combine(self.f,visit(tree),(self.f.leaves[0],0))[1]


def run(root,data,mode):
    read,ledger = mode in ('ledger','check'),mode=='ledger'
    def sheet(name,head,trust=False):
        path = root/(name+'.tsv')
        if trust:
            return iter(records(path,head.split()))
        return Results(path,head,read)
    scores = sheet('tip-scores',SCORE,ledger)
    tips = sheet('tip-inputs',TIP,ledger)
    trials = sheet('tip-reads',TRIAL)
    times = sheet('tip-times',TIME,read)
    summary = sheet('d10-tips',SUMMARY)
    bases = sources(data)
    plans = list(select(bases['founder']))
    stats = {}
    for source,base in bases.items():
        check(list(select(base))==plans,'changed matched sites')
        shifts = [4*(667-site) for arm,sites,d in plans for site in sites]
        for j in range(297):
            addr = source,j+1
            if ledger:
                ref = next(tips)
                aligned(ref,KEY,addr)
                reduced,native = int(ref['reduced']),int(ref['native'])
                raw = [next(scores) for _ in range(N)]
                for i,q in enumerate(raw):
                    aligned(q,KEY+' edge',(*addr,i))
                costs = [int(q['score']) for q in raw]
                masks = [int(q['changes']) for q in raw]
            else:
                moves = Moves(base,1<<j)
                reduced,native = moves.reduced,moves.native
                costs = [moves.price(i) for i in range(N)]
                masks = [sum(moves.marginal(i,h)<<k for k,h in enumerate(shifts)) for i in range(N)]
                for i,(z,m) in enumerate(zip(costs,masks,strict=True)):
                    scores.add((*addr,i,z,m))
            check(costs[native]==base.score and all(m.bit_count()<=v-reduced for v,m in
                  zip(costs,masks,strict=True)),'incorrect leaf marginal')
            rng = Random(f'A35/{source}/{j}/leaf')
            indices = list(range(N))
            rng.shuffle(indices)
            scatter = rng.choice([i for i in range(N) if i!=native])
            oracle = min(costs)
            verified = {native,scatter,costs.index(oracle)}
            for start,origin in (('native',native),('scatter',scatter)):
                initial = costs[origin]
                options = [i for i in indices if i!=origin]
                offered = {}
                for k,(arm,sites,_) in enumerate([*plans,('blind',(),()),('refund',(),())]):
                    tick = process_time_ns()
                    fees = {}
                    if sites:
                        if ledger:
                            fees = {i:((masks[i]>>(2*k))&3).bit_count() for i in options}
                        else:
                            h,l = shifts[2*k:2*k+2]
                            fees = {i:moves.marginal(i,h)+moves.marginal(i,l) for i in options}
                    order = sorted(options,key=fees.get) if fees else options
                    screen = process_time_ns()-tick
                    refund = 2*len(options)//667 if arm=='refund' else 0
                    paid = order[:max(LIMITS)+refund]
                    tick = process_time_ns()
                    actual = [costs[i] if ledger else moves.price(i) for i in paid]
                    elapsed = process_time_ns()-tick
                    check(actual==[costs[i] for i in paid] and
                          all(z==((masks[i]>>(2*k))&3).bit_count() for i,z in fees.items()),
                          'changed leaf queries')
                    if read:
                        t = next(times)
                        aligned(t,KEY+' start arm',(*addr,start,arm))
                        check(min(int(t[k]) for k in ('screen_ns','read_ns'))>0,'unpaid leaf query')
                    else:
                        times.add((*addr,start,arm,screen,elapsed))
                    active = int(len(set(fees.values()))>1)
                    for b in LIMITS:
                        count = b+refund
                        part = actual[:count]
                        work = 2*(667*count+len(sites)*len(options))
                        best = min(initial,min(part))
                        gain = initial-best
                        hits = part.count(oracle)
                        witness = origin if not gain else paid[part.index(best)]
                        verified.add(witness)
                        trials.add((*addr,start,arm,b,count,work,best,gain,hits,int(best==oracle),
                                    sum(x<initial for x in part),witness))
                        if arm=='proof':
                            offered[b] = gain
                        diff = offered[b]-gain
                        for source_tag,start_tag in ((source,start),('all','all')):
                            z = stats.setdefault((source_tag,start_tag,arm,b),Counter())
                            z.update(trials=1,varying=active,reads=count,work=work,gains=gain,
                                     wins=int(diff>0),losses=int(diff<0),ties=int(diff==0),
                                     optimal=int(best==oracle),hits=hits)
            fields = (*addr,reduced,native,base.score,scatter,oracle,costs.count(oracle),len(verified))
            if ledger:
                aligned(ref,TIP,fields)
            else:
                check(all(moves.verify(i)==costs[i] for i in sorted(verified)),'bad leaf witness')
                tips.add(fields)
        print('single tips',source,297,flush=True)
    for k,v in stats.items():
        summary.add((*k,*(v[name] for name in SUMMARY.split()[4:])))
    for out,trust in ((trials,False),(summary,False),(scores,ledger),(tips,ledger),(times,read)):
        if trust:
            check(next(out,None) is None,'unread single-tip trial')
        else:
            out.finish()


def strata(root,data,mode):
    """Where did a change of decision occur? Use the same tip sets in both arms."""
    base = sources(data)['founder']
    sets = {}
    for arm,sites,_ in select(base):
        minority = set()
        for i in sites:
            bits = {m:(v>>(4*(667-i)))&15 for m,v in base.f.leaves.items()}
            majority = Counter(bits.values()).most_common(1)[0][0]
            minority.update(m.bit_length() for m,v in bits.items() if m and v!=majority)
        sets[arm] = minority
    stats = {}
    blind = {}
    lines = list(records(root/'tip-reads.tsv',TRIAL.split()))
    def key(r):
        return r['source'],int(r['tip']),int(r['budget'])
    for r in lines:
        if r['start']=='scatter' and r['arm']=='blind':
            blind[key(r)] = int(r['gain'])
    for r in lines:
        if r['start']!='scatter' or r['arm'] not in sets:
            continue
        source,j,b = key(r)
        arm = r['arm']
        g,k = int(r['gain']),blind[key(r)]
        cell = 'minority' if j in sets[arm] else 'majority'
        a = stats.setdefault((arm,cell,b),Counter())
        a.update(trials=1,gains=g,blind=k,wins=int(g>k),losses=int(g<k),ties=int(g==k))
    labels = 'arm tips budget trials gains blind wins losses ties'
    out = Results(root/'d10-tip-strata.tsv',labels,mode in ('ledger','check'))
    for tag,v in stats.items():
        out.add((*tag,*(v[k] for k in labels.split()[3:])))
    out.finish()
