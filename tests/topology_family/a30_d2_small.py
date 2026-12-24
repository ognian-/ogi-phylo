"""Named small controls, including score five and a mixed-cut obstruction."""
from collections import Counter
from functools import cache
from pathlib import Path
import json
import sys

from a19_d2_small import all_trees, literal
from a24_d2 import PALETTE, text
from a25_joint_profile import direction
from a29_d2 import check, score
from a30_d2_exchange import outside


def compare(tool,labels,events,expected):
    tests = []
    for h in range(4):
        for floor in (0,1,3):
            data = text(labels,events,(1,1,1),h,32,mib=220)
            for code in (0,2,3,4,6,7):
                prefix = code%4
                raw = f'{floor+32*code} '+data
                if tool:
                    hist,stats = direction(tool,raw)
                    memo[raw] = [stats['work'],[[*k,v] for k,v in sorted(hist.items())]]
                work,rows = memo[raw]
                def sufficient(k):
                    return k[0]+k[1:1+prefix].count(1)>=floor+prefix and k[0]<32
                truth = [[*k,v] for k,v in sorted(expected.items())
                         if sufficient(k) and score(k[1:])<=h]
                check(truth==rows,'literal tail disagreement')
                tests.append(work)
    return sum(tests)


def enumerate_eight(tool):
    labels = [0,2,1,3,3,8,2,0]
    events = [(3,1,0),(6,0,1),(24,0,2),(96,0,1),(7,1,0),(28,0,32),(31,0,1)]
    marks = [tuple(sum(1<<j for j,k in enumerate(labels) if PALETTE[k][a]==v)
                   for v in (1,2)) for a in range(3)]
    order = Counter()
    seen = failed = eligible = 0
    a = 0b01011010
    b = 255^a
    triggers = {x:outside(7,x,a,b) for x in (3,7)}
    for inner in all_trees(127,set()):
        seen += 1
        tree = inner,7
        cuts = set()
        q = tuple(literal(tree,i,j,cuts)[0] for i,j in marks)
        c = int(bool(cuts & {3,7}))+sum(k for x,m,k in events if x in cuts)
        order[c,*q] += 1
        payment = literal(tree,a,b,cuts)[0]
        if cuts & triggers.keys():
            if not any(cuts.intersection(xs) for xs in triggers.values()):
                check(payment>=3,'false obstruction')
                failed += 1
            if payment==2:
                eligible += 1
    check(seen==10395 and failed and eligible and any(k[0]>=32 for k in order),
          'inactive literal tests')
    work = compare(tool,labels,events,order)
    print('eight tips',seen,'exclusions',failed,'payment two',eligible,'work',work)


def ten(tool):
    # Literal subset recursion over all labelled bifurcations. For each of
    # the three marks choose a panel where it can cost five on its own.
    work = 0
    for axis,colors in enumerate(((0,1,1,1,1,2,2,2,2,3),
                                  (0,0,0,0,0,1,1,1,2,3),
                                  (0,1,2,2,2,3,3,3,3,3))):
        @cache
        def rooted(mask):
            if mask.bit_count()==1:
                return Counter({(PALETTE[colors[mask.bit_length()-1]],(0,0,0),0):1})
            ans = Counter()
            left = (mask-1)&mask
            while left:
                right = mask^left
                if left<right:
                    for (x,a,i),v in rooted(left).items():
                        for (y,b,j),w in rooted(right).items():
                            u = tuple(s&t or s|t for s,t in zip(x,y))
                            t = tuple(r+z+(not s&d) for r,z,s,d in zip(a,b,x,y))
                            ans[u,t,i+j+int(mask in (3,12,48))] += v*w
                left = (left-1)&mask
            return ans
        order = Counter()
        for (x,t,k),v in rooted(511).items():
            price = tuple(z+(not s&d) for z,s,d in zip(t,x,PALETTE[colors[9]]))
            order[k,*price] += v
        check(sum(order.values())==2027025 and any(k[1+axis]==5 and score(k[1:])==3
                                                  for k in order),'missing fifth change')
        work += compare(tool,colors,[(x,0,1) for x in (3,12,48)],order)
        rooted.cache_clear()
    print('ten tips, 3 panels of 2027025 trees, work',work)


if __name__=='__main__':
    path = Path(sys.argv[1])/'literal.json'
    tool = Path(sys.argv[2]) if len(sys.argv)>2 else None
    memo = {} if tool else json.loads(path.read_text())
    enumerate_eight(tool)
    ten(tool)
    check(len(memo)==288,'missing native literal controls')
    if tool:
        path.write_text(json.dumps(memo,sort_keys=True)+'\n')
