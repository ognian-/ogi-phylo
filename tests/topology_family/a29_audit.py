"""Reassemble parent caps from individual terms in a second order and reject mutations."""
from collections import Counter, defaultdict
from pathlib import Path
import sys

from a19_repack import check, parse, records
from a28_reprice import key
from a29_data import Panel, RANKS, ledger
from a29_price import EXTENSION


def run(root,data,extension=False):
    ranks = EXTENSION if extension else RANKS
    p = Panel(root,data,ranks)
    def read(name):
        return list(records(root/(name+'.tsv')))
    incoming,physical = ledger(data)
    if extension:
        incoming = list(records(root.parent/'limits.tsv'))
        physical = list(records(root.parent/'domains.tsv'))
    targets = {int(r['rank']):key(r) for r in incoming}
    old = {int(r['rank']):int(r['effective']) for r in incoming}
    cells = {(n,k[-1]):v for n in ranks for k,v in p.children[n].items()}
    ownership = {}
    groups = {}
    for r in read('groups'):
        n,path,g = int(r['rank']),r['path'],int(r['group'])
        a,b = parse(r['required']),parse(r['forbidden'])
        ids = tuple(map(int,r['members'].split(',')))
        poly = cells[n,path][-1]
        mass = 0
        for j in ids:
            z,m,x,y = poly[j-1]
            check(x==a and b<=y and (n,path,j) not in ownership,'group overlap')
            ownership[n,path,j] = g
            mass += z*m
        check((n,path,g) not in groups and mass==int(r['mass'])>0,'unbalanced support')
        groups[n,path,g] = mass,ids
    check(set(ownership)=={(n,path,j) for (n,path),(m,s,poly) in cells.items()
                          for j in range(1,len(poly)+1)},'missing group member')
    leaves = [] if extension else read('leaf-trials')
    fallback = read('fallback') if extension else []
    ordinary,local = read('terms'),read('group-terms')
    original,conditioned = read('trials'),read('group-trials')
    limits,domains,children = read('limits'),read('domains'),read('d10-children')
    stage = int(read('d10-stages')[-1]['effective'])

    def verify():
        caps = old.copy()
        local_cap = {k:m for k,(m,ids) in groups.items()}
        for panel,receipts,extra in ((original,ordinary,False),(conditioned,local,True)):
            by_trial = defaultdict(list)
            def ticket(r):
                return int(r['rank']),r['scope'],r['path'],r['scale'],r['method']
            for r in receipts:
                by_trial[ticket(r)].append(r)
            for trial in panel:
                item = ticket(trial)
                n,scope,path,scale,method = item
                rows = by_trial.pop(item,[])
                check(len(rows)==int(trial['done']),'missing signed receipt')
                if trial['status']!='ok':
                    check(trial['tail']=='-','false refusal')
                    continue
                total = int(trial['tail'])
                if scope=='relaxed':
                    check(len(rows)==1 and int(rows[0]['value'])==total,'wrong relaxed tail')
                    caps[n] = min(caps[n],total)
                    continue
                poly = cells[n,path][-1]
                if extra:
                    ids = groups[n,path,int(method.split('-')[1])][1]
                else:
                    ids = tuple(range(1,len(poly)+1))
                subtotal = Counter()
                for r,j in zip(rows,ids,strict=True):
                    sign,m,_,_ = poly[j-1]
                    check(sign==int(r['sign']),'signed coefficient changed')
                    v = int(r['value'])
                    check(0<=v<=m,'tail out of range')
                    subtotal[ownership[n,path,j]] += sign*v
                check(sum(subtotal.values())==total,'signed total changed')
                for g,x in subtotal.items():
                    k = n,path,g
                    check(0<=x<=groups[k][0],'invalid group subtotal')
                    local_cap[k] = min(local_cap[k],x)
            check(not by_trial,'orphan trial')
        if extension:
            refused = {(int(r['rank']),r['path'],r['method'])
                       for r in conditioned if r['status']!='ok'}
            for r in fallback:
                n,path,g = int(r['rank']),r['path'],int(r['group'])
                ticket = n,path,r['method']+'-'+str(g)
                check(ticket in refused,'unlicensed fallback')
                refused.remove(ticket)
                if r['status']=='ok':
                    check(int(r['tail'])>=0,'negative fallback')
                    k = n,path,g
                    local_cap[k] = min(local_cap[k],int(r['tail']))
                else:
                    check(r['tail']=='-','false fallback refusal')
            check(not refused,'missing fallback')
        else:
            pieces = defaultdict(dict)
            for r in leaves:
                check((r['rank'],r['group'])==('1632','6'),'foreign positive reading')
                bucket = pieces[int(r['leaf'])]
                check(r['method'] not in bucket,'duplicate positive reading')
                bucket[r['method']] = int(r['value']) if r['status']=='ok' else None
            check(set(pieces)=={1,2,3} and all(set(bucket)=={'mass','third','joint','parent','group'}
                  for bucket in pieces.values()),'missing positive reading')
            selected = 1632,targets[1632][-1],6
            check(sum(bucket['mass'] for bucket in pieces.values())==groups[selected][0],
                  'wrong partition mass')
            best = sum(min(v for v in bucket.values() if v is not None) for bucket in pieces.values())
            local_cap[selected] = min(local_cap[selected],best)
        branch = Counter()
        for (n,path,g),v in local_cap.items():
            branch[n,path] += v
        check(dict(branch)=={(int(r['rank']),r['path']):int(r['final']) for r in children},
              'wrong child bound')
        for n in ranks:
            caps[n] = min(caps[n],sum(v for (owner,path),v in branch.items() if owner==n))
        check(len(limits)==len(caps) and all(key(r)==targets[int(r['rank'])] and
              old[int(r['rank'])]==int(r['incoming']) for r in limits),'wrong cap owner')
        check(caps=={int(r['rank']):int(r['effective']) for r in limits},'wrong parent cap')
        order = sorted((n for n in caps if caps[n]),key=lambda n:(-caps[n],targets[n]))
        pos = {k:j for j,k in enumerate(order,1)}
        expected = {(int(r['rank']),key(r),r['parent'],int(r['arithmetic'])) for r in physical
                    if int(r['rank']) in pos}
        check(len(domains)==len(expected) and
              {(int(r['rank']),key(r),r['parent'],int(r['arithmetic'])) for r in domains}==expected
              and all(pos[int(r['rank'])]==int(r['position']) for r in domains),'wrong child ledger')
        check(stage==sum(caps.values()),'wrong global upper')

    verify()
    def reject(item,field,value,reason):
        before = item[field]
        item[field] = value
        try:
            verify()
        except AssertionError as error:
            check(str(error)==reason,'unexpected rejection')
        else:
            raise AssertionError('damaged receipt accepted')
        finally:
            item[field] = before
    def corrupt(r,field,reason):
        reject(r,field,str(int(r[field])+1),reason)
    anchor = 502 if extension else 100
    positive = next(r for r in limits if int(r['rank'])==anchor)
    reject(positive,'path','-','wrong cap owner')
    corrupt(positive,'effective','wrong parent cap')
    corrupt(next(r for r in children if int(r['rank'])==anchor),'final','wrong child bound')
    corrupt(domains[0],'arithmetic','wrong child ledger')
    reject(next(r for r in ordinary if r['sign']=='-1'),'sign','1','signed coefficient changed')
    corrupt(next(r for r in conditioned if r['status']=='ok'),'tail','signed total changed')
    if extension:
        if fallback:
            reject(fallback[0],'method','-','unlicensed fallback')
    else:
        corrupt(leaves[0],'value','wrong partition mass')
    print('Independent parent caps match,',6+int(bool(fallback) or not extension),
          'damaged records rejected')


if __name__=='__main__':
    run(Path(sys.argv[1]),Path(sys.argv[2]),'--extension' in sys.argv[3:])
