"""Refine active signed groups by priced displays, preserving all ancestor caps."""
from types import SimpleNamespace
from time import process_time_ns, monotonic_ns
from dataclasses import dataclass

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a27_events import coupling
from a27_soft import strengthen
from a28_cut_display import Proposer
from a28_reprice import Results
from a30_data import ADDR
from a31_grid import compatible
from a31_groups import minimum
from a33_groups import initial_bank
from a33_frontier import RANKS, GROW
from a33_price import Measure

BUDGET = 48
DEPTH = 12
ACTION = 'step '+ADDR+' route kind mark members prior first second after total'
DETAIL = ADDR+' route members before tail moment best'


@dataclass
class Node:
    cells:tuple
    need:frozenset
    ban:frozenset
    cap:int
    price:tuple
    fees:dict
    kids:tuple=()

    def upper(self):
        if not self.kids:
            return self.cap
        return min(self.cap,sum(node.upper() for path,node in self.kids))

    def menu(self,limit,path):
        z = min(limit,self.upper())
        if not z or len(path)>DEPTH:
            return
        if self.kids:
            for label,kid in self.kids:
                yield from kid.menu(z,label)
        elif self.fees:
            mark = min(self.fees,key=lambda x:(-self.fees[x],x))
            check(mark not in self.need|self.ban and compatible(self.need,[mark]),
                  'bad display choice')
            yield -z,-self.cap,len(path),path,self,'display',mark
        elif len(self.cells)>1:
            yield -z,-self.cap,len(path),path,self,'regions',0

    def split(self,kind,mark):
        if kind=='display':
            yield self.cells,self.need,self.ban|{mark}
            yield self.cells,self.need|{mark},self.ban
        else:
            m = len(self.cells)//2
            yield self.cells[:m],self.need,self.ban
            yield self.cells[m:],self.need,self.ban


class LiveQuotes:
    """A proposal can use penalized slack on any row, even an inconsistent region.

    The exact replay uses the ordinary A31 signed price reader. The slack
    variable is absent from both this certificate and the replayed model.
    """
    def __init__(self,writer):
        self.writer = writer

    def post(self,address,need,ban,rows):
        writer = self.writer
        s = writer.s
        n = address[0]
        parent = writer.panel.keys[n]
        outer = s.panel[parent]
        check(outer[0][0]<=need and outer[0][1]<=ban and not need&ban,'foreign subdomain')
        start,wall = process_time_ns(),monotonic_ns()
        s.panel[parent] = ((need,ban,*outer[0][2:]),*outer[1:])
        try:
            s.setup(n)
            check(s.k==parent,'wrong parent')
            q,_ = coupling(s)
            strengthen(q,writer.model,s.b,need)
            index = {i:j for j,i in enumerate(s.b.copies)}
            first = len(q.rows)
            for body,rhs in rows:
                q.rows.append((tuple((index[i],c) for i,c in body),rhs))
            obj = q.objective+[0]*(len(q.bounds)-len(q.objective))
            solver = Proposer(q,obj)
            _,pivots,weights = solver.solve(q.bounds)
            cert = q.prove(weights)
            extra = sum(k>=first for k in weights)
            writer.fees.add((*address,'local',len(q.bits),0,len(rows),len(q.rows),pivots,
                             len(weights),extra,cert[0],terms(cert[1]),terms(weights)))
            writer.times.add((*address,process_time_ns()-start,monotonic_ns()-wall))
            return cert
        finally:
            s.panel[parent] = outer

    def finish(self):
        self.writer.finish()


def price(root,data,mode,p,states,initial,regions):
    transferable = [(tuple(parse_terms(r['row']).items()),int(r['bound'])) for name in RANKS
                    for r in records(root/name/'grown.tsv',GROW.split())]
    walks = {}
    for n in p.ranks:
        base = states[n].bank if n in states else initial_bank(data,n)
        walks[n] = SimpleNamespace(bank=list(dict.fromkeys([*base,*transferable])))
    billed = Measure(root,data,p,walks,'live-',mode)
    if mode=='fit':
        billed.fits = LiveQuotes(billed.fits)
    checking = mode in ('check','ledger')
    steps = Results(root/'d10-actions.tsv',ACTION,checking)
    detail = Results(root/'d10-refined.tsv',DETAIL,checking)
    roots = {}
    root_caps = {}
    leaves = {}

    def offer(a,path,cells,u,v,initial,label,prev=None):
        members = tuple(c for c in cells if not c.need&v and not c.ban&u and compatible(c.need,u))
        if not members:
            detail.add((*a,path,0,initial,'-','-',0))
            return Node((),u,v,0,(0,{}),{})
        u = u|frozenset.intersection(*(c.need for c in members))
        v = v|frozenset.intersection(*(c.ban for c in members))
        check(not u&v and compatible(u,u),'invalid signed intersection')
        raw = min(initial,sum(c.upper for c in members),Factors(297,u,frozenset()).total)
        if prev is not None and (u,v)==(prev.need,prev.ban):
            cert,fees = prev.price,prev.fees
            tail = None
            moment = raw
        else:
            tail,moment,fees = billed.request((*a,0,path),label,u,v)
            cert = billed.actual
        cap = minimum(raw,tail,moment)
        detail.add((*a,path,len(members),initial,'-' if tail is None else tail,moment,cap))
        return Node(members,u,v,cap,cert,fees)

    for g in p.groups:
        a = g.address
        n = a[0]
        if not initial[a] or n in states and not states[n].pending:
            continue
        node = offer(a,'r',regions[a],g.need,g.ban,initial[a],'root')
        roots[a] = node
        root_caps[a] = node.cap
        leaves[a,'r'] = node

    def aggregate():
        return {n:min(p.limits[n],sum(node.upper() for a,node in roots.items() if a[0]==n))
                for n in p.ranks}

    for index in range(1,BUDGET+1):
        parent = aggregate()
        queue = ((x,y,d,a,path,node,kind,m) for a,top in roots.items()
                 for x,y,d,path,node,kind,m in top.menu(parent[a[0]],'r'))
        task = min(queue,default=None)
        if task is None:
            break
        _,_,_,a,path,node,kind,mark = task
        children = []
        check(leaves.pop((a,path)) is node,'repeated branch')
        for side,(members,u,v) in enumerate(node.split(kind,mark)):
            name = path+str(side)
            child = offer(a,name,members,u,v,node.cap,kind,node)
            leaves[a,name] = child
            children.append((name,child))
        node.kids = tuple(children)
        limits = aggregate()
        check(all(limits[n]<=parent[n] for n in p.ranks),'failed recombination')
        steps.add((index,*a,path,kind,mark,len(node.cells),node.cap,
                   *(t.cap for _,t in children),node.upper(),sum(limits.values())))
    cap = aggregate()
    billed.finish()
    detail.finish()
    steps.finish()
    return billed,roots,leaves,root_caps,cap
