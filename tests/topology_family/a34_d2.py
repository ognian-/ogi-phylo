"""Measure the A34 d2 price charts against the same A33 parent and incidence labels."""
from copy import deepcopy
from functools import cache
from pathlib import Path
import json
import sys

from a15_d2_report import table
from a27_joint_profile import domain, transferred
from a27_joint_report import cases
from a29_d2 import (bans, charges, check, encode, local, marked_tips, pair,
                    panel, records, routed, simplify, solve, text)
from a32_d2 import four as old_four
from a33_d2 import PUB, problem as exchange, solve_four

PLAN = PUB/'A34-B34/d2-plan.tsv'
SECONDARY = (14,39,43,18,16,41,89)


@cache
def secondary(data,b):
    parent_row,parent,g,used,minor = domain(data,b)
    children = dict(parent_row['parts'])[parent]
    d = data/'larch3-A27-B27.vrbzyRru/d2'
    drops,jobs,folder = next((h,j,f) for box,h,j,f in cases(d) if box==b)
    base = transferred(parent_row,g,parent,drops,())
    names = json.loads((data/'larch3-A19-B19.eMcgLgLA/d2/names.json').read_text())[str(b)]
    slots = [sum(t for j,t in enumerate(names['units']) if y>>j&1) for y in children]
    cuts = [(x,sum(1<<j for j,v in enumerate(slots) if x&v))
            for x in names['banned'] if sum(v for v in slots if x&v)==x]
    expected = {14:5,39:8,43:8,18:5,16:7,41:10,89:4}
    check(len(cuts)==len(set(cuts))==expected[b],'changed projected bans')
    return base,g,jobs,folder,cuts


def four_secondary(data,b,arm,h):
    base,g,jobs,folder,cuts = secondary(data,b)
    check(arm in ('base','named') and h in (0,1),'secondary price chart')
    a,c = pair(g,'12')
    marks = [deepcopy(g[2]),a,c,deepcopy(g[3])]
    check([m['remove'] for m in marks]==[[574],[121],[23],[274,469]],'changed projection')
    marks[1]['mark'][1:] = marks[1]['mark'][1:][::-1]
    marked_tips(base,marks)
    for old,new in zip(pair(g,'34'),(marks[0],marks[3])):
        check(set(old['mark'][1:])==set(new['mark'][1:]),'different pair reading')
    junction,bonus = simplify(base,marks)
    if b==89:
        # The two fourth-mark sites can both refund the same edge.
        # A bit in the solver mask represents one unit. Keep both
        # of these ordinary grants on the edge in this parent.
        check(bonus==(0,0,1,2),'unexpected fourth-mark credit')
        junction,bonus = simplify(base,marks[:3])
        bonus += (0,)
    check(bonus==(0,0,1,0),'changed credit basis')
    n,pivot,_ = junction
    pure = [(1,)*k+(2,)*(4-k) for k in range(5)]
    def label(j):
        t = tuple(local(*a['mark'][1:],j) for a in marks)
        return 15 if t==(2,3,2,2) else pure.index(t)
    labels = [label(j) for j in range(n+1)]
    check(labels.count(15)==1,'changed exception class')
    labels[n],labels[pivot] = labels[pivot],labels[n]
    grants = encode(junction,None)[1]
    flags = {routed(y,junction):32 for x,y in cuts} if arm=='named' else {}
    floor = {14:11,39:11,43:13,18:13,16:12,41:12,89:14}[b]+h
    # The fourth score has two copies. Acquire at unit weight,
    # then apply the second payment in both assemblies.
    return ('four',floor,text(labels,charges(grants,flags),(floor,4,1),h,32,mib=5184),
            text(labels,[],(0,0,1),h,32,mib=5184),bonus,[])


