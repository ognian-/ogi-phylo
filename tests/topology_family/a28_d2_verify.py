"""Recompute the three changed d2 parents independently from raw histograms.

Use the archived fee rows and menu multiplicities, a Cartesian tariff search
(instead of the threshold DP), and a direct convolution over minor cells.
"""
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product
from pathlib import Path
import json
import sys

from a23_joint_mixed import check
from a24_d2_verify import packed
from a27_joint_profile import domain
from a27_joint_report import PUB, records


def verify_vectors(panel,source,rows,fees):
    box = int(panel['box'])
    choices = json.loads((source/f'choices/{box}.json').read_text())
    width, = {(int(m).bit_length()+3)//4 for menu in choices for p,m,t in menu}
    varying = defaultdict(list)
    for cell in panel['varying'].split(','):
        j,s = map(int,cell.split('/'))
        varying[j].append(s)
    dist,low_vectors = Counter({0:1}),Counter({():1})
    for j,menu in enumerate(choices):
        local = Counter()
        for k,(_,packed_mask,w) in enumerate(menu):
            obs = tuple((int(packed_mask)>>(4*(width-s)))&15 for s in varying[j])
            local[fees.get((j,k),0),obs] += w
        low = min(f for f,k in local)
        full,narrow = Counter(),Counter()
        for (f,obs),ways in local.items():
            for old,t in dist.items():
                full[old+f] += ways*t
            if f==low:
                for prefix,t in low_vectors.items():
                    narrow[prefix+obs] += ways*t
        dist,low_vectors = full,narrow
    groups,kept = Counter(),{}
    for r in rows:
        mask = tuple(map(int,r['masks'].split(',')))
        ways = int(r['ways'])
        check(low_vectors.pop(mask,None)==ways,'invented or repeated witness')
        g = int(r['group'])
        groups[g] += ways
        if box!=91:
            x, = [v for v in r['reduced_candidates'].split(';') if v.startswith('121=')]
            grant = tuple(int(k,16) for k in x[4:].split(','))
            check(kept.setdefault(g,grant)==grant,'different candidates under one quote')
    check(not low_vectors and dist[min(dist)]==sum(groups.values()),'missing named witnesses')
    return dist,groups,kept


def tariff(tables,vol):
    """Enumerate all disjoint covers, including a zero price for omitted tests."""
    domains = [range(h+2) for h,v in tables.values()]
    terms = []
    for levels in product(*domains):
        active = ''.join(k for k,a in zip(tables,levels) if a)
        if len(active)!=len(set(active)):
            continue
        for d in (1,2,3):
            s = sum(levels)-d
            if s>=0:
                terms.append((s,d,levels))
    @cache
    def resolve(u):
        best = [vol[u]]*(max(vol)+1)
        for s,d,levels in terms:
            total = sum(v[u,k]*min(d,h-k) for h,(_,v) in zip(levels,tables.values())
                        for k in range(h))
            best[s] = min(best[s],total//d)
        return best
    @cache
    def price(needed):
        return sum(resolve(u)[u-needed] for u in vol if u>=needed)
    return price


def paired(b,out,plans,kept,volume,bank):
    source = {(int(r['group']),r['axes']):r['source'] for r in records(out/'d2-charts.tsv')
              if int(r['box'])==b}
    keys = sorted({z for xs in kept.values() for z in xs})
    observed = packed(out/f'charts/{b}-tag.json')
    for g,cuts in sorted(kept.items()):
        corrected = Counter()
        for (tag,i,j,p),t in observed.items():
            shown = [z for r,z in enumerate(keys) if tag&(32<<r)]
            if (j if b==5 else i)==1 and not set(shown)&set(cuts):
                p += 1
            corrected[tag&31,p] += t
        first = tariff({**bank,'12':(plans['12'],corrected)},volume)
        scalar = packed(out/f'charts/{source[g,"00"]}.json')
        fresh = {}
        for k,h in plans.items():
            hist = Counter()
            for (u,i,j,p),t in packed(out/f'charts/{source[g,k]}.json').items():
                hist[u,p] += t
            fresh[k] = h,hist
        second = tariff(fresh,{u:t for (u,i,j,p),t in scalar.items()})
        permitted = Counter()
        for (c,i,j,p),t in packed(out/f'charts/{source[g,"ban"]}.json').items():
            if c<32:
                permitted[c,p] += t
        third = tariff({**fresh,'12':(plans['12'],permitted)},
                       {u:t for (u,i,j,p),t in scalar.items()})
        yield g,(first,second,third)


def geometry(out,row):
    """Check all compatible display patterns against the named orientation list."""
    columns = {s:(m,c) for s,m,c in row['probes']}
    children = dict(row['parts'])[(1<<(len(columns[424][0])-1))-1]
    n = len(children)
    slots = children+[1<<(len(columns[424][0])-1)]
    full = (1<<(n+1))-1
    def compact(z):
        return sum(1<<j for j,y in enumerate(children) if y&z)
    def orient(z):
        return z^full if z>>n else z
    permitted = {}
    panel, = [r for r in records(out/'d2-panels.tsv') if r['box']=='91']
    k = panel['varying'].split(',').index('49/424')
    for r in records(out/'d2-vectors.tsv'):
        if r['box']!='91':
            continue
        masks = list(columns[424][0])
        masks[49] = int(r['masks'].split(',')[k])
        keep = {compact(z) for z in columns[424][1] if any(
                a!=b and all(m&(a if z>>j&1 else b) for j,m in enumerate(masks))
                for a,b in product((1,2,4,8),repeat=2))}
        g = int(r['group'])
        check(permitted.setdefault(g,keep)==keep,'lost trigger identity')
    def unpack(s):
        return {int(t,16) for t in s.split(',')} if s!='-' else set()
    prior,aligned = defaultdict(set),defaultdict(list)
    for r in records(out/'d2-orientations.tsv'):
        s,receiver,q = map(int,(r['grant'],r['receiver'],r['color']))
        x = int(r['trigger'],16)
        check(x in {compact(z) for z in columns[s][1]},'wrong named trigger')
        masks = columns[receiver][0]
        # Verify the forced representative of each branch directly.
        distal = 0
        for j,slot in enumerate(slots):
            colors = {int(bool(m&q)) for k,m in enumerate(masks) if slot>>k&1
                      and (not m&q or m&q==m)}
            check(len(colors)==1,'ambiguous connecting branch')
            if int(r['distal']) in colors:
                distal |= 1<<j
        i,j = orient(distal&x),orient(distal&~x)
        check(i==int(r['inside'],16) and j==int(r['outside'],16),'wrong attachment')
        req = {x,i,j}
        req = {t for t in req if 1<t.bit_count()<n}
        check(req==unpack(r['required']),'wrong required cuts')
        aligned[s].append((x,req))
        prior[s].add(j)
    atoms = set.union(*(req for terms in aligned.values() for _,req in terms))
    parts = [(unpack(r['required']),unpack(r['excluded']),int(r['test'],16),
              int(r['side']),r['lost_pairs']) for r in records(out/'d2-leaves.tsv')]
    tested = mismatched = 0
    for bits in product((0,1),repeat=len(atoms)):
        shown = {z for z,hit in zip(sorted(atoms),bits) if hit}
        if any(x&y not in (0,x,y) for x,y in combinations(shown,2)):
            continue
        tested += 1
        found = [status for yes,no,last,side,status in parts if yes<=shown and
                 not no&shown and (last in shown)==side]
        flags = []
        for g in sorted(permitted):
            lost = []
            for s in (424,427):
                eligible = any(req<=shown and (s==427 or x in permitted[g])
                               for x,req in aligned[s])
                lost.append(str(int(bool(prior[s]&shown) and not eligible)))
            flags.append(''.join(lost))
        mismatched += len(set(flags))>1
        check(found==[','.join(flags)],'independent exchange partition')
    check(tested==256 and mismatched,'missing negative control')
    print('91 displays',tested,'varying by trigger',mismatched)


def exchange(out,groups,vol,bank):
    costs = {g:[Counter() for x in range(3)] for g in groups}
    for r in records(out/'d2-leaves.tsv'):
        digits = r['lost_pairs'].split(',')
        yes = 0 if r['required']=='-' else len(r['required'].split(','))
        target = (yes+1)*(1+int(r['side']))-1
        total = 0
        for (c,i,j,t),ways in packed(out/f'charts/{r["query"]}.json').items():
            if c>>5!=target:
                continue
            total += ways
            paid = (i-2 if i>2 else 0)+(j-2 if j>2 else 0)+4*max(t-2,0)
            if not (c&16):
                paid += 2 if 1 in (i,t) else int(j==1)
            for g,digits_g in enumerate(digits):
                a,b = map(int,digits_g)
                for tab,loss in zip(costs[g],(a,b,a+b)):
                    tab[c&15,paid+loss] += ways
        check(total==int(r['volume']),'leaf subtotal')
    for g,bins in costs.items():
        yield g,tuple(tariff({**bank,'413':(2,v)},vol) for v in bins)


def verify(data,out,b,baseline):
    old = data/'larch3-A27-B27.vrbzyRru/d2'
    pub = PUB/'A27-B27'
    arm = 'exchange' if b==91 else 'direct'
    folder = old/('exchange' if b==91 else 'boost')
    def rows(root,name):
        return [r for r in records(root/f'd2-{name}.tsv') if int(r['box'])==b]
    prior = {(int(r['primary']),int(r['slack'])):int(r['count'])
             for r in rows(pub,'receipts') if r['arm']==arm}
    plans = {x.split('-')[0]:int(x.split('-')[1])
             for x in rows(pub,'plan')[0]['charts'].split(',')}
    old_volume = {u:w for (u,i,j,p),w in packed(folder/f'{b}-00-0.json').items()}
    old_bank = {}
    for key,h in plans.items():
        hist = Counter()
        for (u,i,j,p),w in packed(folder/f'{b}-{key}-{h}.json').items():
            hist[u,p] += w
        old_bank[key] = h,hist
    fees = {(int(r['slot']),int(r['choice'])):int(r['extra']) for r in rows(pub,'fees')}
    dist,groups,kept = verify_vectors(rows(out,'panels')[0],old,rows(out,'vectors'),fees)
    row,_,_,_,small = domain(data,b)
    if b==91:
        geometry(out,row)
    funcs = dict(exchange(out,groups,old_volume,old_bank) if b==91 else
                 paired(b,out,plans,kept,old_volume,old_bank))
    check(funcs.keys()==groups.keys(),'uncovered queries')
    # Work directly on the original (credit, deficit) cells, without using the
    # published net histogram or the optimizer's selected receipt.
    original = selected = pooled = 0
    pool, = rows(out,'pooling')
    pooled_funcs = funcs[int(pool['group'])]
    units = {(int(r['group']),int(r['need'])):r for r in rows(out,'units')}
    for (v,k),minor in small.items():
        for fee,ways in dist.items():
            h = row['target']+fee+k-v
            quote = sum(prior[u,u-h] for u in old_volume if u>=h)
            original += minor*ways*quote
            if fee>min(dist):
                selected += minor*ways*quote
                pooled += minor*ways*quote
                continue
            pooled += minor*ways*min(quote,*(f(h) for f in pooled_funcs))
            for g,names in groups.items():
                probes = [f(h) for f in funcs[g]]
                best = min(quote,*probes)
                selected += minor*names*best
                if h<=max(old_volume):
                    r = units[g,h]
                    check([quote,*probes,best]==[int(r[s]) for s in
                          ('A27','first','second','joint','selected')],'independent quote mismatch')
    check([pooled,selected,pooled-selected]==[int(pool[k]) for k in ('pooled','observed','difference')],
          'pooled comparison mismatch')
    check(baseline==original,'original parent mismatch')
    print('independent d2',b,selected,flush=True)
    return selected


def main(data,out,boxes):
    old = list(records(PUB/'A27-B27/d2-upper.tsv'))
    prior = {int(r['box']):int(r['best']) for r in old[:-1]}
    fresh = list(records(out/'d2-upper.tsv'))
    check(len(old)==len(fresh)==98 and len(prior)==97,'incomplete partitions')
    total = 0
    for r in fresh[:-1]:
        b = int(r['box'])
        base = prior.pop(b)
        now = verify(data,out,b,base) if b in boxes else base
        check([int(r[q]) for q in ('A27','A28','best')]==[base,now,min(base,now)],
              'wrong selected contribution')
        total += min(base,now)
    check(not prior and fresh[-1]['box']=='all' and total==int(fresh[-1]['best'])
          ==int(fresh[-1]['A28']) and int(fresh[-1]['A27'])==int(old[-1]['best']),
          'global reassembly')
    print('independent d2 all',total,flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]),(5,3,91))
