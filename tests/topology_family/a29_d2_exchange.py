"""Reinstate the real 1179, 574 and 163-group witnesses at tip 11 of box 91."""
from collections import Counter
from copy import deepcopy
from functools import cache

from a21_joint_profiles import local
from a21_joint_run import marked_tips
from a24_d2 import PALETTE, text
from a24_d2_verify import packed
from a28_d2 import Panel, check
from a28_d2_exchange import query


@cache
def source(data):
    out = data/'larch3-A28-B28.6yV6R34x/d2'
    p = Panel(data,out,91)
    marks = [deepcopy(p.axes[j]) for j in (3,0,2)]
    marks[0]['mark'][1:] = marks[0]['mark'][1:][::-1]
    check([m['remove'] for m in marks]==[[1179],[574],[163,771,783,898]],'changed projection')
    marked_tips(p.row,marks)
    check(tuple(local(*a['mark'][1:],11) for a in marks)==(2,3,1),'lost ambiguous tip')
    restricted = deepcopy(p.row)
    next(m for s,m,c in restricted['probes'] if s==574)[11] = 2
    marks[1]['mark'][2] |= 1<<11
    marked_tips(restricted,marks)
    plans = {name[-2:]:(raw,spec) for name,raw,spec in query(p)}
    return p,plans


def request(data,arm,h):
    p,plans = source(data)
    raw,spec = plans[arm[1:]]
    words = list(map(int,raw.split()))
    n = words[2]
    labels = words[10:11+n]
    check(words[4:8]==[1,1,4,2] and n==p.n and labels.count(9)==1,'changed chain labels')
    # The unique 333 label is tip 11 under the old chart's root orientation.
    k = labels.index(9)
    check(arm[0] in ('A','B'),'unknown completion')
    labels[k] = PALETTE.index((2,2,1) if arm[0]=='A' else (3,2,3))
    words[10:11+n] = labels
    words[7] = h
    return ' '.join(map(str,words))+'\n',text(labels,[],(1,1,4),h,192),(),[11]


def payment(i,j,t):
    return max(0,i-2)+max(0,j-2)+4*max(0,t-2)


def restore(x,y,old,h):
    # For 231 vs 221, the middle component differs only when the core
    # state is 112. Then the first and third marks both gain a change.
    result = Counter(x)
    for hist,sign in ((old,1),(y,-1)):
        for (c,i,j,t),v in hist.items():
            if payment(i+1,j,t+1)<=h:
                result[c,i+1,j,t+1] += sign*v
    check(min(result.values())>=0,'negative 91 response')
    return +result


def leaves(hist,spec,h):
    """Retain the same leaf, ban, trigger, primary credit and payment limit."""
    yes,no,test,pairs = spec
    costs = Counter()
    for (c,i,j,t),v in hist.items():
        side,number = divmod(c//32,len(yes)+1)
        if number!=len(yes) or side>=len(pairs):
            continue
        u,trigger = c%16,c//16%2
        paid = payment(i,j,t)
        # A score-one observation here implies the old score was also one.
        if not trigger:
            paid += 2 if 1 in (i,t) else int(j==1)
        for g,(x,y) in enumerate(pairs[side]):
            for slack in range(paid+x+y,h+1):
                costs[g,u,slack,side,trigger] += v
    return costs


class Responses:
    def __init__(self,data):
        self.p,self.plans = source(data)
        self.old = {}
        self.current = {}
        for tag,(raw,spec) in self.plans.items():
            hist = packed(self.p.out/f'charts/91-leaf-{tag}.json')
            self.old[tag] = hist
            cells = leaves(hist,spec,2)
            for k in (0,1):
                self.current[tag,k] = cells.copy()

    def priority(self,parent):
        # The old joint triple is the binding test here. Weight each named
        # branch separately, including the two readings of slot 11.
        tally = Counter()
        for (tag,flag),cells in self.current.items():
            for (g,u,s,side,trigger),v in cells.items():
                if u==11 and not s:
                    tally[tag] += parent.weight[0,g+3*flag,u,s]*v
        return tally

    def update(self,out,arm,h):
        tag = arm[1:]
        spec = self.plans[tag][1]
        def read(k,post=''):
            return packed(out/f'charts/91-{k}{tag}-{h}{post}.json')
        ambiguous = int(arm[0]=='B')
        hist = read('A')
        free = read('A','-free')
        if ambiguous:
            hist = restore(hist,read('B'),self.old[tag],h)
            old_free = packed(self.p.folder/'91-free-2.json')
            free = restore(free,read('B','-free'),old_free,h)
        margin = Counter()
        for (c,i,j,t),v in hist.items():
            margin[0,i,j,t] += v
        check(margin==free,'91 unconditioned margin')
        def distribution(hist):
            by_flag = Counter()
            for (c,i,j,t),v in hist.items():
                for limit in range(payment(i,j,t),h+1):
                    by_flag[c,limit] += v
            return by_flag
        check(not distribution(hist)-distribution(self.old[tag]),'91 old envelope exceeded')
        response = leaves(hist,spec,h)
        current = self.current[tag,ambiguous]
        for key in list(current):
            if key[2]<=h:
                current[key] = min(current[key],response[key])
        # These are upper counts for whole disjoint cells. Never remove a
        # number of presumed individual trees from the old tariff.
        sums = Counter()
        for (_,flag),counts in self.current.items():
            for (g,u,s,side,trigger),v in counts.items():
                sums[g+3*flag,u,s] += v
        return sums