@cache
def four(data,out,b,arm,h):
    broad = arm in ('wide','loose')
    released = arm in ('release','loose')
    check(b in (3,5) and arm in ('wide','loose','release','exact') and
          (b==3 or broad) and h in (0,1),'unsupported four-mark job')
    p = panel(data,out,b)
    if broad:
        row,axes = p.baseline,p.axes
    else:
        obs,keep = next((o,k) for j,o,k in p.plans.values() if j==2)
        row,axes = p.narrow(obs,keep)
    a,c = pair(axes,'12')
    marks = [deepcopy(next(a for a in axes if a['remove']==[574]))]
    marks += [a,c] if b==3 else [c,a]
    marks.append(deepcopy(next(a for a in axes if a['remove']==[1167])))
    check([m['remove'] for m in marks]==[[574],[121],[23],[1167]],'changed projection')
    marks[1]['mark'][1:] = marks[1]['mark'][1:][::-1]
    marked_tips(row,marks)
    def code(k):
        return tuple(local(*a['mark'][1:],k) for a in marks)
    pure = [(1,)*k+(2,)*(4-k) for k in range(5)]
    special = [j for j in range(p.n+1) if code(j) not in pure]
    check(special==([5] if b==5 else [5,11,72] if broad else [11]) and
          all(code(j)==(2,3,2,2) for j in special),'unverified exception')
    if released:
        for j in special:
            marks[0]['mark'][2] &= ~(1<<j)
        marked_tips(row,marks)
    junction,bonus = simplify(row,marks)
    check(bonus==(int(b==3 and not released),1,1,1),"changed credit basis")
    n,pivot,_ = junction
    labels = [(9 if released else 15) if j in special else pure.index(code(j))
              for j in range(n+1)]
    labels[n],labels[pivot] = labels[pivot],labels[n]
    grants = encode(junction,None)[1]
    flags = {routed(y,junction):32 for x,y in bans(p)}
    check(len(flags)==5,'lost named ban')
    floor = (10 if b==5 else 14 if broad else 13)+h
    mib = 6656 if b==3 else 3520
    return ('four',floor,text(labels,charges(grants,flags),(floor,14+bonus[0],1),h,32,mib=mib),
            text(labels,[],(0,0,1),h,32,mib=mib),bonus,special if released else [])


def problem(data,out,name):
    box,arm,h = name.split('-')
    if box=='91':
        if arm in ('u11','v11'):
            from a34_d2_trigger import filtered
            check(h=='1','invalid trigger budget')
            return filtered(data,out,arm)
        return exchange(data,out,name)
    if arm=='single':
        b = int(box)
        check(b in (3,5) and h=='2','unsupported pure chart')
        raw,free,earned,missing = old_four(data,out,b,arm)
        floor = 15 if b==3 else 11
        check(not missing and earned==(int(b==3),1,1,1),'different refunds')
        mask = sum(v<<i for i,v in enumerate(earned))
        def recode(s,control):
            fields = s.split()
            fields[0] = str(6752<<20)
            fields[4] = str(0 if control else floor)
            fields[5] = str(0 if control else mask)
            fields[7] = h
            return ' '.join(fields)+'\n'
        return 'second',floor,recode(raw,False),recode(free,True),earned,missing
    if int(box) in SECONDARY:
        return four_secondary(data,int(box),arm,int(h))
    return four(data,out,int(box),arm,int(h))


def acquire(data,out,tools,names):
    work = []
    for name in names:
        mode,floor,raw,free,earned,missing = problem(data,out,name)
        run,tool = (solve_four if mode in ('four','joint','second') else solve),tools/mode
        work.append(run(tool,raw,earned,out/f'charts/{name}.json'))
        if work[-1][1]=='ok':
            work.append(run(tool,free,(),out/f'charts/{name}-free.json'))
        table(out/'d2-cost.tsv','query status work bytes nanoseconds',work)


if __name__=='__main__':
    acquire(*map(Path,sys.argv[1:4]),sys.argv[4:] or [r['query'] for r in records(PLAN)])
