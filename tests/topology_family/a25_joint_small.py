"""Regression tests for the directional byte, small-junction split and exact division."""
from collections import Counter
from pathlib import Path
import subprocess
import sys

from a19_d2_small import all_trees,literal
from a24_d2 import PALETTE,check,text
from a24_d2_small import masks
from a25_joint_minor import divide,multiply,project,refine
from a25_joint_profile import direction


def reject(action):
    try:
        action()
    except AssertionError:
        return
    raise AssertionError('accepted invalid input')


def nested():
    # Four named tips on either side of one mandatory edge. Both columns
    # change on both sides, with incompatible splits on the right.
    masks = (0x33, 0x53)
    row = dict(parts=[(255,[1,2,4,8,240]), (240,[16,32,64,128])],
               events=[(255,[]),(240,[])],
               probes=[(j,[1 if x>>i&1 else 2 for i in range(8)],[])
                       for j,x in enumerate(masks)])
    chosen = project(row,255,240,set())
    check(len(chosen)==2, 'missing common path')
    summary, _ = refine(row,240,chosen)
    small = Counter()
    for r in all_trees(240,set()):
        debit = 0
        for x in masks:
            g = literal(r,x,255^x,set())[0]
            debit += g-1
            for l in all_trees(15,set()):
                f = literal(l,x,255^x,set())[0]
                actual = literal((l,r),x,255^x,set())[0]
                check(actual >= f+g, 'overlapping path charge')
        small[0,debit] += 1
    check(small==summary and not small[0,0] and sum(small.values())==15,
          'incompatible grants accepted')


def small(tool):
    nested()
    labels = [0,3,1,3,2,3,2,3]
    marks = masks(labels[:-1])
    events = [(3,0,1),(5,0,2),(6,0,1),(7,1,0),(24,0,3),(31,1,0)]
    counts = Counter()
    for tree in all_trees(127,set()):
        costs, clades = [],set()
        for j,(x,y) in enumerate(marks):
            f,r,_ = literal(tree,x,y,clades)
            costs.append(f+int(not r & PALETTE[labels[-1]][j]))
        single = sum(q for c,t,q in events if c in clades)
        credit = single+int(any(c in clades and t for c,t,q in events))
        counts[credit,*costs]+=1
    check(sum(counts.values())==10395,'missing trees')
    for weights in [(1,2,1),(1,1,1),(2,2,1),(2,1,2)]:
        for h in (1,2):
            expected = Counter({k:v for k,v in counts.items()
                                if sum(max(0,i-2)*w for i,w in zip(k[1:],weights))<=h})
            for prune in (True,False):
                raw = text(labels,events,weights,h,12,prune=prune)
                result,_ = direction(tool,raw)
                check(result==expected,'unexpected directional result')
            if h == 2 and weights==(1,1,1):
                check(any(k[-1]==4 for k in result),'third score four untested')
    for weights,h in [((1,1,0),1),((1,2,1),3)]:
        raw = text(labels,events,weights,h,12)
        failed = subprocess.run([tool,'--directional'],input=raw,capture_output=True,text=True)
        check(failed.returncode==1 and not failed.stdout, 'invalid chart accepted')
    main = Counter({(0,1,2):15,(1,1,2):3,(2,1,1):10})
    scalar = Counter({0:10,1:4,2:2})
    merged = multiply(main,scalar,3)
    check(divide(merged,scalar,3)==main,'wrong quotient')
    reject(lambda: divide(merged,scalar,7))
    reject(lambda: divide(Counter({k:v for k,v in merged.items() if k[0]<4}),scalar,3))
    print('verified 16 charts on 10395 trees, two rejections and three division controls')


if __name__=='__main__':
    small(Path(sys.argv[1]).resolve())
