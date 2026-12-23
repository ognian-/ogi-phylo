"""Branch on clades in signed predicates, then price or trim the surviving union."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a19_repack import ARCHIVES, check, crosses, masks, pin, table
from a19_repack_branch import Queue
from a22_signed import product
from a23_priority import load, save
from a23_overlay import FILTER, read_polynomials, term_rows
from a23_signed import audit, volume
from a24_portfolio import restrict_to
from a24_pressure import core
from a24_search import PANEL, clipped, engine, finish, prune, rank
from a24_volume import margins

PREV = 'larch3-A24-B24.zSsgzIxi'
ARMS = ('TTLL','LLTT','TLTL','TTTT','LLLL')
BILLS = 'closures screens prices strict pivots histograms marginals recounts terms promoted forced'
TRACE = 'box piece path round move branch pivot cells before after ' + BILLS


def prior(data):
    src = data/PREV/'proof'
    pin(src/'leaves-16.tsv','7a6c13cc8b935a77dbd7e5d726aa08985296e38aef0bebcf6fb375ad0ac1dffe')
    pin(src/'origins-16.tsv','90db643568be2ee9b9d7d145f7db08a47c33e3ae1fb6999700c3f64cf36a84a0')
    pin(src/'filters.tsv','1d7f766bcf876e977bc5cdd5543d3d64f215d369819e5a150cb8ca9820dea63f')
    return load(src,16), read_polynomials(src/'filters.tsv')


def effective(terms, bill):
    bill['recounts'] += 1
    bill['terms'] += len(terms)
    return volume(terms)


def histogram(q, cell, bill):
    (a,b),terms,m = cell
    literals = set().union(*(c|d for c,d in terms)) - a - b
    targets = [x for x in sorted(literals.union(q.targets) - a - b)
               if not any(crosses(x,y) for y in a)]
    bill['histograms'] += 1
    bill['marginals'] += len(targets)*len(terms)
    return literals, margins(terms,targets,m)


def meet(signs, terms, bill):
    result = prune(product({signs:1},terms))
    return signs,result,effective(result,bill)


def partition(q, cell, bill):
    (a,b),terms,m = cell
    literals,w = histogram(q,cell,bill)
    x = max((x for x,c in w.items() if 0<c<m),
            key=lambda x:(x in literals,min(w[x],m-w[x]),-x),default=None)
    if x is None:
        return None,[('',cell)]
    left = meet((a|{x},b),terms,bill)
    right = meet((a,b|{x}),terms,bill)
    check(left[-1]==w[x] and right[-1]==m-w[x],'invalid clade split')
    return x,[('1',left),('0',right)]


def propagate(q, cell, bill):
    (a,b),terms,m = cell
    _,w = histogram(q,cell,bill)
    yes = {x for x,c in w.items() if c==m}
    no = {x for x,c in w.items() if c==0}
    if yes or no:
        bill['promoted'] += len(yes)+len(no)
        a,b = a|yes,b|no
        cell = meet((a,b),terms,bill)
        check(cell[-1]==m,'unlicensed promotion')
    bill['closures'] += 1
    _,reason,new,_ = q.bank.screen.close(a,b,True)
    if reason in ('cross','debit'):
        return None,[]
    if new!=a:
        bill['forced'] += len(new-a)
        cell = meet((new,b),cell[1],bill)
        check(cell[-1]<=m,'pressure increased mass')
        if not cell[-1]:
            return None,[]
        _,w = histogram(q,cell,bill)
    seq = sorted((w[x],x) for x in q.targets if 0<w.get(x,0)<cell[-1])
    return cell,seq


def price(q, k, cell, seq, tag, bill):
    signs,_,m = cell
    total, batch, prev = 0, set(), -1
    for scale in (10000,100,3):
        while len(batch)<len(seq):
            c,x = seq[len(batch)]
            if scale*(total+c)>m:
                break
            total += c
            batch.add(x)
        if len(batch)!=prev:
            ok,_ = q.trial(k,signs,tag+'-'+str(scale),set(),batch)
            bill['prices'] += 1
            if ok:
                return frozenset(batch)
            prev = len(batch)
    return None


def reduce_side(q, k, child, move, tag, bill):
    cell,seq = propagate(q,child,bill)
    if not cell:
        return None
    signs,terms,m = cell
    if move=='T':
        keep,n = core(q.bank.screen,signs,[x for _,x in seq])
        bill['screens'] += n
    else:
        keep = price(q,k,cell,seq,tag,bill)
    if keep is None:
        return cell
    reduced = restrict_to(signs,terms,keep)
    left = effective(reduced,bill)
    check(left<=m,'union increased mass')
    if not left:
        return None
    return (signs,reduced,left) if left<m else cell


def store(q, k, group, pool, indexed):
    for path,(signs,terms,m) in sorted(group.items()):
        address = (*k[:2],k[2]+':'+path)
        raw = audit(*signs)
        check(address not in pool and 0<m<=raw,'bad live child')
        cells = q.bank.proof.panel.profile(*signs).max_cells
        if m<raw:
            indexed[address] = terms
        pool[address] = (*signs,raw,cells),k,None,address if m<raw else None,m


def write(root, arm, pool, indexed, trace):
    save(root,arm,pool)
    table(root/f'filters-{arm}.tsv',FILTER,
          (r for k in sorted(indexed) for r in term_rows(k,indexed[k])))
    table(root/f'trace-{arm}.tsv',TRACE,trace)


def run(root, data, arm, fit):
    pool, filters = prior(data)
    bank, solver = engine(data,fit)
    q = Queue(bank,root,solver,arm)
    trace, kept, indexed = [], {}, {}
    for i,k in enumerate(rank(pool)[:PANEL],1):
        v,_,_,label,before = pool[k]
        terms = clipped(v,filters,label)
        check(volume(terms)==before,'lost source')
        group = {'':(v[:2],terms,before)}
        for j,move in enumerate(arm,1):
            bill = Counter()
            branch, pivot = '-',None
            strict,pivots = q.calls['strict'],q.pivots
            if group:
                branch = min(group,key=lambda p:(-group[p][-1],p))
                pivot,sides = partition(q,group.pop(branch),bill)
                for suffix,side in sides:
                    path = branch+suffix
                    new = reduce_side(q,k,side,move,f'{j}.{path}',bill)
                    if new:
                        group[path] = new
            bill['strict'] = q.calls['strict']-strict
            bill['pivots'] = q.pivots-pivots
            after = sum(c[-1] for c in group.values())
            check(after<=before,'mass grew')
            trace.append((*k,j,move,branch or '.',masks([pivot] if pivot else []),
                          len(group),before,after,*(bill[x] for x in BILLS.split())))
            before = after
        store(q,k,group,kept,indexed)
        if i%8==0:
            print(arm,i,q.calls,q.pivots,len(kept),flush=True)
    finish(q)
    if not fit:
        write(root,arm,kept,indexed,trace)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('arm',choices=ARMS)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.arm,args.fit)
