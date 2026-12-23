"""Intersect complete A26 proof covers before debiting any whole-address licences."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a19_binary import independent
from a19_repack import ARCHIVES, check, masks, parse, records, table
from a20_allpairs import key
from a22_signed import product
from a23_assemble import PATH, describe
from a23_overlay import FILTER, read_polynomials
from a23_priority import load, save
from a23_signed import audit
from a24_search import rank
from a25_assemble import MAX_PRODUCTS, MAX_TERMS, check_source, disjoint, licensed, subset
from a25_search import TRACE
from a26_focus import TRACE as FOCUS
from a26_outer import TRACE as OUTER, cohort
from a26_queue import ARMS, PREV, prior

NAMES = sum(ARMS.values(),())
PANEL = 'box piece path carrier cells products skipped terms before queue outer best main focus joint'


class Counts:
    """Full physical keys only. Inputs come from pinned A25 or integer replay."""
    def __init__(self):
        self.known = {}

    def add(self,pair,m):
        check(self.known.setdefault(pair,m)==m and m>=0,'conflicting term counts')

    def index(self,path):
        result = defaultdict(dict)
        for r in records(path,FILTER.split()):
            k = key(r)
            pair = parse(r['required']),parse(r['forbidden'])
            check(pair not in result[k] and int(r['coefficient']),'invalid term')
            result[k][pair] = int(r['coefficient'])
            self.add(pair,int(r['mass']))
        return dict(result)

    def count(self,pair):
        if pair not in self.known:
            self.add(pair,audit(*pair))
        return self.known[pair]

    def rows(self,k,poly):
        for (a,b),c in sorted(poly.items(),key=lambda p:tuple(masks(t) for t in p[0])):
            yield *k,c,self.count((a,b)),masks(a),masks(b)

    def volume(self,poly):
        return sum(c*self.count(pair) for pair,c in poly.items())


def overlay(groups,counts):
    def price(name):
        group = groups[name]
        return sum(m for _,_,m in group.values()),sum(len(p) for _,p,_ in group.values()),name
    first,*rest = sorted(groups,key=price)
    cells = dict(groups[first])
    cost = skipped = 0
    for other in rest:
        union = Counter()
        for _,p,_ in groups[other].values():
            union.update(p)
        union = {k:c for k,c in union.items() if c}
        for x,(v,p,m) in list(cells.items()):
            if len(p)*len(union)>MAX_PRODUCTS:
                skipped += 1
                continue
            cost += len(p)*len(union)
            poly = {pair:c for pair,c in product(p,union).items() if counts.count(pair)}
            left = counts.volume(poly)
            check(0<=left<=m,'invalid physical intersection')
            if not left:
                del cells[x]
            elif len(poly)>MAX_TERMS:
                skipped += 1
            elif (left,len(poly))<(m,len(p)):
                cells[x] = v,poly,left
    return first,price(first)[0],cells,cost,skipped


def load_groups(root,name,source,counts):
    groups,paths,ends = {},{},{}
    header = FOCUS if name in ('focus','held') else TRACE
    for r in records(root/f'trace-{name}.tsv',header.split()):
        k = key(r)
        groups[k] = {}
        paths[k] = paths.get(k,'')+r.get('move','F')
        ends[k] = int(r['cells']),int(r['after'])
    filters = counts.index(root/f'filters-{name}.tsv')
    raw = load(root,name)
    check(filters.keys()=={x for x,t in raw.items() if t[-2]},'bad signed index')
    for x,(v,k,child,label,m) in raw.items():
        check(k in groups and x[:2]==k[:2] and x[2].startswith(k[2]+':')
              and child is None and label in (None,x) and subset(v,source[k][0]),'bad branch')
        if v[:2] not in counts.known:
            check(independent(297,*v[:2])==v[2],'raw branch count')
        counts.add(v[:2],v[2])
        poly = filters[x] if label else {v[:2]:1}
        check(all(subset(pair,v) for pair in poly) and 0<m==counts.volume(poly)<=v[2],'unsigned scope')
        groups[k][x] = v,poly,m
    for k,g in groups.items():
        check((len(g),sum(c[-1] for c in g.values()))==ends[k],'incomplete group')
        disjoint([v[:2] for v,_,_ in g.values()])
        yield k,paths[k],g


def load_outer(root,source,counts):
    rows = list(records(root/'trace-outer.tsv',OUTER.split()))
    check([key(r) for r in rows]==list(cohort(source)),'outer order')
    index = counts.index(root/'filters-outer.tsv')
    costs = {key(r):int(r['after']) for r in rows}
    check(index.keys()=={k for k,m in costs.items() if 0<m<source[k][-1]},'missing outer predicate')
    updates = {}
    for r in rows:
        k = key(r)
        v,_,_,_,m = source[k]
        check(m==int(r['before'])>=costs[k]>=0,'outer count')
        if costs[k]<m:
            updates[k] = {}
            if costs[k]:
                poly = index[k]
                check(counts.volume(poly)==costs[k] and all(subset(pair,v) for pair in poly),'outer volume')
                updates[k][k] = v,poly,costs[k]
    fields = 'screens prices strict pivots products terms before after'
    out = []
    for b in [0]+sorted({k[0] for k in costs}):
        group = [r for r in rows if not b or key(r)[0]==b]
        out.append((b,len(group),sum(key(r) in updates for r in group),
                    sum(not costs[key(r)] for r in group),*(sum(int(r[x]) for r in group) for x in fields.split())))
    table(root/'d10-outer.tsv','box roots improved closed '+fields,out)
    return updates


def compact(alternatives):
    """Descendants include all licensed premises of their own exact prefix."""
    return {p:g for p,g in alternatives.items()
            if not any(len(q)>len(p) and q.startswith(p) for q in alternatives)}


def run(root,data):
    source,filters = prior(data)
    other = root.parent/'modes'
    excluded = check_source(other/'excluded.tsv',source)
    stages = [('transfer','base'), ('lift','lift'), ('chain','chain'), ('reserve','reserve')]
    drops = {n:check_source(other/(s+'-excluded.tsv'),source) for n,s in stages}
    reserve = drops['reserve']
    check(reserve<=excluded and all(not reserve&drops[n] for n in ('transfer','lift','chain')),
          'overlapping reserve')
    licensed(excluded-reserve,drops['transfer'],drops['lift'],drops['chain'])
    counts = Counts()
    for v,*_ in source.values():
        counts.add(v[:2],v[2])
    check(counts.index(data/PREV/'proof'/'filters.tsv')==filters,'changed inputs')
    menu = defaultdict(dict)
    for name in NAMES:
        for k,path,g in load_groups(root,name,source,counts):
            check(menu[k].setdefault(path,g)==g,'same prefix with unequal result')
        print('loaded',name,len(menu),flush=True)
    focus = {k:g for field in ('focus','held') for k,path,g in load_groups(root,field,source,counts)}
    check(set(focus)==set(rank(source)[:96]),'follow-up scope')
    outer = load_outer(root,source,counts)
    rows,live,used = [],{},{}
    for k in rank(source):
        v,_,_,label,start = source[k]
        options = compact(menu.get(k,{}))
        branch = min((sum(t[-1] for t in g.values()) for g in options.values()),default=start)
        outside = start
        if k in outer:
            options['outer'] = outer[k]
            outside = sum(t[-1] for t in outer[k].values())
        if not options:
            options['carry'] = {k:(v,filters.get(label,{v[:2]:1}),start)}
        name,best,cells,cost,skipped = overlay(options,counts)
        main = sum(t[-1] for t in cells.values())
        check(main<=best==min(branch,outside)<=start,'bad combination')
        follow = start
        if k in focus:
            follow = sum(t[-1] for t in focus[k].values())
            picked,_,cells,extra,ignored = overlay({'main':cells,'focus':focus[k]},counts)
            if picked=='focus':
                name = picked
            cost += extra
            skipped += ignored
        joint = sum(t[-1] for t in cells.values())
        check(joint<=min(main,follow),'lost prior certificate')
        for x,(w,p,m) in cells.items():
            check(x not in live and 0<m<=w[2] and subset(w,v) and counts.volume(p)==m,'invalid child')
            if m<w[2]:
                used[x] = p
            live[x] = w,k,None,x if m<w[2] else None,m
        rows.append((*k,name,len(cells),cost,skipped,sum(len(t[1]) for t in cells.values()),
                     start,branch,outside,best,main,follow,joint))
        if len(rows)%48==0 and len(rows)<=CAP_LOG:
            print('intersected',len(rows),len(counts.known),flush=True)
    table(root/'portfolio.tsv',PANEL,rows)
    steps = [describe('A25',source),describe('intersection',live)]
    for name,drop in drops.items():
        for x in [x for x,t in live.items() if t[1] in drop]:
            del live[x]
            used.pop(x,None)
        steps.append(describe(name,live))
    table(root/'d10-frontier.tsv',PATH,steps)
    save(root,18,live)
    table(root/'filters.tsv',FILTER,(r for k in sorted(used) for r in counts.rows(k,used[k])))
    check(load(root,18)==live and read_polynomials(root/'filters.tsv')==used,'storage round trip')
    boxes = []
    for b in sorted({k[0] for k in source}):
        g = [r for r in rows if r[0]==b]
        keys = [x for x in live if x[0]==b]
        boxes.append((b,len(g),len(keys),sum(len(used.get(x,{})) for x in keys),
                      *(sum(r[i] for r in g) for i in range(-7,0)),sum(live[x][-1] for x in keys)))
    table(root/'d10-boxes.tsv','box parents regions terms before queue outer best main focus joint effective',boxes)
    print('surviving',steps[-1][1:3],steps[0][-1]/steps[-1][-1],flush=True)


CAP_LOG = 192
if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args=p.parse_args()
    run(args.root,args.data)
