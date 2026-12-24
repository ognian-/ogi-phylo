"""Measure site 574 on the same d2 junction, marks and named bans as 121 and 23."""
from collections import Counter
from copy import deepcopy
from functools import cache
from pathlib import Path
import json
import subprocess
import sys

from a15_d2_report import table
from a21_joint_profiles import local
from a21_joint_run import marked_tips
from a22_d2 import encode
from a24_d2 import PALETTE, text
from a25_joint_profile import simplify
from a28_d2 import Panel, PUB, bans, charges, check, pair, records, routed


@cache
def panel(data,out,b):
    return Panel(data,out,b)


def score(p):
    return sum(max(0,x-2) for x in p)


def remove_events(row,parent,sites):
    """Project out whole grant sites. Their old total lies between 0 and |sites|."""
    result = deepcopy(row)
    old = Counter(dict(dict(result['events'])[parent]))
    found = set()
    for s,m,cuts in result['probes']:
        if s in sites:
            check(cuts and set(cuts)<=old.keys(),'wrong projected grant')
            old.subtract(cuts)
            cuts.clear()
            found.add(s)
    check(found==sites and min(old.values())>=0,'unpaid projection')
    result['events'] = [(p,sorted((+old).items()) if p==parent else c) for p,c in result['events']]
    return result


def code_arm(arm):
    return arm.rstrip('sm')


def request(data,out,name):
    """The leading two marks are always 121 then 23, independent of box order.
    h uses the broader A27 basis for higher fees. x and y are auxiliary labels,
    never a charge on the old observation in their own right.
    """
    box,arm,budget = name.split('-')
    b,h = int(box),int(budget)
    if b==91:
        import a29_d2_exchange
        return a29_d2_exchange.request(data,arm,h)
    transport = arm.endswith('m')
    saturate = arm.endswith('s') or transport or (b==3 and arm=='h' and h>0)
    arm = code_arm(arm)
    p = panel(data,out,b)
    if arm=='h':
        row,axes = p.baseline,p.axes
    else:
        g = 2 if arm in ('x','y') else int(arm)
        obs,keep = next((o,k) for j,o,k in p.plans.values() if j==g)
        row,axes = p.narrow(obs,keep)
    if transport:
        row = remove_events(row,p.parent,{41,406})
    first,second = pair(axes,'12')
    marks = [first,second] if b==3 else [second,first]
    marks.append(deepcopy(next(a for a in axes if a['remove']==[574])))
    check([m['remove'] for m in marks]==[[121],[23],[574]],'different price sites')
    for j in (0,2):
        marks[j]['mark'][1:] = marks[j]['mark'][1:][::-1]
    marked_tips(row,marks)
    def code(k):
        return tuple(local(*m['mark'][1:],k) for m in marks)
    missing = [k for k in range(p.n+1) if code(k) not in PALETTE]
    check(all(code(k)==(3,2,1) for k in missing),'unrecognized ambiguous tip')
    if arm in ('x','y'):
        check(b==3 and missing==[11],'wrong exceptional tip')
        marks[0]['mark'][2] |= 1<<11
    if arm!='x':
        for k in missing:
            marks[2]['mark'][1] &= ~(1<<k)
    if arm not in ('x','y'):
        marked_tips(row,marks)
    junction,earned = simplify(row,marks)
    labels = [PALETTE.index(code(k)) for k in range(p.n+1)]
    n,pivot,_ = junction
    labels[n],labels[pivot] = labels[pivot],labels[n]
    grants = encode(junction,None)[1]
    flags = {routed(y,junction):32 for x,y in bans(p)}
    check(len(flags)==5,'lost named ban')
    events = charges(grants,flags)
    mib = 6144 if saturate else 3400 if h==0 and arm in ('0','2') else 4350
    return (text(labels,events,(1,1,1),h,32 if saturate else 192,mib=mib),
            text(labels,[],(1,1,1),h,192,mib=mib),earned,missing)


def solve(tool,raw,earned,path):
    run = subprocess.run([tool,'--directional'],input=raw,capture_output=True,text=True)
    stats = run.stderr.splitlines()
    metrics = {k:int(v) for k,v in (s.split('=') for s in stats[0].split())}
    result = 'ok'
    if run.returncode:
        check(len(stats)>1 and 'memory' in stats[1].lower(),'native failure '+run.stderr)
        result = 'memory'
    else:
        cells = Counter()
        for line in run.stdout.splitlines()[1:]:
            u,i,j,t,v = map(int,line.split())
            u += sum(w for x,w in zip((i,j,t),earned) if x==1)
            cells[u,i,j,t] += v
        path.write_text(json.dumps([[*k,v] for k,v in sorted(cells.items())])+'\n')
    print(path.stem,result,metrics,flush=True)
    return path.stem,result,metrics['work'],metrics['peak'],metrics['elapsed_ns']


def acquire(data,out,build,names):
    tool = build/'test_topology_family_joint_chain'
    work = []
    for name in names:
        raw,free,earned,missing = request(data,out,name)
        work.append(solve(tool,raw,earned,out/f'charts/{name}.json'))
        if work[-1][1]=='ok':
            work.append(solve(tool,free,(),out/f'charts/{name}-free.json'))
    table(out/'d2-cost.tsv','query status work bytes nanoseconds',work)


def recover(x,y,released,h):
    """Replace (3,2,3) at one named leaf by the actual (3,2,1).

    Removing that leaf leaves a root state in the closed chain alphabet.
    When its first color is 1, its third color is necessarily 2. Changing
    the first leaf component from 2 to 3 then saves one on the first mark,
    and fixing the third at 1 necessarily adds one on the third. In all
    other states the first change has no effect. Apply the identity before
    projecting out the old credit, ban count or any of the scores.
    """
    result = Counter(x)
    for hist,sign in ((released,1),(y,-1)):
        for (u,i,j,t),v in hist.items():
            if score((i,j,t+1))<=h:
                result[u,i,j,t+1] += sign*v
    check(min(result.values())>=0,'negative recovered coefficient')
    return +result


if __name__=='__main__':
    data,out,build = map(Path,sys.argv[1:4])
    names = [r['query'] for r in records(PUB/'A29-B29/d2-plan.tsv')]
    acquire(data,out,build,names)
