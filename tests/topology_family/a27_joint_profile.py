"""Measure primary junction costs after deleting simultaneously paid grants."""
from collections import Counter
from copy import deepcopy
from functools import cache
from pathlib import Path
import json

from a20_d2_once import setup
from a21_joint_run import marked_tips
from a23_d2 import encode, invoke, text
from a23_joint_mixed import basis, check, mixed_sites, refine, local_masks
from a24_joint_exchange import replace
from a25_joint_minor import project, product, refine as refine_minor, select, score
from a25_joint_profile import simplify
from a26_joint_profile import remodel
from a27_joint_edges import Oracle, events


# Pinned A25 minor score charts. All other junctions retain the full
# grant and projected deficit distribution, without extra score marks.
MINORS = {3,7,17,18,19,20,23,25,26,42,43,44,45,46,50,51,52,53,59,89,90,111,126}


@cache
def domain(data,b):
    original,groups = basis(data,b)
    check(original['target']>0,'clipped base threshold')
    parent = groups[0]['mark'][0]
    mixed = mixed_sites(original,parent)
    row = refine(original,parent,mixed)
    for g in groups:
        g['remove'] = [s for s in g['remove'] if s not in mixed]
    groups = [g for g in groups if g['mark'][0]==parent and g['remove']]
    marked_tips(row,groups)
    used = set()
    additions = sum(v[3].bit_count()-1 for v in mixed.values())
    small = Counter({(0,additions):1})
    for index,(part,children) in enumerate(original['parts']):
        if part==parent:
            continue
        chosen = project(original,parent,part,used)
        summary,junction = refine_minor(original,part,chosen)
        if b in MINORS:
            indices = select(chosen,len(children))
            if indices:
                chart = data/f'larch3-A25-B25.utnRMJaI/d2/minor-{b}-{index}.json'
                summary = score(chosen,summary,junction,indices,chart,None)
        small = product(small,summary)
    extra = {5:(574,337),52:(574,337),53:(574,337),3:(218,1167,661,1171)}
    for site in extra.get(b,()):
        masks = next(m for s,m,c in row['probes'] if s==site)
        check(site not in used|mixed.keys() and all(site not in g['remove']for g in groups),
              'reused extra mark')
        branches = dict(row['parts'])[parent]+[((1<<len(masks))-1)^parent]
        candidates = [local_masks(masks,branches,q)[:2]for q in range(1,8)]
        a,d = max(candidates,key=lambda t:min(t[0].bit_count(),t[1].bit_count()))
        check(min(a.bit_count(),d.bit_count())>=2,'unavailable mark')
        groups.append({'mark':[parent,a,d],'remove':[site]})
    return row,parent,groups,used|mixed.keys(),small


def pair(groups,axes):
    if axes=='00':
        return []
    x,y = [deepcopy(groups[int(j)-1]) for j in axes]
    u,i,j = x['mark']
    v,k,l = y['mark']
    # Drop a minimum number of forced tips to enter the closed six-state alphabet.
    _,a,b,c,d = min(((a&~d).bit_count()+(c&~b).bit_count(),a,b,c,d)
                    for a,b in ((i,j),(j,i)) for c,d in ((k,l),(l,k)))
    x['mark'] = [u,a&d,b]
    y['mark'] = [v,c&b,d]
    check(u==v and min(x.bit_count()for x in (a&d,b,c&b,d))>=2,'trivial pair')
    return [x,y]


def prepare(data,b,axes,swaps=()):
    row,parent,groups,used,small = domain(data,b)
    reserved = set(used)
    for key in axes:
        for mark in pair(groups,key):
            reserved.update(mark['remove'])
    return Oracle(events(row,parent,reserved,swaps))


def find(data,b,axes):
    oracle = prepare(data,b,axes)
    row,parent,groups,used,small = domain(data,b)
    n = len(dict(row['parts'])[parent])
    def priority(i):
        cuts = [min(x.bit_count(),n+1-x.bit_count())for x,g,q in oracle.offers[i]]
        return min(cuts),-len(cuts),i
    paid = []
    first = [1057,1120,577,418,157,214,322,340,595,518,58,41,382,817,475,655,337]
    boosted = b in (91,97,96)
    old = [i for i in first if i in oracle.offers] if boosted else []
    rest = sorted(oracle.offers.keys()-set(old),key=priority)
    for i in old+rest:
        fail,_,_ = oracle.prove([i]+paid,50000 if boosted else 7000)
        if not fail:
            paid.append(i)
    return paid


def transferred(row,groups,parent,drops,swaps):
    if swaps:
        check(not set(drops)&{i for i,j in swaps},'repeated dropped grant')
        row = replace(row,groups,swaps)
    return remodel(row,parent,drops,(),0)[0]


def request(data,b,drops,key,h,swaps=()):
    row,parent,groups,used,small = domain(data,b)
    marks = pair(groups,key)
    marked_tips(row,marks)
    changed = transferred(row,groups,parent,drops,swaps)
    if marks:
        junction,earned = simplify(changed,marks)
    else:
        junction,earned = setup(changed)[parent],()
    labels,grants = encode(junction,[m['mark'][1:]for m in marks] if marks else None)
    weights = tuple(len(m['remove'])for m in marks) or (1,1)
    raw = text(labels,grants,*weights,h,len(row['probes']),True,mib=4500)
    return raw,earned,marks,junction[0]


def solve(data,b,drops,key,h,tool,out,swaps=()):
    raw,earned,marks,n = request(data,b,drops,key,h,swaps)
    counts,work = invoke(tool,raw,forced=True)
    hist = Counter()
    for (c,i,j,p),v in counts.items():
        c += sum(m for w,m in zip((i,j),earned)if w==1)
        hist[c,i,j,p] += v
    name = f'{b}-{key}-{h}'
    print(name,work,flush=True)
    (out/f'{name}.json').write_text(json.dumps([[*q,v]for q,v in sorted(hist.items())])+'\n')


if __name__=='__main__':
    import sys
    data,out,tool = map(Path,sys.argv[1:4])
    for case in sys.argv[4:]:
        b,*pairs = case.split('-')
        b = int(b)
        jobs = {p[:-1]:int(p[-1])for p in pairs}
        try:
            drops = find(data,b,jobs)
            print('plan',b,drops,jobs,flush=True)
            for key,cap in {'00':0,**jobs}.items():
                solve(data,b,drops,key,cap,tool,out)
        except (ValueError,AssertionError,IndexError) as error:
            print('failed',b,error,flush=True)
