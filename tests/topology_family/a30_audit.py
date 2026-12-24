"""Reassemble A30 d10 prices from signed terms, independently of the action order."""
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path
import sys

from a19_repack import check, parse, records, crosses
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a28_reprice import key
from a29_signed import partition
from a30_data import RANKS,Panel
from a30_leaves import separate,bids


def owner(r):
    return int(r['rank']),int(r['box']),int(r['piece']),r['parent'],r['path'],int(r['group'])


def projections(g,pieces,fee):
    # Check all compatible subsets of the selected displays without using
    # the acquisition's recursive binary splitting order.
    xs = sorted(fee,key=lambda x:(-fee[x],x))[:5]
    check(len(xs)==5,'rank-100 split lost a clade')
    for u,v in pieces:
        check(g.need<=u<=g.need|set(xs) and g.ban<=v<=g.ban|set(xs),
              'unlicensed split premise')
    for mask in range(32):
        required = g.need|{x for j,x in enumerate(xs) if mask>>j&1}
        if any(crosses(x,y) for x,y in combinations(required,2)):
            continue
        check(sum(u<=required and not v&required for u,v in pieces)==1,
              'missing or repeated compatible split')


def run(root,data):
    p = Panel(data)
    def read(name):
        return list(records(root/(name+'.tsv')))
    groups = {g.address:g for g in p.groups}
    declared = read('groups')
    coverage = defaultdict(set)
    cells = defaultdict(list)
    for r in declared:
        a = owner(r)
        g = groups[a]
        n,box,piece,parent,path,i = a
        x = box,piece,path
        ids = tuple(map(int,r['members'].split(',')))
        poly = tuple(p.children[n][x][2][j-1] for j in ids)
        check(poly==g.poly and set(ids).isdisjoint(coverage[x]) and len(set(ids))==len(ids),
              'group boundaries changed')
        coverage[x].update(ids)
        check(parse(r['required'])==g.need and parse(r['forbidden'])==g.ban and
              sum(z*m for z,m,u,v in poly)==int(r['mass'])==g.mass,
              'wrong grouped mass or common marks')
        positive = partition(poly)[1]
        check(all(z==1 for z,u,v in positive),'invalid group indicator')
        cells[x].extend((u,v|g.ban) for z,u,v in positive)
    for n in RANKS:
        for x,(m,s,t) in p.children[n].items():
            if p.initial[x]:
                check(coverage[x]==set(range(1,len(t)+1)),'incomplete signed support')
                separate(cells[x])
            else:
                check(n==100 and x not in coverage,'revisited excluded child')

    positive = {}
    chunks = defaultdict(list)
    for r in read('pieces'):
        a = owner(r)
        j = int(r['leaf'])
        u,v = parse(r['required']),parse(r['forbidden'])
        check(j==len(chunks[a])+1 and not u&v,'invalid positive address')
        positive[a,j] = u,v
        chunks[a].append((u,v))
    check({(a[0],a[-1]) for a in chunks}=={(1451,2),(1211,1),(1211,3),(100,4),(1273,1)},
          'unexpected subset of groups')
    bank = bids(root)
    for a,items in chunks.items():
        g = groups[a]
        separate(items)
        if a[0]==100:
            projections(g,items,bank[100,4,'base'][1])
        else:
            expected = {(u,v|g.ban) for z,u,v in partition(g.poly)[1]}
            check(set(items)==expected and len(items)==len(expected),'partition mismatch')

    raw,receipts = read('trials'),read('terms')
    splits = read('branches')
    branch_rows = read('branch-trials')
    branch_terms = read('branch-terms')
    terminal = read('terminal-trials')
    late = read('terminal-terms')
    def location(r):
        return owner(r),int(r['leaf']),r.get('route','')
    tariffs = {location(r):parse_terms(r['fee'])
               for r in read('leaf-readings')+read('branch-readings')}
    def descend(leaf):
        live = {(a,j,''):x for (a,j),x in positive.items()}
        bounds = {(a,j,''):v for (a,j),v in leaf.items()}
        pairs = defaultdict(list)
        done = iter(branch_terms)
        for r,t in zip(splits,branch_rows,strict=True):
            k = location(r)
            a,j,path = k
            parent = (a,j,path[:-1])
            check(k==location(t) and k not in live and parent in live and path[-1] in '01',
                  'invalid branch identifier')
            x = int(r['clade'])
            check(x in tariffs[parent],'unpriced branch')
            u,v = live[parent]
            check(x not in u|v and not any(crosses(x,y) for y in u),'inactive branch')
            if path[-1]=='1':
                u = u|{x}
            else:
                v = v|{x}
            check(parse(r['required'])==u and parse(r['forbidden'])==v,'wrong branch conditions')
            live[k] = u,v
            pairs[parent].append((path[-1],x))
            if t['status']=='ok':
                receipt = next(done)
                check(location(receipt)==k and int(receipt['sign'])==1 and
                      receipt['value']==t['tail'] and int(t['tail'])>=0,'wrong branch result')
                bounds[k] = int(t['tail'])
            else:
                check(t['tail']=='-','reused incomplete branch')
                bounds[k] = Factors(297,u,frozenset()).total
        check(next(done,None) is None,'unaccounted branch term')
        seen = set()
        done = iter(late)
        for t in terminal:
            k = location(t)
            check(k in bounds and k not in pairs and k not in seen,'not a unique terminal')
            seen.add(k)
            if t['status']=='ok':
                r = next(done)
                check(location(r)==k and int(r['sign'])==1 and r['value']==t['tail'] and
                      0<=int(t['tail'])<=bounds[k],'wrong terminal result')
                bounds[k] = int(t['tail'])
            else:
                check(t['tail']=='-','reused incomplete terminal')
        check(next(done,None) is None,'unaccounted terminal term')
        for k in sorted(pairs,key=lambda k:-len(k[-1])):
            a,j,path = k
            x = pairs[k][0][1]
            check(sorted(pairs[k])==[('0',x),('1',x)],'unbalanced split')
            joined = bounds[a,j,path+'0']+bounds[a,j,path+'1']
            bounds[k] = min(bounds[k],joined)
        return {(a,j):bounds[a,j,''] for a,j in leaf}
    local,subreceipts = read('leaf-trials'),read('leaf-terms')
    children,limits,domains = read('d10-children'),read('limits'),read('domains')
    global_upper = int(read('d10-stages')[-1]['effective'])
    outer = {k:Factors(297,u,frozenset()).total for k,(u,v) in positive.items()}

    def verify():
        top = {a:g.mass for a,g in groups.items()}
        leaf = outer.copy()
        for sub,rows,attempts in ((False,receipts,raw),(True,subreceipts,local)):
            def ticket(r):
                return owner(r),int(r['leaf']) if sub else 0,r['menu'],r['method']
            by_trial = defaultdict(list)
            for r in rows:
                by_trial[ticket(r)].append(r)
            seen = set()
            for trial in attempts:
                k = ticket(trial)
                check(k not in seen,'duplicate trial')
                seen.add(k)
                a,j,menu,method = k
                terms = by_trial.pop(k,[])
                check(len(terms)==int(trial['done']),'wrong completed prefix')
                if trial['status']!='ok':
                    check(trial['tail']=='-','reused incomplete trial')
                    continue
                signs = [1] if sub or method=='common' else [z for z,m,u,v in groups[a].poly]
                value = 0
                for i,(r,sign) in enumerate(zip(terms,signs,strict=True),1):
                    check(int(r['index'])==i and int(r['sign'])==sign,'changed coefficient')
                    v = int(r['value'])
                    check(v>=0,'negative hit count')
                    value += sign*v
                check(value==int(trial['tail']) and value>=0,'inconsistent trial value')
                if sub:
                    leaf[a,j] = min(leaf[a,j],value)
                elif method=='audit':
                    check(value==groups[a].mass,'signed mass mismatch')
                else:
                    top[a] = min(top[a],value)
            check(not by_trial,'orphan hits')
        leaf = descend(leaf)
        subtotal = Counter()
        for (a,j),value in leaf.items():
            subtotal[a] += value
        branch = Counter()
        for a,bound in top.items():
            n,box,piece,parent,path,i = a
            branch[box,piece,path] += min(bound,subtotal.get(a,bound))
        branch = {x:min(v,branch[x]) for x,v in p.initial.items()}
        check({key(r):int(r['final']) for r in children}==branch and len(children)==len(branch),
              'wrong child bound')
        caps = p.limits.copy()
        for n in RANKS:
            caps[n] = min(caps[n],sum(branch[x] for x in p.children[n]))
        check(len(limits)==len(caps) and all(key(r)==p.keys[int(r['rank'])] and
              int(r['incoming'])==p.limits[int(r['rank'])] for r in limits),'wrong cap owner')
        check(caps=={int(r['rank']):int(r['effective']) for r in limits},'wrong parent cap')
        order = sorted((n for n in caps if caps[n]),key=lambda n:(-caps[n],p.keys[n]))
        pos = {k:j for j,k in enumerate(order,1)}
        expected = {(int(r['rank']),key(r),r['parent'],int(r['arithmetic'])) for r in p.domains
                    if int(r['rank']) in pos}
        check(len(domains)==len(expected) and
              {(int(r['rank']),key(r),r['parent'],int(r['arithmetic'])) for r in domains}==expected
              and all(pos[int(r['rank'])]==int(r['position']) for r in domains),'wrong child ledger')
        check(global_upper==sum(caps.values()),'wrong global upper')

    verify()
    damaged = 0
    def reject(item,field,value,reason):
        nonlocal damaged
        before = item[field]
        item[field] = value
        try:
            verify()
        except AssertionError as error:
            check(str(error)==reason,'unexpected rejection')
            damaged += 1
        else:
            raise AssertionError('damaged receipt accepted')
        finally:
            item[field] = before
    def corrupt(r,field,reason):
        reject(r,field,str(int(r[field])+1),reason)
    anchor = next(r for r in limits if r['rank']=='100')
    reject(anchor,'path','-','wrong cap owner')
    corrupt(anchor,'effective','wrong parent cap')
    corrupt(next(r for r in children if r['rank']=='100' and r['incoming']=='0'),
            'final','wrong child bound')
    corrupt(domains[0],'arithmetic','wrong child ledger')
    reject(next(r for r in receipts if r['sign']=='-1'),'sign','1','changed coefficient')
    if any(r['status']!='ok' for r in raw):
        reject(next(r for r in raw if r['status']!='ok'),'tail','0','reused incomplete trial')
    corrupt(next(r for r in local if r['status']=='ok'),'tail','inconsistent trial value')
    corrupt(next(r for r in raw if r['status']=='ok' and r['method']=='direct'),
            'tail','inconsistent trial value')
    if terminal:
        reject(terminal[0],'route','?','not a unique terminal')
    if splits:
        reject(splits[0],'clade','0','unpriced branch')
        reject(splits[0],'route','?','invalid branch identifier')
    print('Independent parent caps match,',sum(map(len,cells.values())),
          'positive regions disjoint,',damaged,'damaged records rejected')


if __name__=='__main__':
    run(Path(sys.argv[1]),Path(sys.argv[2]))
