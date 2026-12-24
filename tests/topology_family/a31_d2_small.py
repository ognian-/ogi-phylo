"""Named controls for A31's weighted, flagged credit tails."""
from collections import Counter
from functools import cache
from pathlib import Path
import json
import sys

from a19_d2_small import all_trees, literal
from a24_d2 import PALETTE, text
from a25_joint_profile import direction
from a29_d2 import check, score
from a29_d2_exchange import payment


def verify(tool,labels,events,population,cap):
    weight = 4 if cap==255 and labels[-1]<10 else 1
    work = 0
    for h in (range(4) if weight==4 else (4,) if len(labels)==12 else range(3) if cap==255 else range(2)):
        for floor in (0,1,3):
            data = text(labels,events,(1,1,weight),h,cap,mib=240)
            for code in ((0,4) if weight==4 else (0,2,3,4,6,7) if h==4 else (0,)):
                raw = f'{floor+32*code} '+data
                if tool:
                    hist,stats = direction(tool,raw)
                    memo[raw] = [stats['work'],[[*k,v] for k,v in sorted(hist.items())]]
                w,rows = memo[raw]
                def visible(k):
                    c = k[0]%16 if cap==255 else k[0]
                    price = payment(*k[1:]) if weight==4 else score(k[1:])
                    n = code%4
                    return k[0]<cap and c+k[1:1+n].count(1)>=floor+n and price<=h
                check(rows==[[*k,v] for k,v in sorted(population.items()) if visible(k)],
                      'flagged native result differs from the literal count')
                work += w
    return work


def eight(tool):
    labels = [0,2,1,3,3,8,2,0]
    events = [(3,1,32),(6,0,1),(24,0,18),(96,0,65),(7,1,0),(28,0,255),(31,0,1)]
    marks = [tuple(sum(1<<j for j,k in enumerate(labels) if PALETTE[k][a]==v)
                   for v in (1,2)) for a in range(3)]
    order = Counter()
    for inner in all_trees(127,set()):
        cuts = set()
        q = tuple(literal((inner,7),i,j,cuts)[0] for i,j in marks)
        c = int(bool(cuts & {3,7}))+sum(k for x,m,k in events if x in cuts)
        order[c,*q] += 1
    check(sum(order.values())==10395 and any(k[0]>=255 for k in order)
          and any(112<=k[0]<255 for k in order),'inactive trigger controls')
    print('eight tips',sum(order.values()),'native work',verify(tool,labels,events,order,255))


def special(tool):
    labels = [0,0,1,2,3,7,10,13]
    events = [(3,1,0),(6,0,2),(65,0,1),(68,0,2),(96,0,1),(7,1,0),(112,0,32)]
    colors = list(PALETTE)+[(3,2,1),(1,2,3),(1,3,3),(1,2,1)]
    marks = [tuple(sum(1<<j for j,k in enumerate(labels) if colors[k][a]==v)
                   for v in (1,2)) for a in range(3)]
    order = Counter()
    for inner in all_trees(127,set()):
        cuts = set()
        q = tuple(literal((inner,7),i,j,cuts)[0] for i,j in marks)
        c = int(bool(cuts & {3,7}))+sum(k for x,m,k in events if x in cuts)
        order[c,*q] += 1
    check(sum(order.values())==10395 and any(k[0]>=32 and score(k[1:])==0 for k in order)
          and any(3<=k[0]<32 and score(k[1:])==1 for k in order),'inactive exceptional panels')
    print('special',sum(order.values()),'native work',verify(tool,labels,events,order,32))


