"""Reprice signed groups after the short integer grants and choose the next display."""
from collections import Counter

from a19_repack import check, records
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a28_reprice import Results
from a30_data import ADDR
from a31_grid import compatible
from a31_report import owner
from a33_refine import Node, ACTION
from a34_data import SOURCE, OLDER
from a34_price import book
from a34_screen import additional
from a34_weights import Readings

BUDGET = 80
SHORT = 32
DETAIL = ADDR+' route members before tail moment old joint signed signed_joint best'
METHODS = 'hierarchy scalar moments both paired signed final'
CONTROL = ('rank box piece path groups decisions fits pivots fit_ns tail_ns moment_ns start '+METHODS)
AUX = 'kind calls refused products slots cpu_ns'


def price(root,data,mode,p,states,initial,regions,*,short=False):
    prefix = 'reserve-' if short else ''
    billed = book(root,data,p,states,prefix or 'live-',mode)
    checking = mode in ('check','ledger')
    steps = Results(root/('d10-'+prefix+'actions.tsv'),ACTION,checking)
    detail = Results(root/('d10-'+prefix+'refined.tsv'),DETAIL,checking)
    weights = None if short else Readings(root,mode)
    roots = {}
    root_caps = {}
    if not short:
        earlier,prior = additional(data)
        local = {owner(r):(int(r['floor']),parse_terms(r['fee'])) for r in records(root/'common-prices.tsv')}
    labels = {}

    def offer(g,path,cells,u,v,initial,label,prev=None):
        a = g.address
        members = tuple(c for c in cells if not c.need&v and not c.ban&u and compatible(c.need,u))
        if not members:
            detail.add((*a,path,0,initial,*(['-']*6),0))
            labels[a,path] = (0,)*7
            return Node((),u,v,0,(0,{}),{})
        u = u|frozenset.intersection(*(c.need for c in members))
        v = v|frozenset.intersection(*(c.ban for c in members))
        check(not u&v and compatible(u,u),'invalid signed intersection')
        f = Factors(297,u,frozenset())
        raw = min(f.total,sum(c.upper for c in members))
        if prev is not None and (u,v)==(prev.need,prev.ban):
            cert,fees = prev.price,prev.fees
            tail = None
            moment = f.total
            extra = (f.total,)*4
        else:
            tail,moment,fees = billed.request((*a,0,path),label,u,v)
            cert = billed.actual
            if short:
                extra = (f.total,)*4
            elif prev is not None:
                saved = prev.price
            elif a[0] in OLDER:
                saved = earlier[a[0],*a[-2:]]
            elif a[0] in SOURCE:
                saved = prior[a]
            else:
                saved = local[a]
            if not short:
                extra = weights.query(g,path,u,v,f,cert,saved)
        one = min(raw,tail if tail is not None else raw)
        two = min(raw,moment)
        both = min(one,two)
        paired = min(both,*extra[:2])
        precise = min(both,extra[2])
        best = min(paired,precise,extra[3])
        labels[a,path] = raw,one,two,both,paired,precise,best
        cap = min(initial,best)
        shown = ('-',)*4 if short else extra
        detail.add((*a,path,len(members),initial,'-' if tail is None else tail,moment,*shown,cap))
        return Node(members,u,v,cap,cert,fees)

    groups = {g.address:g for g in p.groups if initial[g.address]}
    for a,g in groups.items():
        check(states[a[0]].pending,'paid a retired parent')
        node = offer(g,'r',regions[a],g.need,g.ban,initial[a],'root')
        roots[a] = node
        root_caps[a] = node.cap

    def aggregate():
        return {n:min(p.limits[n],sum(node.upper() for a,node in roots.items() if a[0]==n))
                for n in p.ranks}
    for index in range(1,(SHORT if short else BUDGET)+1):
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
            child = offer(groups[a],name,members,u,v,node.cap,kind,node)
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
    if not short:
        weights.finish()
    return billed,roots,root_caps,cap,{} if short else weights.stats,labels


def contrast(panel,billed,roots,initial,post,labels):
    """Fold each reading on exactly the same requested decision tree."""
    visits = Counter()
    seen = set()
    def quote(a,path,t):
        tags = labels[a,path]
        seen.add((a,path))
        if not t.kids:
            return tags
        visits[a[0]] += 1
        children = [quote(a,k,q) for k,q in t.kids]
        combined = tuple(min(x,sum(column)) for x,*column in zip(tags,*children,strict=True))
        return combined

    for n in panel.ranks:
        group = [a for a in roots if a[0]==n]
        if not group:
            continue
        def total(z):
            return min(panel.limits[n],sum(z))
        start = total(initial[a] for a in group)
        costs = [v for k,v in billed.charges.items() if k[0]==n]
        pivots = sum(v[1] for k,phase,v in billed.licences if k[0]==n)
        rows = [tuple(min(q,initial[a]) for q in quote(a,'r',roots[a])) for a in group]
        results = [total(v) for v in zip(*rows,strict=True)]
        h,s,m,b,r,z,f = results
        check(post[n]==f<=min(r,z)<=max(r,z)<=b<=min(s,m)<=max(s,m)<=h<=start,
              'invalid matched signed comparison')
        yield n,*panel.keys[n],len(group),visits[n],len(costs),pivots,*(sum(v[j] for v in costs)
            for j in range(3)),start,*results
    check(seen==labels.keys(),'unread policy counters')
