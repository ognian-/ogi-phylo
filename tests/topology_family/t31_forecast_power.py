"""Exploratory exact veto opportunities, conditional on the frozen installations.

No TBR outcomes. Rebuild the rank order without enumerating trees. The
array at each context has three additive labels for each winning rank.
The histogram of independent ranks uses products of the marginal counts.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from fractions import Fraction
from itertools import product
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

import numpy as np

from a15_founder import Experiment, check
from a15_founder_native import read
from t20_menu import decode
from t24_predict import distribution, exposed
from t28_founders import manifest, seal
from t29_live_open import save
from t31_founders import T30

PUBLIC = Path(__file__).resolve().parents[2]/'publication/A31-B31'
FILES = ('t31-forecast-power.tsv','t31-forecast-pressure.tsv','t31-forecast-charts.tsv',
         'margins.tsv','products.tsv')
PIN = 't31-forecast-power.sha256'
BASE = 1024


def unpack(label):
    k,strict = divmod(int(label),BASE)
    used,neutral = divmod(k,BASE)
    return used,neutral,strict


def labels(e,menu,added):
    """Compile the exact uniform rank stream into labels. The last two
    arguments of expand specify the sister profile and exterior above the
    parent. The expansion pays both rotations of its own incoming edge.
    """
    check(2*(e.n-2)<BASE and added<=menu and len(added)<BASE,'label overflow')
    work = Counter()
    def join(x,y):
        work['joins'] += 1
        return e.fitch.join(x,y)
    # Keep a deterministic order among equally cheap ways to produce a
    # profile. This is the order of the pre-existing uniform rank sampler.
    dp = {m:{v.profile:[0,1,[]]} for m,v in e.tips.items()}
    for rule in sorted(menu):
        m,(a,b) = rule
        if a not in dp or b not in dp:
            continue
        row = dp.setdefault(m,{})
        for x,(p,n,_) in dp[a].items():
            for y,(q,k,_) in dp[b].items():
                z,d = join(x,y)
                cost = p+q+d
                edge = (a,x,b,y,d,int(rule in added))
                if z not in row or cost<row[z][0]:
                    row[z] = [cost,0,[]]
                if cost==row[z][0]:
                    row[z][1] += n*k
                    row[z][2].append(edge)
    reference = e.fitch.leaves[0]
    roots = [(p+join(z,reference)[1],z,n) for z,(p,n,_) in dp[e.full].items()]
    best = min(p for p,_,_ in roots)

    def fixed(n,v):
        return np.broadcast_to(np.uint32(v),(n,))

    def accumulate(a,b,v):
        work['products'] += 1
        entries = len(a)*len(b)
        if not (a.strides[0] or b.strides[0]):
            return fixed(entries,int(a[0])+int(b[0])+v)
        work['ranks'] += entries
        out = np.add.outer(a,b).ravel()
        out += np.uint32(v)
        return out

    def append(blocks):
        if len(blocks)==1:
            return blocks[0]
        if all(not x.strides[0] and x[0]==blocks[0][0] for x in blocks):
            return fixed(sum(map(len,blocks)),blocks[0][0])
        work['ranks'] += sum(map(len,blocks))
        return np.concatenate(blocks)

    cache = {}
    def expand(m,z,sibling,profile,outside):
        if m in e.tips:
            return fixed(1,0)
        cache_key = m,z,sibling,profile,outside
        if cache_key in cache:
            return cache[cache_key]
        work['contexts'] += 1
        # The reference stands outside the root. All nonroot incoming
        # edges have a binary parent and hence two candidate rotations.
        context,fee = join(outside,profile) if sibling else (reference,0)
        tail = fee+join(z,context)[1]
        blocks = []
        for a,x,b,y,d,used in dp[m][z][2]:
            neutral = strict = 0
            if sibling:
                for u,f,v,h in ((a,x,b,y),(b,y,a,x)):
                    child = u|sibling
                    parent = m|sibling
                    work['moves'] += 1
                    if ((child,tuple(sorted((u,sibling)))) in menu and
                            (parent,tuple(sorted((child,v)))) in menu):
                        continue
                    i,r = join(f,profile)
                    j,t = join(h,outside)
                    gain = d+tail-(r+t+join(i,j)[1])
                    neutral += gain==0
                    strict += gain>0
            left = expand(a,x,b,y,context)
            right = expand(b,y,a,x,context)
            label = (used*BASE+neutral)*BASE+strict
            blocks.append(accumulate(left,right,label))
        result = append(blocks)
        check(len(result)==dp[m][z][1],'wrong subtree rank allocation')
        if len(result)<=16384 or not result.strides[0]:
            cache[cache_key] = result
        return result

    result = append([expand(e.full,z,0,None,reference) for p,z,n in roots if p==best])
    check(len(result)==sum(n for p,_,n in roots if p==best),'wrong root rank allocation')
    cache.clear()
    return best,result,work


def histogram(array):
    values,counts = np.unique(array,return_counts=True)
    return {int(i):int(k) for i,k in zip(values,counts,strict=True)}


def products(a,b):
    check(len(a)==len(b),'different rank ranges')
    common = histogram((a.astype(np.uint64)<<32)+b)
    yield 'shared', {divmod(z,1<<32):n for z,n in common.items()}
    left,right = histogram(a),histogram(b)
    yield 'independent', {(i,j):p*q for i,p in left.items() for j,q in right.items()}


def cohort(e,archive,tag):
    exchange = archive/'exchange'
    live = archive/'live'
    records = read(live/f'{tag}-forecast-offers.tsv')
    if tag=='t30':
        full = {(r['group'],r['lane'],r['replicate'],r['offer']):r
                for r in read(live/'followup/t30-forecast-nni.tsv')}
        for r in records:
            q = full[r['group'],r['lane'],r['replicate'],r['name']]
            check(r['source']==q['source'],'wrong previous draw')
            r.update(neutral=q['neutral'],strict=q['strict'])
    menus = {r['grammar']:decode(r['names']) for r in read(exchange/'menus.tsv')}
    triggers = read(exchange/'triggers.tsv')
    for trigger in triggers:
        g,b = trigger['group'],trigger['lane']
        installed = menus[trigger['grammar']]
        candidates = defaultdict(list)
        for r in records:
            if (r['group'],r['lane'])==(g,b):
                candidates[int(r['mask'],16)].append(r)
        check(len(candidates) in (1,2),'missing menu')
        for i,mask in enumerate(sorted(candidates)):
            rows = candidates[mask]
            added = decode(rows[0]['rights']) if rows[0]['rights']!='-' else frozenset()
            check(not added&installed and len(added)==mask.bit_count(),'invalid purchase')
            score,ranks,work = labels(e,installed|added,added)
            for r in rows:
                check((score,len(ranks))==(int(r['price']),int(r['count'])) and
                      unpack(ranks[int(r['rank'])])==
                      tuple(int(r[k]) for k in ('released','neutral','strict')),
                      'sample outside its rank histogram')
            yield tag,g,b,('low','high')[i],len(candidates),score,ranks,work,len(rows)


def study(root,archive,out):
    e = Experiment(root)
    charges,margins,joint,pressure = [],[],[],[]
    for tag,source in (('t30',(root/T30).parent),('t31',archive)):
        for t,g,b,side,size,p,x,c,sampled in cohort(e,source,tag):
            header = dict(cohort=t,group=g,lane=b)
            n = len(x)
            h = histogram(x)
            charges.append(dict(**header,side=side,offers=size,score=p,count=n,sampled=sampled,
                                labels=len(h),contexts=c['contexts'],products=c['products'],
                                rotations=c['moves'],joins=c['joins'],rank_writes=c['ranks']))
            for label,count in h.items():
                released,neutral,strict = unpack(label)
                margins.append(dict(**header,side=side,released=released,neutral=neutral,
                                    strict=strict,mass=count))
            if size==1:
                continue
            if side=='low':
                low = x
                continue
            for stream,counts in products(low,x):
                total = sum(counts.values())
                check(total==(n if stream=='shared' else n*n),'incorrect joint law')
                for (u,v),mass in sorted(counts.items()):
                    i,j,k = unpack(u)
                    q,r,s = unpack(v)
                    joint.append(dict(**header,stream=stream,low_release=i,low_neutral=j,
                                      low_strict=k,high_release=q,high_neutral=r,high_strict=s,mass=mass))
                for first in ('low','high'):
                    switch = veto = threshold = 0
                    for (u,v),mass in counts.items():
                        a,f,_ = unpack(u if first=='low' else v)
                        z,h,_ = unpack(v if first=='low' else u)
                        switch += mass*(z>a)
                        threshold += mass*(f-h>=2)
                        veto += mass*(z>a and f-h>=2)
                    pressure.append(dict(**header,stream=stream,first=first,total=total,
                                         switch=switch,threshold=threshold,veto=veto))
    summaries = []
    for tag in ('t30','t31'):
        for stream in ('shared','independent','both'):
            for plan in ('balanced','low_twice','high_twice'):
                cases = [r for r in pressure if r['cohort']==tag and
                         (stream=='both' or stream==r['stream']) and
                         (plan=='balanced' or plan.startswith(r['first']))]
                if plan!='balanced':
                    cases = cases*2
                ps = [Fraction(r['veto'],r['total']) for r in cases]
                none = Fraction(1)
                for q in ps:
                    none *= 1-q
                summaries.append(dict(cohort=tag,stream=stream,plan=plan,runs=len(ps),
                                      possible=sum(q>0 for q in ps),expected=sum(ps),
                                      no_veto=none,decimal=f'{float(none):.9f}'))
    for filename,rows in zip(FILES,(summaries,pressure,charges,margins,joint),strict=True):
        save(out/filename,rows)
    print('Exact opportunity check',len(charges),'charts',sum(r['sampled'] for r in charges),
          'frozen sample ranks',flush=True)


def tiny():
    from random import Random
    from a13_response_junction import Fitch
    from a15_founder import Node
    from t18_small import families
    from t19_replan import literal_tree
    rng = Random(31)
    trees = list(families(31))
    count = 0
    for case in range(12):
        cols = [[rng.randrange(4) for _ in range(6)] for i in range(4)]
        e = Experiment.__new__(Experiment)
        e.columns,e.n,e.full,e.work = cols,5,31,Counter()
        e.fitch = Fitch([[1<<v for v in column] for column in cols])
        e.tips = {m:Node(m,p,0,bytes([m])) for m,p in e.fitch.leaves.items() if m}
        menu = frozenset.union(*rng.sample(trees,8+case))
        offered = frozenset(rng.sample(sorted(menu),4))
        price,v,w = labels(e,menu,offered)
        p,k,sample,_ = distribution(e,menu)
        check((p,k)==(price,len(v)),'wrong tiny count')
        for idx,r in enumerate(v):
            t = sample(idx)
            _,strict,neutral,_,_ = exposed(e,t,p,menu,set())
            check(unpack(r)==(len(literal_tree(t)&offered),neutral,strict),'wrong tiny label')
            count += 1
        for stream,h in products(v,v[::-1]):
            expected = zip(v,v[::-1]) if stream=='shared' else product(v,v[::-1])
            check(h==Counter((int(a),int(b)) for a,b in expected),'wrong products')
    print('Exact tiny ranks',count,flush=True)


def run(archive,root,mode):
    dest = archive/'live'/'power'
    tiny()
    with TemporaryDirectory() as work:
        tmp = Path(work)
        study(root,archive,tmp)
        pins = manifest(tmp,FILES)
        if mode=='run':
            dest.mkdir()
            for f in FILES:
                copyfile(tmp/f,dest/f)
            seal(dest/PIN,pins)
        check((dest/PIN).read_text()==pins==manifest(dest,FILES),'changed power diagnostic')
        if mode!='run':
            for f in (*FILES,PIN):
                if f.startswith('t31-'):
                    if mode=='publish':
                        copyfile(dest/f,PUBLIC/f)
                    check((PUBLIC/f).read_bytes()==(dest/f).read_bytes(),'wrong published diagnostic')


if __name__=='__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('data',type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check',action='store_true')
    mode.add_argument('--publish',action='store_true')
    a = parser.parse_args()
    run(a.archive.resolve(),a.data.resolve(),'check' if a.check else 'publish' if a.publish else 'run')
