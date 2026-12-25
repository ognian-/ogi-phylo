"""Price the complete signed groups before granting more integer work."""

from a19_repack import check
from a24_volume import Factors
from a28_reprice import Results
from a30_data import ADDR
from a31_grid import compatible
from a33_price import Measure
from a33_refine import Node,ACTION
from a34_price import Quotes
from a34_refine import contrast
from a34_reserve import SIGNED
from a35_data import PANEL,initialize

BUDGET = 96
DETAIL = ADDR+' route regions before hierarchy tail moments best'


def run(root,data,states,mode):
    p,cells,effort = initialize(data)
    initial = {a:limit if states[a[0]].pending else 0 for a,limit in p.initial.items()}
    active = {g.address:g for g in p.groups if initial[g.address]}
    print('signed parents',[(n,sum(a[0]==n for a in active)) for n in PANEL],
          'terms',sum(len(g.poly) for g in p.groups),'regions',sum(map(len,cells.values())),flush=True)
    issued = Measure(root,data,p,states,'live-',mode)
    if mode!='ledger':
        issued.fits = Quotes(issued.fits)
    read = mode in ('check','ledger')
    steps = Results(root/'d10-actions.tsv',ACTION,read)
    detail = Results(root/'d10-refined.tsv',DETAIL,read)
    labels = {}
    def offer(a,path,candidates,u,v,start,kind,parent=None):
        members = tuple(c for c in candidates if not c.need&v and not c.ban&u and compatible(c.need,u))
        if not members:
            detail.add((*a,path,0,start,0,'-','-',0))
            labels[a,path] = (0,)*7
            return Node((),u,v,0,(0,{}),{})
        u = u|frozenset.intersection(*(c.need for c in members))
        v = v|frozenset.intersection(*(c.ban for c in members))
        check(not u&v and compatible(u,u),'contradictory signed node')
        raw = min(Factors(297,u,frozenset()).total,sum(c.upper for c in members))
        if parent and (u,v)==(parent.need,parent.ban):
            cert,fees,tail,moment = parent.price,parent.fees,None,raw
        else:
            tail,moment,fees = issued.request((*a,0,path),kind,u,v)
            cert = issued.actual
        one = min(raw,tail if tail is not None else raw)
        two = min(raw,moment)
        best = min(one,two)
        labels[a,path] = raw,one,two,best,best,best,best
        cap = min(start,best)
        detail.add((*a,path,len(members),start,raw,'-' if tail is None else tail,moment,cap))
        return Node(members,u,v,cap,cert,fees)
    roots = {a:offer(a,'r',cells[a],g.need,g.ban,initial[a],'root') for a,g in active.items()}
    def aggregate():
        return {n:min(p.limits[n],sum(node.upper() for a,node in roots.items() if a[0]==n)) for n in PANEL}
    first = aggregate()
    for j in range(1,BUDGET+1):
        parent = aggregate()
        queue = ((x,y,d,a,path,node,kind,m) for a,top in roots.items()
                 for x,y,d,path,node,kind,m in top.menu(parent[a[0]],'r'))
        task = min(queue,default=None)
        if task is None:
            break
        _,_,_,a,path,node,kind,mark = task
        children = []
        for side,(members,u,v) in enumerate(node.split(kind,mark)):
            name = path+str(side)
            child = offer(a,name,members,u,v,node.cap,kind,node)
            children.append((name,child))
        node.kids = tuple(children)
        limits = aggregate()
        check(all(limits[n]<=parent[n] for n in PANEL),'lost signed cap')
        steps.add((j,*a,path,kind,mark,len(node.cells),node.cap,
                   *(t.cap for _,t in children),node.upper(),sum(limits.values())))
    cap = aggregate()
    issued.finish()
    detail.finish()
    steps.finish()
    sheet = Results(root/'d10-groups.tsv',SIGNED,read)
    for g in p.groups:
        a = g.address
        first_cap = roots[a].cap if a in roots else 0
        upper = roots[a].upper() if a in roots else 0
        sheet.add((*a,len(g.poly),g.pieces,effort[a]['products'],effort[a]['slots'],g.mass,initial[a],
                   first_cap,min(upper,cap[a[0]])))
    sheet.finish()
    costs = [r[:-3] for r in contrast(p,issued,roots,initial,cap,labels)]
    return p,issued,roots,first,cap,costs
