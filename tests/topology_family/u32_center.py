"""Retrospective three-way centroid chart. The charged exterior is an extra tip.

Select one centroid per unrooted tree and choose the largest of its
incident branches as the last operand. Only the two smaller branches
need pairing. All joins occur before reorientation to the physical UA.
"""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from copy import copy
from pathlib import Path
from time import process_time_ns, perf_counter_ns

from campaign import table
from optimal import check
from u29_region import encode, leaves, nodes, pair, soft
from u30_run import rows
from u30_suffix import Chart, Node, Refusal, expand, trace
from u31_check import digest
from u31_windows import Local

BILL = "outside products checks front floor unions probes exact verify"
HEAD = "region prefix cap ceiling bounded "+BILL+" total status score trees nodes roots sha256"


def orient(t,ua):
    # Suppress the auxiliary root, direct each split away from the UA.
    all_tips = t[0]
    masks = set()
    for v in nodes(t):
        m = v[0]
        if m != all_tips:
            masks.add(all_tips^m if m&ua else m)
    tips = {b:(b,) for b in leaves(all_tips^ua)}
    for m in sorted(masks-set(tips)):
        children = [x for x in tips if m&x == x]
        check(len(children)==2 and sum(children)==m,"bad interior vertex")
        tips[m] = pair(*(tips.pop(x) for x in children))
    check(list(tips)==[all_tips^ua], "missing physical root")
    return tips[all_tips^ua]


def add(store, mask, m, cost, x, y):
    c = store.get(m)
    if c is None or c.cost>cost:
        store[m] = Node(mask,cost,x.count*y.count,[(x,y)])
    elif cost==c.cost:
        c.count += x.count*y.count
        c.edges.append((x,y))


class Center(Chart):
    def __init__(self,r,cap,work):
        view = copy(r)
        self.ua = r.all+1
        self.original = r
        view.tips = {**r.tips, self.ua:r.above}
        view.all |= self.ua
        super().__init__(view,cap,work)

    def outside(self,m):
        rest = self.r.all^m
        if rest not in self.suffix:
            self.pay("outside",rest.bit_count()-1)
            self.suffix[rest] = soft(self.r.f,tuple(self.r.tips[b] for b in leaves(rest)))
        return self.suffix[rest]

    def partitions(self):
        full = self.r.all
        n = full.bit_count()
        def eligible(m):
            twice = 2*m.bit_count()
            return twice<n or (twice==n and not m&self.ua)
        for c in range(1,full):
            k = c.bit_count()
            if 3*k<n or not eligible(c):
                continue
            other = full^c
            splits = []
            a = (other-1)&other
            while a:
                b = other^a
                if a<b and max((a.bit_count(),a),(b.bit_count(),b)) < (k,c):
                    # Only c could own a bisection since it is maximal.
                    splits.append((a,b))
                a = (a-1)&other
            if splits:
                yield c,splits

    def solve_center(self):
        r = self.r
        join = r.f.join
        cap = self.cap-r.offset
        root = Node(r.all,self.cap,0,[])
        for c,splits in self.partitions():
            last = self.visit((c,))
            if not last:
                continue
            rest = r.all^c
            fixed,floor = self.outside(rest)
            minimum = min(z.cost for _,z in last)
            front = {}
            for a,b in splits:
                left = self.visit((a,))
                if not left:
                    continue
                right = self.visit((b,))
                for x,u in left:
                    for y,v in right:
                        if u.cost+v.cost+minimum>cap:
                            continue
                        self.pay("front",1)
                        p,d = join(x,y)
                        cost = u.cost+v.cost+d
                        if cost+minimum>cap:
                            continue
                        self.pay("floor",1)
                        if cost+floor+join(p,fixed)[1]<=cap:
                            add(front,rest,p,cost,u,v)
            if not front:
                continue
            # At equal inside price, the OR of the candidate Fitch sets
            # can only decrease the charged mismatch. Reject strict excess.
            by = defaultdict(list)
            for x,y in last:
                by[y.cost].append((x,y))
            groups = []
            for price,values in sorted(by.items()):
                allowed = 0
                if len(values)>2:
                    self.pay("unions",len(values)-1)
                    for x,_ in values:
                        allowed |= x
                groups.append((price,allowed,values))
            for p,l in sorted(front.items(),key=lambda z:z[1].cost):
                for price,allowed,values in groups:
                    subtotal = l.cost+price
                    if subtotal>cap:
                        break
                    if allowed:
                        self.pay("probes",1)
                        if subtotal+join(p,allowed)[1]>cap:
                            continue
                    for y,z in values:
                        self.pay("exact",1)
                        value = subtotal+join(p,y)[1]
                        if value<cap:
                            cap = value
                            root = Node(r.all,cap+r.offset,0,[])
                        if value==cap:
                            root.edges.append((l,z))
                            root.count += l.count*z.count
        check(root.count>0,"no centroid answer")
        def first(x):
            return pair(*map(first,x.edges[0])) if x.edges else (x.mask,)
        self.pay("verify",self.original.size)
        check(self.original.price(orient(first(root),self.ua))==root.cost,"incorrect orientation")
        return [root]


def run(folder, factor, report):
    regraft = {z["region"]:z for z in rows(folder/"runs.tsv") if z["arm"]=="PR"}
    pre = defaultdict(list)
    for z in rows(folder/"ledger.tsv"):
        if z["arm"]=="PR":
            pre[z["region"]].append(z)
    results,graph,times = [],[],[]
    for raw in rows(folder/"inputs.tsv"):
        r = Local(raw)
        name = r.name
        z = pre[name][-2]
        prefix,cap = int(z["work"]),int(z["score"])
        budget = factor*r.quota
        cpu,wall = process_time_ns(),perf_counter_ns()
        engine = Center(r,cap,budget-prefix)
        done,score,count,lines,heads,sha = False,cap,0,[],"-","-"
        try:
            root, = engine.solve_center()
            lines,heads = trace([root])
            done,score,count = True,root.cost,root.count
        except Refusal:
            pass
        times.append((name,process_time_ns()-cpu,perf_counter_ns()-wall))
        if done:
            trees = expand(lines,heads,engine.r.all)
            named = {orient(t,engine.ua) for t in trees}
            check(len(trees)==len(named)==count and all(r.price(t)==score for t in named),
                  "invalid three-way return")
            sha = digest(named)
        work = prefix+engine.meter.total()
        check(work<=budget and set(engine.meter)<=set(BILL.split()),"center overdraft")
        result = (name,prefix,cap,budget,regraft[name]["status"],*(engine.meter[k] for k in BILL.split()),
                  work,"complete" if done else "refused",score,count,len(lines),heads,sha)
        print(name,regraft[name]["status"],result[-6],score,count,work,budget,flush=True)
        results.append(result)
        graph.extend((name,*line) for line in lines)
    table(folder/(report+".tsv"),HEAD,results)
    table(folder/(report+"-dag.tsv"),"region node mask count edges",graph)
    table(folder/(report+"-time.tsv"),"region cpu_ns wall_ns",times)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("--factor",type=int,default=216)
    p.add_argument("--tag",default="center")
    a = p.parse_args()
    run(a.folder,a.factor,a.tag)
