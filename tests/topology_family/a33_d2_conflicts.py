"""Reaudit conditional incidence payments on the named exchange edges."""
from copy import deepcopy
from functools import cache

from a27_joint_bans import DISPLACED
from a27_joint_edges import Oracle, compatible, events
from a28_d2_exchange import clauses
from a29_d2_exchange import source, check


@cache
def witnesses(data):
    p,plans = source(data)
    primary = {s:sorted(sum(1<<j for j,t in enumerate(p.children) if t&x)
                        for x in cuts if sum(t for t in p.children if t&x)==x)
               for s,m,cuts in p.baseline['probes'] if cuts}
    # Each debit below is conditional on the old 1057/1120
    # trigger being absent. The mixed-edge cases additionally
    # require the 1042 score to be at most two.
    t, = plans['22'][1][0]
    y, = set(plans['11'][1][0]) & set(primary[424])
    check(t==0x5000 and y==0x27ff00081b1e040000,'changed required edges')
    mixed = {t:22,primary[496][0]:496,primary[265][0]:265}
    direct = {y:424,primary[590][-1]:590}
    for s in (340,1135):
        direct.update({x:s for x in primary[s]})
    check(len(mixed)==3 and len(direct)==8,'changed payment candidates')
    _,a,b = p.axes[1]['mark']
    targets = []
    for x,s in mixed.items():
        for i,j,req in clauses(p.n,x,a,b):
            targets.append((s,x,tuple(sorted(req)),2))
    for x,s in direct.items():
        targets.append((s,x,(x,),2 if s==424 else 1))
    return targets


def filters(data):
    return {x for s,x,req,q in witnesses(data) if s not in (22,424)}


def verify_mixed(p,x,req):
    # At most two changes and colors on both sides force one
    # change inside, one outside, none along the joining edge.
    # Enumerate both possible common attachment colors directly.
    _,a,b = p.axes[1]['mark']
    full = (1<<(p.n+1))-1
    check((a|b)==full and not a&b,'unresolved 1042 observation')
    possible = []
    for other in (a,b):
        required = {x}
        for side in (x,full^x):
            z = other&side
            check(z and z!=side,'unforced change')
            if z.bit_count()>1:
                required.add(full^z if z>>p.n else z)
        possible.append(tuple(sorted(required)))
    check(sorted(possible)==sorted(req),'missing common attachment')


def direct_cover(offers,mandatory,edges,amount):
    # Independent of the integer-packed Oracle. Retain all forced
    # receiver names and check every compatible subset of real
    # losses against the full additional demand.
    @cache
    def cover(graph):
        if not graph:
            return 0
        edge = min(graph)
        return 1+min(cover(frozenset(e for e in graph if v not in e)) for v in set(edge))

    def visit(names,used,cuts,graph,forced):
        needed = used+amount-len(forced)
        if needed>0:
            rest = frozenset(e for e in graph if forced.isdisjoint(e))
            check(cover(rest)>=needed,'unpaid conditional debit')
        checks = 1
        for j,s in enumerate(names):
            for x,pairs,must in offers[s]:
                if all((x&y) in (0,x,y) for y in cuts):
                    checks += visit(names[j+1:],used+1,cuts+(x,),
                                    graph.union(*pairs),forced|must)
        return checks
    return visit(sorted(offers),0,mandatory,edges,set())


def certificate(data,audit=False):
    p,_ = source(data)
    assigned = [s for k in sorted(set(''.join(p.jobs))) for s in p.axes[int(k)-1]['remove']]
    reserved = p.used|set(assigned)
    check(len(reserved)==len(p.used)+len(assigned) and DISPLACED<=set(p.drops),
          'repeated conditional sites')
    variants = witnesses(data)
    if audit:
        for x in {x for s,x,req,q in variants if s in (22,496,265)}:
            verify_mixed(p,x,[req for site,y,req,q in variants if y==x])
    synthetic = deepcopy(p.row)
    universe = sorted({x for _,_,required,_ in variants for x in required})
    for j,x in enumerate(universe,1):
        split = sum(t for k,t in enumerate(p.children) if x>>k&1)
        synthetic['probes'].append([-j,p.row['probes'][0][1],[split]])
        dict(synthetic['events'])[p.parent].append((split,1))
    offers = events(synthetic,p.parent,reserved|set(range(-len(universe),0)),p.swaps)
    graphs = {x:offers[-j][0][1] for j,x in enumerate(universe,1) if -j in offers}
    order = set(p.drops)-DISPLACED|{i for i,j in p.swaps}
    real = {i:offers[i] for i in order}
    for site,x,req,q in variants:
        edges = frozenset().union(*(side for y in req for side in graphs.get(y,())))
        if audit:
            tests = direct_cover(real,req,edges,q)
        else:
            allowed = {i:[r for r in variants if all(compatible(y,r[0]) for y in req)]
                       for i,variants in real.items()}
            for k in range(1,q+1):
                allowed[-k] = [(x,(edges,set()),set())]
            failure,_,ledger = Oracle(allowed).prove(sorted(allowed))
            check(failure is None,'uncovered mixed debit')
            # The Oracle visits all subsets of the q synthetic
            # demands, including the empty subset for each real case.
            tests,rest = divmod(sum(ledger.values())+1,1<<q)
            check(not rest,'incomplete conditional proof')
        yield (site,hex(x),','.join(hex(y) for y in req),q,
               ','.join(f'{a}+{b}' for a,b in sorted(edges)),tests)
