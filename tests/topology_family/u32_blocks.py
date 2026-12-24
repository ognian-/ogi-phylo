"""Retrospective trivalent price screening. All three groups pay exact inside costs."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from time import process_time_ns

from campaign import table
from optimal import check
from u29_region import pair
from u30_run import rows
from u30_suffix import Node, expand, trace
from u31_check import digest
from u31_windows import Local
from u32_center import Center, BILL, orient, add


class Screened(Center):
    def groups(self,m):
        if m not in self.by:
            groups = defaultdict(list)
            for x,row in self.visit((m,)):
                groups[row.cost].append((x,row))
            out = []
            for price,values in sorted(groups.items()):
                allowed = 0
                self.pay("unions",len(values)-1)
                for x,_ in values:
                    allowed |= x
                out.append((price,allowed,values))
            self.by[m] = out
        return self.by[m]

    def solve_center(self):
        r = self.r
        join = r.f.join
        self.by = {}
        cap = self.cap-r.offset
        root = Node(r.all,self.cap,0,[])
        for c,splits in self.partitions():
            last = self.groups(c)
            if not last:
                continue
            rest = r.all^c
            minimum = last[0][0]
            front = {}
            for a,b in splits:
                left,right = self.groups(a), self.groups(b)
                for f,l,xs in left:
                    for g,h,ys in right:
                        if f+g+minimum>cap:
                            break
                        self.pay("front",1)
                        p,d = join(l,h)
                        if f+g+minimum+d>cap:
                            continue
                        for q,w,_ in last:
                            if f+g+d+q>cap:
                                break
                            self.pay("floor",1)
                            if f+g+d+q+join(p,w)[1]<=cap:
                                # For three Fitch sets a site costs zero if all
                                # intersect, one if just a pair does and two
                                # otherwise. Enlarging sets can only help.
                                if len(xs)==len(ys)==1:
                                    add(front,rest,p,f+g+d,xs[0][1],ys[0][1])
                                else:
                                    for x,u in xs:
                                        for y,v in ys:
                                            self.pay("front",1)
                                            m,cost = join(x,y)
                                            if f+g+cost+minimum<=cap:
                                                add(front,rest,m,f+g+cost,u,v)
                                break
            for p,l in sorted(front.items(),key=lambda z:z[1].cost):
                for price,allowed,values in last:
                    subtotal = l.cost+price
                    if subtotal>cap:
                        break
                    if len(values)>1:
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
        check(root.count>0,"empty chart")
        def first(x):
            return pair(*map(first,x.edges[0])) if x.edges else (x.mask,)
        self.pay("verify",self.original.size)
        check(self.original.price(orient(first(root),self.ua))==root.cost,"incorrect orientation")
        return [root]


def run(folder):
    findings,graph,clock = [],[],[]
    source = rows(folder/"inputs.tsv")
    reference = {z["region"]:z for z in rows(folder/"center.tsv")}
    reference.update({z["region"]:z for z in rows(folder/"larger/center.tsv")})
    for raw in source:
        r = Local(raw)
        z = reference[r.name]
        cost = int(z["prefix"])
        cap = int(z["cap"])
        start = process_time_ns()
        engine = Screened(r,cap,4096*r.quota-cost)
        result, = engine.solve_center()
        lines,heads = trace([result])
        clock.append((r.name,process_time_ns()-start))
        total = cost+engine.meter.total()
        trees = expand(lines,heads,engine.r.all)
        names = {orient(t,engine.ua) for t in trees}
        check(result.count==len(trees)==len(names)==int(z["trees"]) and result.cost==int(z["score"])
              and digest(names)==z["sha256"],"changed named set")
        fields = (r.name,r.size,int(z["total"]),total,216*r.quota,int(total<=216*r.quota),
                  result.cost,result.count,*(engine.meter[k] for k in BILL.split()),heads,digest(names))
        print(*fields[:8],flush=True)
        findings.append(fields)
        graph.extend((r.name,*line) for line in lines)
    table(folder/"blocks.tsv","region n prior total cap fits score count "+BILL+" roots sha256",findings)
    table(folder/"blocks-dag.tsv","region node mask count edges",graph)
    table(folder/"blocks-time.tsv","region cpu_ns",clock)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    run(p.parse_args().folder)
