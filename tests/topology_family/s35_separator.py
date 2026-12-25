"""Existence and one physical witness for three incident query branches.

Positions are masks on the bag tree. We never enumerate a marker pattern,
a pivot or a choice of color for each of the external components.
"""
from dataclasses import dataclass

from optimal import check
from s34_separator_oracle import Signed


def bits(mask):
    while mask:
        x = mask & -mask
        yield x.bit_length()-1
        mask ^= x


def label(mask, parts):
    for i,x in enumerate(parts):
        if not mask & ~x:
            return i
    return None


@dataclass(frozen=True)
class Decision:
    reason: str
    core: int
    open_label: int
    pivots: int = 0
    side: int = -1
    third: int = -1

    def __bool__(self):
        return bool(self.pivots)


class Joint(Signed):
    def __init__(self,rows,signal=0):
        super().__init__(rows,signal)
        self.ua = 1<<self.n
        self.tips = self.ua-1
        self.m = len(self.edge)
        self.all = (1<<self.m)-1
        self.subtree = [0]*self.m
        self.parent = [None]*self.m
        self.fixed = [(sum(x),sum(y)) for x,y in self.own]
        self.fixed[0] = self.fixed[0][0]|self.ua,self.fixed[0][1]
        for j in reversed(range(self.m)):
            self.subtree[j] = (1<<j)|sum(self.subtree[i] for i in self.below[j])
            for i in self.below[j]:
                self.parent[i] = j

    def query(self,a,b,present=(),absent=()):
        if not (a>0 and b>0 and not a&b and (a|b)<self.ua):
            raise ValueError("two nonempty disjoint named daughter masks required")
        on,off = set(present),set(absent)
        if on&off or not (on|off)<=self.marks.keys():
            raise ValueError("invalid marker locks")
        return (a,b,self.universe^(a|b)),on,off

    def decide(self,a,b,*,present=(),absent=()):
        parts,on,off = self.query(a,b,present,absent)
        center = self.all
        free = [0,0,0]
        waive = set()
        for i in range(1,self.m):
            e = self.edge[i]
            must = self.marks[e]>1 or e in on
            if e in off:
                if must:
                    return Decision("repeated",0,-1)
                continue
            u,v = label(e,parts),label(self.universe^e,parts)
            if u is not None:
                center &= ~self.subtree[i]
                free[u] |= 1<<self.parent[i]
            elif v is not None:
                center &= self.subtree[i]
                free[v] |= 1<<i
            elif must:
                return Decision("crossing",0,-1)
            else:
                crossing = [j for j,x in enumerate(parts) if x&e and x&~e]
                if len(crossing)==1:
                    waive.add(crossing[0])
        check(center and len(waive)<=1,"inconsistent center")
        waived = next(iter(waive),-1)
        hard = [[0,0] for _ in parts]
        for i in bits(center):
            for j,x in enumerate(parts):
                for c in (0,1):
                    if x & self.fixed[i][c]:
                        hard[j][c] |= 1<<i
        internal = [self.subtree[i]&center for i in bits(center)
                    if i and center>>self.parent[i]&1]
        failed = "colors"
        for z in range(3):
            x,y = (z+1)%3,(z+2)%3
            for c in (0,1):
                if hard[x][1-c] or hard[y][1-c]:
                    continue
                failed = "pivot"
                # Put the two homogeneous regions on c. Any third-region
                # ports can move to 1-c, removing constraints on side c.
                l = hard[x][c]|(free[x]&center)
                r = hard[y][c]|(free[y]&center)
                rest = hard[z][c]
                allowed = center
                for inside,outside in ((l,r|rest),(r,l|rest),(l|r,rest)):
                    for cut in internal:
                        if inside&cut and inside&~cut:
                            if outside&cut:
                                allowed &= cut
                            if outside&~cut:
                                allowed &= ~cut
                    if not allowed:
                        break
                if allowed:
                    return Decision("yes",center,waived,allowed,c,z)
        return Decision(failed,center,waived)

    def witness(self,a,b,*,present=(),absent=()):
        """Display every available pure-side edge and realize projected splits."""
        parts,on,off = self.query(a,b,present,absent)
        result = self.decide(a,b,present=on,absent=off)
        if not result:
            raise ValueError("empty section")
        center = result.core
        pivot = next(bits(result.pivots))
        # Recover the selected components in parent-before-child order.
        group = [0]*self.m
        pieces = {0:[]}
        attach = {}
        for i in range(self.m):
            if i:
                j,e = self.parent[i],self.edge[i]
                if e in off or (center>>i&1 and center>>j&1):
                    group[i] = group[j]
                else:
                    group[i] = i
                    pieces[i] = []
                    c = 0
                    if center>>i&1 or center>>j&1:
                        tag = label(e if center>>j&1 else self.universe^e,parts)
                        check(tag is not None,"mixed exterior")
                        c = result.side ^ int(tag==result.third)
                    attach[i] = c
            pieces[group[i]].append(i)
        required = {a,b,a|b,self.tips}
        def split(x):
            if x&self.ua:
                x ^= self.universe
            if x.bit_count()>1:
                required.add(x)
        for root,nodes in pieces.items():
            p = pivot if root==group[pivot] else root
            colors = [0,0]
            for i in nodes:
                for c in (0,1):
                    colors[c] |= self.fixed[i][c]
                for j in self.below[i]:
                    if j in attach:
                        colors[attach[j]] |= self.edge[j]
            if root:
                colors[attach[root]] |= self.universe^self.edge[root]
                split(self.edge[root])
            check(sum(colors)==self.universe,"bad color partition")
            split(colors[0])
            for i in nodes:
                if i!=root:
                    side = self.edge[i] ^ (self.universe if self.subtree[i]>>p&1 else 0)
                    for color in colors:
                        split(color&side)
        live = {1<<i for i in range(self.n)}
        name = []
        for m in sorted(required):
            if m.bit_count()==1:
                continue
            kids = sorted(x for x in live if x&m==x)
            check(len(kids)>=2 and sum(kids)==m,"incompatible projection")
            x = kids[0]
            for y in kids[1:]:
                x |= y
                name.append(x)
            live.difference_update(kids)
            live.add(m)
        check(live=={self.tips} and len(name)==self.n-1,"incomplete witness")
        return tuple(sorted(name))
