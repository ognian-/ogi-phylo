"""Measure displaced credits and replacement events on the same d2 junction."""
from collections import Counter
from copy import deepcopy
from functools import cache
from pathlib import Path
import json

import a24_d2 as triple
from a21_joint_profiles import local
from a22_d2 import encode
from a23_d2 import text, invoke
from a23_joint_mixed import check, job, marked_tips, setup
from a24_joint_exchange import residual
from a25_joint_profile import simplify, source, direction

DROPS = {107:(85,322,340,352,475,562,655,817,926,1135),
         91:(340,817),3:(58,157,817)}
SWAPS = {107:((427,845),(424,862),(214,1179),(550,274)),
         91:((427,845),(214,862),(157,788),(518,23),(595,1171)),3:()}
ACTIVE = {107:(577,418,41,58,154,337),91:(577,418,322,41,85,475,562,337),3:(577,382,1003)}
RADIX = 64


@cache
def base(data,b,axes):
    if b == 107 and axes in ('15','24'):
        return job(data,b,'x1057')
    if b == 91 and axes in ('14','13'):
        return job(data,b,'mr'+axes)
    if b == 3 and axes == '89':
        return job(data,b,'mx661_1171')
    return source(data,b)


def assignments(data,b,axes):
    row, stages = base(data,b,axes)
    name = '67' if axes == '89' else axes
    marks = [stages[int(i)-1] for i in name if i!='0']
    marked_tips(row,marks)
    parent = stages[0]['mark'][0]
    check(all(t['mark'][0]==parent for t in marks), 'different junctions')
    return row, parent, marks


def remodel(row,parent,drops,swaps,active):
    """Erase each old trigger. Flag the first one separately in a high digit."""
    second,active = divmod(active,2)
    check(0<=second<=3 and (not second or len(swaps)>=2),'invalid projection')
    changed = deepcopy(row)
    sites = {s:(m,c) for s,m,c in changed['probes']}
    children = dict(row['parts'])[parent]
    events = Counter(dict(dict(row['events'])[parent]))
    delta = Counter()
    restore = None
    for i in drops:
        cuts = sites[i][1]
        check(cuts and set(cuts)<=events.keys(),'invalid deleted site')
        delta.subtract(cuts)
        cuts.clear()
    for k,(i,j) in enumerate(swaps):
        previous = sites[i][1]
        masks, inactive = sites[j]
        check(previous and not inactive and set(previous)<=events.keys(), 'invalid transfer')
        delta.subtract(previous)
        slots = children+[((1<<len(masks))-1)^parent]
        opts = set().union(*(residual(slots,masks,c) for c in previous))
        if not k:
            check(len(previous)==1 and active in (0,1), 'missing distinguished grant')
            restore = previous[0]
            if not active:
                opts.clear()
        if k==1 and second:
            # For the next exchange measure none, old, or both in addition
            # to the ordinary replacement-only chart. Treat the second bit
            # as a separate observation just for these projections.
            if second>=2:
                changed['probes'].append([-1,sites[i][0],list(previous)])
                delta.update(previous)
            if second<=2:
                opts.clear()
        previous[:] = sorted(opts)
        delta.update(previous)
    events.update(delta)
    check(min(events.values())>=0,'unmatched grant')
    changed['events'] = [(p,sorted((+events).items()) if p==parent else c)
                         for p,c in changed['events']]
    return changed,restore


def request(data,name,mib):
    additional = name.startswith('a-')
    b,axes,h,active = name.removeprefix('a-').split('-')
    b,h,active = map(int,(b,h,active))
    row,parent,marks = assignments(data,b,axes)
    drops = DROPS[b]+(ACTIVE[b] if additional else ())
    charged = [s for q in marks for s in q['remove']]+list(drops)+[s for t in SWAPS[b] for s in t]
    check(len(charged)==len(set(charged)),'overlapping charges')
    changed,flag = remodel(row,parent,drops,SWAPS[b],active)
    check(sum(bool(x) for _,_,x in changed['probes'])<RADIX,'low digit overflow')
    if marks:
        junction,earned = simplify(changed,marks)
    else:
        junction,earned = setup(changed)[parent],()
    n,pivot,_ = junction
    weights = tuple(len(m['remove'])for m in marks)
    check(all(weights),'empty mark')
    labels,grants = encode(junction,[m['mark'][1:]for m in marks] if len(marks)==2 else None)
    if flag is not None:
        children = dict(row['parts'])[parent]
        cut = sum(1<<j for j,t in enumerate(children)if t&flag)
        check(sum(v for j,v in enumerate(children) if cut>>j&1)==flag,'partial trigger')
        _,[(c,q,w)] = encode((n,pivot,{cut:1}),None)
        events = {x:(q,w)for x,q,w in grants}
        q,w = events.get(c,(0,0))
        events[c] = q,w+RADIX
        grants = [(x,*events[x])for x in sorted(events,key=lambda t:(t.bit_count(),t))]
    if len(marks)==3:
        check(b==107 and axes=='124','invalid chain')
        labels = [triple.PALETTE.index(tuple(local(*m['mark'][1:],j)for m in marks)) for j in range(n+1)]
        labels[pivot],labels[n] = labels[n],labels[pivot]
        raw = triple.text(labels,grants,weights,h,2*RADIX-1,mib=mib)
    else:
        raw = text(labels,grants,*(weights or (1,1)),h,2*RADIX-1,True,mib=mib)
    return raw,earned,labels,marks,len(grants)


def solve(data,out,build,name,mib=5750):
    raw,earned,labels,marks,size = request(data,name,mib)
    print(name,'cuts',size,'recovered',earned,flush=True)
    if len(marks)==3:
        counts,work = direction(build/'test_topology_family_joint_chain',raw)
    else:
        counts,work = invoke(build/'test_topology_family_joint_prices',raw,forced=True)
    hist = Counter()
    for (code,i,j,t),v in counts.items():
        x,c = divmod(code,RADIX)
        c += sum(m for w,m in zip((i,j,t),earned) if w==1)
        check(c<RADIX and x<=1,'credit overflow')
        hist[c,x,i,j,t] += v
    print(name,work,flush=True)
    (out/f'{name}.json').write_text(json.dumps([[*q,v]for q,v in sorted(hist.items())])+'\n')


if __name__ == '__main__':
    import sys
    for name in sys.argv[5:]:
        solve(*map(Path,sys.argv[1:4]),name,int(sys.argv[4]))
