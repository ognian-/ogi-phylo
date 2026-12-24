"""Acquire A32 named d2 credit tails under a metered memory limit."""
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
from a27_joint_profile import domain, pair, transferred
from a27_joint_report import cases
from a28_d2 import bans, charges, routed
from a29_d2 import panel, solve
from a30_d2 import PUB, check, records, tail_request

PLAN = PUB/'A32-B32/d2-plan.tsv'


@cache
def secondary(data,b,arm,h,floor):
    row,parent,g,used,_ = domain(data,b)
    children = dict(row['parts'])[parent]
    n = len(children)
    drop,jobs = next((d,j) for k,d,j,f in cases(data/'larch3-A27-B27.vrbzyRru/d2') if k==b)
    check(jobs=={'12':2,'34':2} and [x['remove'] for x in g[:4]]==[
        [23],[121],[274,469],[574]] and 574 in drop and 574 not in used,
        'changed secondary price basis')
    base = transferred(row,g,parent,drop,())
    a,c = pair(g,'12')
    marks = [c,a,deepcopy(g[3])]
    for k in (0,2):
        marks[k]['mark'][1:] = marks[k]['mark'][1:][::-1]
    marked_tips(base,marks)
    junction,bonus = simplify(base,marks)
    check(bonus==(0,1,0),'changed credit on 23')
    junction = (n,7,junction[2])
    grants = encode(junction,None)[1]
    names = json.loads((data/'larch3-A19-B19.eMcgLgLA/d2/names.json').read_text())[str(b)]
    slots = [sum(t for j,t in enumerate(names['units']) if y>>j&1) for y in children]
    cuts = [sum(1<<j for j,v in enumerate(slots) if x&v) for x in names['banned']
            if sum(v for v in slots if x&v)==x]
    flags = {routed(y,junction):32 for y in cuts}
    check(len(flags)=={52:4,53:5}[b],'missing named bans')
    labels = [tuple(local(*m['mark'][1:],j) for m in marks) for j in range(n+1)]
    check([(j,x) for j,x in enumerate(labels) if x not in PALETTE]==[
        (4,(3,2,1)),(n,(3,2,1))],'changed exception')
    missing = []
    if arm in ('base','pair'):
        labels = [(a,b,2) for a,b,c in labels]
    elif arm=='loose':
        missing = [4,n]
        for j in missing:
            labels[j] = (3,2,3)
    else:
        check(arm in ('exact','wide'),'unsupported secondary labels')
    colors = [(PALETTE+((3,2,1),)).index(label) for label in labels]
    colors[n],colors[7] = colors[7],colors[n]
    events = charges(grants,flags if arm!='base' else {})
    mib = 2432 if arm=='wide' else 1024
    return (f'{128+floor} '+text(colors,events,(1,1,1),h,32,mib=mib),
            '128 '+text(colors,[],(1,1,1),h,32,mib=mib),bonus,missing)


def four(data,out,b,arm):
    p = panel(data,out,b)
    check(arm in ('group','single','block','release'),'unknown four-mark reading')
    relaxed = arm in ('release','block')
    if b==5 and relaxed:
        row,axes = p.baseline,p.axes
    else:
        obs,keep = next((o,k) for j,o,k in p.plans.values() if j==2*relaxed)
        row,axes = p.narrow(obs,keep)
    a,c = pair(axes,'12')
    marks = [deepcopy(next(a for a in axes if a['remove']==[574]))]
    marks += [a,c] if b==3 else [c,a]
    last = [274,469] if arm in ('group','block') else [1167]
    marks.append(deepcopy(next(a for a in axes if a['remove']==last)))
    check([m['remove'] for m in marks]==[[574],[121],[23],last],
          'changed four-mark input')
    marks[1]['mark'][1:] = marks[1]['mark'][1:][::-1]
    missing = []
    if relaxed:
        k = 11 if b==3 else 5
        check(tuple(local(*a['mark'][1:],k) for a in marks)==(2,3,2,2),'changed released tip')
        marks[0]['mark'][2] &= ~(1<<k)
        missing = [k]
    marked_tips(row,marks)
    junction,bonus = simplify(row,marks)
    check(bonus==(int(b==3 and not relaxed),1,1,len(last)),'changed four-mark refund')
    n,pivot,_ = junction
    pure = [(1,)*k+(2,)*(4-k) for k in range(5)]
    labels = [9 if j in missing else pure.index(tuple(local(*a['mark'][1:],j) for a in marks))
              for j in range(n+1)]
    check(not missing or tuple(local(*a['mark'][1:],missing[0]) for a in marks)==(3,3,2,2),
          'incorrect released state')
    labels[n],labels[pivot] = labels[pivot],labels[n]
    grants = encode(junction,None)[1]
    flags = {routed(y,junction):32 for x,y in bans(p)}
    check(len(flags)==5,'lost named ban')
    mib = {5:1536,3:3008}[b] if relaxed else 3712
    return (text(labels,charges(grants,flags),(1,1,1),0,32,mib=mib),
            text(labels,[],(1,1,1),0,32,mib=mib),bonus,missing)


def solve_four(tool,raw,earned,path):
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
            u,*marks,v = map(int,line.split())
            check(len(marks)==4,'missing fourth score')
            u += sum(w for x,w in zip(marks,earned) if x==1)
            cells[u,*marks] += v
        path.write_text(json.dumps([[*k,v] for k,v in sorted(cells.items())])+'\n')
    print(path.stem,result,metrics,flush=True)
    return path.stem,result,metrics['work'],metrics['peak'],metrics['elapsed_ns']


def problem(data,out,r):
    name = r['query']
    box,arm,h = name.split('-')
    floor,prefix = int(r['floor']),int(r['prefix'])
    if r['engine']=='four':
        check(box in ('3','5') and h=='0' and not floor and not prefix,'four-mark input')
        return four(data,out,int(box),arm)
    if box in ('52','53'):
        check(r['engine']=='credit' and not prefix,'unknown A32 projection')
        return secondary(data,int(box),arm,int(h),floor)
    check(r['engine']=='credit' and prefix==2,'unknown A32 request')
    raw,free,bonus,missing = tail_request(data,out,name,128+32*prefix+floor)
    def cap(s,control):
        fields = s.split()
        if control:
            fields[0] = '128'
        fields[1] = str(3712<<20)
        return ' '.join(fields)+'\n'
    return cap(raw,False),cap(free,True),bonus,missing


def acquire(data,out,tool,four_tool,plan=PLAN):
    work = []
    for r in records(plan):
        name = r['query']
        raw,free,earned,_ = problem(data,out,r)
        run,native = (solve_four,four_tool) if r['engine']=='four' else (solve,tool)
        work.append(run(native,raw,earned,out/f'charts/{name}.json'))
        if work[-1][1]=='ok':
            work.append(run(native,free,(),out/f'charts/{name}-free.json'))
        table(out/'d2-cost.tsv','query status work bytes nanoseconds',work)


if __name__=='__main__':
    acquire(*map(Path,sys.argv[1:]))
