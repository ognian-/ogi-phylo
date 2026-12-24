"""Restrict one-change grants with joint minimum-fee observations on named d2 terminals."""
from collections import Counter
from copy import deepcopy
from functools import reduce
from itertools import product
from math import prod
from operator import and_
from pathlib import Path
import json
import sys

from a15_d2_report import table
from a20_d2_once import orient, setup
from a21_joint_run import marked_tips
from a22_d2 import encode
from a23_d2 import text, invoke
from a23_joint_mixed import basis, local_masks, check
from a24_d2_verify import packed as packed
from a25_joint_profile import simplify
from a27_joint_menu import fees
from a27_joint_profile import domain, pair, transferred
from a27_joint_report import cases, exchanged, SWAPS, PUB, records

# Added sites have no further variation on the minimum-fee product.
EXTRA = {5:(), 3:(52,418,518), 91:()}
SHAPES = {5:(2,2,2), 3:(16,8,48), 91:(360,2,360)}


def viable(masks, cut):
    """Can this *named*, oriented edge realize a one-change character?"""
    x,y = (reduce(and_, (m for j,m in enumerate(masks) if (cut>>j)&1 == side),15)
           for side in (1,0))
    return bool(x and y and (x|y).bit_count() >= 2)


def options(masks,cuts):
    answer = [x for x in cuts if viable(masks,x)]
    # Independently try all ordered pairs of nucleotides.
    colors = (1,2,4,8)
    literal = [x for x in cuts if any(a != b and
               all(m & (a if x>>j&1 else b) for j,m in enumerate(masks))
               for a in colors for b in colors)]
    check(answer == literal,'one-change enumeration')
    return answer


def vector(values):
    return ','.join(map(str,values)) or '-'


