"""Named controls for mixed-side conflicts, signed response recovery and cone faces."""
from collections import Counter
from pathlib import Path
import sys

from a19_d2_small import all_trees,literal
from a24_d2 import PALETTE,check,text
from a24_d2_small import masks
from a25_joint_profile import direction
from a25_joint_small import reject
from a26_joint_blockers import compatible,cover,options,paths
from a26_joint_profile import RADIX
from a26_joint_response import joint,price


def run(tool=None):
    labels = [0,3,1,3,2,3,2,3]
    marks = masks(labels[:-1])
    totals = Counter()
    # Contract the edge separating the first two tips. At two changes,
    # each of two columns demands a different split of the remainder.
    sides = [1|4|8,1|4|16]
    colors = [[1 if a>>j&1 else 2 for j in range(8)]for a in sides]
    left,right = [options(m,[1<<j for j in range(8)],3,3)for m in colors]
    check(left and right and not any(compatible(y,z)for y in left for z in right),
          'missing incompatible cuts')
    check(cover(frozenset({(1,2),(2,3),(1,3)}))==2,'triangle cover')
    lower = paths([(21,234)],(3,12))
    check(lower==1,'missing third path')
    hits = paths_seen = 0
    for tree in all_trees(127,set()):
        costs,cuts = [],set()
        for j,(a,b) in enumerate(marks):
            f,r,_ = literal(tree,a,b,cuts)
            costs.append(f+int(not r & PALETTE[labels[-1]][j]))
        x,y,r,s = (int(bool(cuts & values)) for values in ({3},{12,28},{48},{5,7}))
        c = int(96 in cuts)+int(15 in cuts)+int(7 in cuts)
        totals[c,x,y,r,s,*costs] += 1
        if x:
            hits += 1
            g,h = [literal((tree,7),a,255^a,set())[0] for a in sides]
            check(g>=2 and h>=2 and g+h>=5,'insufficient mixed-side debit')
            check((g>2 or cuts&left) and (h>2 or cuts&right),'lost residual alternative')
            if 12 in cuts:
                paths_seen += 1
                check(h>=2+lower,'overlapping mixed paths')
    check(sum(totals.values())==10395 and hits==945 and paths_seen==105,'missing named cases')
    exact = Counter({k:v for k,v in totals.items() if price('124',k[-3:])<=2})
    raw = []
    for z in range(8):
        (u,w),k = ((0,1),(0,0),(1,0),(1,1))[z//2],z%2
        shift = Counter()
        for (c,x,y,r,s,*q),v in exact.items():
            shift[c+k*y+u*r+w*s,x,*q] += v
        raw.append(shift)
        if tool:
            offers = [(3,0,RADIX),(5,1*w,0),(7,1*w,1),(12,2*k,0),(15,0,1),
                      (28,2*k,0),(48,0,u),(96,0,1)]
            events = [entry for entry in offers if any(entry[1:])]
            result,_ = direction(tool,text(labels,events,(1,1,4),2,2*RADIX-1))
            named = Counter({(a%RADIX,a//RADIX,*q):v for (a,*q),v in result.items()})
            check(named==shift,'wrong native joint response')
    check(joint(raw)==exact,'lost named coefficients')
    altered = [q.copy()for q in raw]
    altered[-1][min(altered[-1])] += 1
    reject(lambda:joint(altered))
    reject(lambda:joint(raw[:-1]))
    print('10395 trees, 945 mixed sides, 105 multiple paths, eight charts, two rejections',
          'native and literal' if tool else 'literal')


if __name__=='__main__':
    run(Path(sys.argv[1])if len(sys.argv)>1 else None)