def rotated(tool,profile):
    labels = [0,0,1,2,3,profile,13,14]
    events = [(3,1,32),(6,0,18),(65,0,1),(68,0,2),(96,0,65),(7,1,0),(112,0,255)]
    colors = list(PALETTE)+[(3,2,1),(1,2,3),(1,3,3),(1,2,1),(1,1,1)]
    marks = [tuple(sum(1<<j for j,k in enumerate(labels) if colors[k][a]==v)
                   for v in (1,2)) for a in range(3)]
    order = Counter()
    for inner in all_trees(127,set()):
        cuts = set()
        q = tuple(literal((inner,7),i,j,cuts)[0] for i,j in marks)
        c = int(bool(cuts & {3,7}))+sum(k for x,m,k in events if x in cuts)
        order[c,*q] += 1
    check(sum(order.values())==10395 and any(k[0]>=255 and score(k[1:])<=1 for k in order)
          and any(64<=k[0]<255 and score(k[1:])==1 for k in order),'inactive rotated panels')
    print('rotated',sum(order.values()),'native work',verify(tool,labels,events,order,255))


def matched():
    # The six-tip exterior-only test cannot miss an obstruction with
    # two non-pendant exterior alternatives. Both interior classes are
    # then singleton. At seven tips one of them can be a pair.
    x,a,b = 7,25,102
    answer = Counter()
    for inner in all_trees(63,set()):
        cuts = set()
        cost = literal((inner,6),a,b,cuts)[0]
        if x not in cuts:
            continue
        exterior = 24 not in cuts and 31 not in cuts
        mismatch = 24 not in cuts and 31 in cuts and 6 not in cuts
        check((cost>2)==(exterior or mismatch),'matched obstruction failed')
        answer[exterior,mismatch] += 1
    check(len(answer)==3 and sum(answer.values())==45,'missing seven-tip controls')
    print('seven tips, exterior failures, unmatched interiors, retained',
          answer[True,False],answer[False,True],answer[False,False])


def subset(colors,events):
    # All named binary resolutions, anchored at the last tip.
    fees = {x:c for x,m,c in events}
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
                        ans[u,t,i+j+fees.get(mask,0)] += v*w
            left = (left-1)&mask
        return ans
    order = Counter()
    for (x,t,k),v in rooted((1<<(len(colors)-1))-1).items():
        price = tuple(z+(not s&d) for z,s,d in zip(t,x,PALETTE[colors[-1]]))
        order[k,*price] += v
    rooted.cache_clear()
    return order


def panels(tool):
    colors = [0]*5+[1,1,1,2,3]
    events = [(3,0,33),(12,0,18),(48,0,65),(192,0,255)]
    order = subset(colors,events)
    check(sum(order.values())==2027025 and any(k[2]==5 and payment(*k[1:])==3
                                              for k in order),'missing fifth change')
    print('ten tips',sum(order.values()),'native work',verify(tool,colors,events,order,255))
    # Every certified interior is small in score even when both minority
    # sizes exceed four. The two outside characters are complements here.
    colors = [1]*5+[3]*5+[0,2]
    events = [(3,0,2),(96,0,1),(1023,0,32)]
    order = subset(colors,events)
    check(sum(order.values())==654729075 and any(32<=k[0]<255 and payment(*k[1:])<=3
                                                 for k in order),'missing broad interior')
    print('twelve tips',sum(order.values()),'native work',verify(tool,colors,events,order,255))
    for j,(x,y) in enumerate(((1,2),(0,1),(2,3))):
        colors = [x]*6+[y]*6
        if j==0:
            colors[0],colors[6] = 0,3
        elif j==1:
            colors[6],colors[7] = 2,3
        else:
            colors[0] = 0
        events = [(65,0,1),(130,0,2),(260,0,1),(31,0,32)]
        order = subset(colors,events)
        check(sum(order.values())==654729075 and any(k[0]==3 and k[j+1]==6 and min(k[1:])>=1
                                                     for k in order),'missing sixth change')
        print('sixth change',j,sum(order.values()),'native work',verify(tool,colors,events,order,32))


if __name__=='__main__':
    path = Path(sys.argv[1])/'literal.json'
    tool = Path(sys.argv[2]) if len(sys.argv)>2 else None
    memo = {} if tool else json.loads(path.read_text())
    eight(tool)
    special(tool)
    rotated(tool,7)
    rotated(tool,9)
    matched()
    panels(tool)
    check(len(memo)==150,'missing literal results')
    if tool:
        path.write_text(json.dumps(memo,sort_keys=True)+'\n')