def menus(data,b,row,plans):
    old = data/'larch3-A27-B27.vrbzyRru/d2'
    dist = fees(data,old,b,ledger:=[])
    stored = [tuple(r.values()) for r in records(PUB/'A27-B27/d2-fees.tsv') if int(r['box'])==b]
    check(stored == [tuple(map(str,x)) for x in ledger], 'changed fee rows')
    charges = {(j,k):fee for _,j,k,*rest,fee in ledger}
    rows = json.loads((old/f'choices/{b}.json').read_text())
    width, = {(int(m).bit_length()+3)//4 for menu in rows for p,m,t in menu}
    changed,raw,all_masks,per_slot = [],[],[],[]
    grants,chart = plans
    sites = sorted(grants | chart | set(EXTRA[b]))
    probes = {s:m for s,m,c in row['probes']}
    check(set(sites)<=probes.keys(),'unknown observation')
    coord = {}
    for j,menu in enumerate(rows):
        low = min(charges.get((j,k),0) for k in range(len(menu)))
        masks = [(int(m),t) for k,(p,m,t) in enumerate(menu) if charges.get((j,k),0)==low]
        raw.append(len(masks))
        def read(m,s):
            return (m >> (4*(width-s))) & 15
        all_masks.append(len({tuple(read(m,s) for s in probes) for m,t in masks}))
        selected = Counter()
        for m,t in masks:
            selected[tuple(read(m,s) for s in sites)] += t
        for s,col in zip(sites,zip(*selected)):
            check(all(m>0 and not m&~probes[s][j] for m in col),'nonrefining observation')
            if len(set(col))>1:
                check(s not in EXTRA[b],'extra variation')
                changed.append((j,s))
        per_slot.append(sorted(selected.items()))
    for v in (grants,chart):
        coord[tuple(sorted(v))] = [k for k,s in enumerate(sites) if s in v]
    tuples,checks = [],set()
    for i,parts in enumerate(product(*per_slot)):
        readings,ways = zip(*parts)
        obs = {s:list(x) for s,x in zip(sites,zip(*readings))}
        projection = tuple(tuple(tuple(r[k] for k in subset) for r in readings)
                           for subset in coord.values())
        checks.add(projection)
        tuples.append((i,obs,prod(ways)))
    shape = (*[len(set(v)) for v in zip(*checks)],len(checks))
    check(shape == SHAPES[b] and len(tuples)==len(checks),'Cartesian contamination')
    check(sum(v for i,obs,v in tuples)==dist[min(dist)],'terminal multiplicity')
    print('box',b,'minimum fee',min(dist),'shape',shape,'varying',changed,flush=True)
    stats = (b,min(dist),prod(raw),prod(all_masks),*shape,dist[min(dist)],
             vector(sorted(grants)),vector(sorted(chart)),vector(EXTRA[b]),
             ','.join(f'{j}/{s}' for j,s in changed))
    return dist,tuples,changed,stats


class Panel:
    def __init__(self,data,out,b):
        self.b,self.data,self.out = b,data,out
        self.old = data/'larch3-A27-B27.vrbzyRru/d2'
        self.row,self.parent,self.axes,self.used,self.small = domain(data,b)
        self.children = dict(self.row['parts'])[self.parent]
        self.n = len(self.children)
        drops,self.jobs,self.folder = next((d,j,f) for i,d,j,f in cases(self.old) if i==b)
        self.swaps = SWAPS if b==91 else ()
        if self.swaps:
            self.folder = self.old/'exchange'
            drops = exchanged(drops)
        self.drops = drops
        self.baseline = transferred(self.row,self.axes,self.parent,drops,self.swaps)
        self.grants = set(drops) | {k for a in self.swaps for k in a}
        self.chart = {s for key in self.jobs for k in key for s in self.axes[int(k)-1]['remove']}
        self.original,_ = basis(data,b)
        self.costs,self.tuples,self.varying,self.stats = menus(
            data,b,self.original,(self.grants,self.chart))
        self.plans,self.choices,self.ledger = {},[],[]
        old = {s:(m,c) for s,m,c in self.original['probes']}
        for i,obs,ways in self.tuples:
            keep = {s:options(ms,old[s][1]) for s,ms in obs.items() if old[s][1]}
            # Requirements used in each chart are identical across the group.
            # Unexamined sites always retain their A27 pooled masks.
            if b==91:
                key = tuple(keep[424]),tuple(keep[427])
            else:
                key = tuple(keep[121]),tuple(obs[661]) if 661 in self.chart else ()
            if key not in self.plans:
                self.plans[key] = (len(self.plans),obs,keep)
            group,base,first = self.plans[key]
            if b!=91:
                for s in (*EXTRA[b],121,337 if b==5 else 661):
                    check(obs[s]==base[s],'unrecorded secondary mask')
            self.choices.append((group,ways))
            changes = ';'.join(f'{s}='+','.join(map(hex,v)) for s,v in sorted(keep.items())
                               if v!=old[s][1])
            self.ledger.append((b,i,group,ways,vector(obs[s][j] for j,s in self.varying),changes or '-'))

    def narrow(self,obs,keep):
        row = deepcopy(self.baseline)
        changed = Counter()
        top = Counter(dict(dict(row['events'])[self.parent]))
        for s,m,cuts in row['probes']:
            if s in (121,*EXTRA[self.b]):
                check(cuts and set(cuts)<=top.keys() and set(keep[s])<=set(cuts)
                      and s not in self.used,'invalid one-change refund')
                changed.update(set(cuts)-set(keep[s]))
                cuts[:] = keep[s]
            if s in (121,337 if self.b==5 else 661):
                m[:] = obs[s]
        top.subtract(changed)
        check(min(top.values())>=0,'unpaid debit')
        row['events'] = [(p,sorted((+top).items()) if p==self.parent else ev)
                         for p,ev in row['events']]
        axes = deepcopy(self.axes)
        for axis in axes:
            if axis['remove'] not in ([121],[337],[661]):
                continue
            s, = axis['remove']
            m = obs[s]
            slots = self.children + [((1<<len(m))-1)^self.parent]
            p,x,y = axis['mark']
            candidates = [(u,v) for color in range(1,8)
                          for a,d,_ in [local_masks(m,slots,color)]
                          for u,v in ((a,d),(d,a)) if not x&~u and not y&~v]
            check(candidates,'lost mark orientation')
            axis['mark'][1:] = max(candidates,key=lambda t:(t[0]|t[1]).bit_count())
        return row,axes


def routed(x,junction):
    n,pivot,_ = junction
    z = orient(x,n,pivot)
    return z^((1<<(n+1))-1) if z>>n else z


def charges(grants,extra):
    costs = {x:(bits,k) for x,bits,k in grants}
    for x,k in extra.items():
        bits,old = costs.get(x,(0,0))
        costs[x] = bits,old+k
    return [(x,*costs[x]) for x in sorted(costs,key=lambda x:(x.bit_count(),x))]


def bans(panel):
    names = json.loads((panel.data/'larch3-A19-B19.eMcgLgLA/d2/names.json').read_text())[str(panel.b)]
    slots = [sum(t for j,t in enumerate(names['units']) if y>>j&1) for y in panel.children]
    result = []
    for x in names['banned']:
        if sum(v for v in slots if x&v)!=x:
            continue
        y = sum(1<<j for j,v in enumerate(slots) if x&v)
        if panel.b!=91 or y.bit_count() in (23,24):
            result.append((x,y))
    check(len(set(result))==len(result)==(2 if panel.b==91 else 5),'changed named bans')
    return result


def pair_input(panel,row,axes,key,h,tags=(),banned=False):
    marks = pair(axes,key)
    if marks:
        marked_tips(row,marks)
        junction,earned = simplify(row,marks)
    else:
        junction,earned = setup(row)[panel.parent],()
    labels,grants = encode(junction,[m['mark'][1:] for m in marks] if marks else None)
    if tags:
        check(earned==(1,1) and key=='12','old observation unavailable')
        flags = {}
        for j,z in enumerate(tags):
            x = sum(1<<k for k,y in enumerate(panel.children) if y&z)
            check(sum(y for y in panel.children if y&z)==z,'partial tag')
            flags[routed(x,junction)] = 32<<j
        grants = charges(grants,flags)
    if banned:
        flags = {routed(y,junction):32 for x,y in bans(panel)}
        check(len(flags)==5 and key=='12' and not tags,'repeated ban')
        grants = charges(grants,flags)
    weights = tuple(len(m['remove']) for m in marks) or (1,1)
    raw = text(labels,grants,*weights,h,192,True,mib=2750)
    return raw,earned,marks


def pair_jobs(panel):
    b = panel.b
    tags = sorted({x for _,obs,keep in panel.plans.values() for x in keep[121]})
    check(len(tags)==(1 if b==5 else 2),'changed tag menu')
    raw,earned,marks = pair_input(panel,panel.baseline,panel.axes,'12',panel.jobs['12'],tags)
    yield f'{b}-tag',raw,earned,marks,tags
    for group,obs,keep in panel.plans.values():
        row,axes = panel.narrow(obs,keep)
        for key,h in {'00':0,**panel.jobs}.items():
            raw,earned,marks = pair_input(panel,row,axes,key,h)
            yield f'{b}-{group}-{key}',raw,earned,marks,()
        raw,earned,marks = pair_input(panel,row,axes,'12',panel.jobs['12'],banned=True)
        yield f'{b}-{group}-ban',raw,earned,marks,()


def save(out,name,hist,metrics,work):
    path = out/'charts'/f'{name}.json'
    path.write_text(json.dumps([[*k,v] for k,v in sorted(hist.items())])+'\n')
    print(name,metrics,flush=True)
    work.append((name,*[metrics[s] for s in ('work','peak','elapsed_ns')]))


def acquire(panel,tool,work):
    seen = {}
    for name,raw,earned,marks,tags in pair_jobs(panel):
        if (raw,earned) in seen:
            continue
        seen[raw,earned] = name
        counts,metrics = invoke(tool,raw,forced=True)
        hist = Counter()
        for (u,i,j,p),v in counts.items():
            total = u+sum(w for x,w in zip((i,j),earned) if x==1)
            hist[total,i,j,p] += v
        save(panel.out,name,hist,metrics,work)


if __name__=='__main__':
    data,out,build = map(Path,sys.argv[1:4])
    work = []
    for b in (5,3):
        panel = Panel(data,out,b)
        print('cache groups',len(panel.plans),flush=True)
        acquire(panel,build/'test_topology_family_joint_prices',work)
    table(out/'pair-work.tsv','name work bytes nanoseconds',work)
