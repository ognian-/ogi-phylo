"""Independent final grading of each complete grammar and paid search path."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from statistics import median
from campaign import table
from optimal import check
from u29_region import encode,volume
from u30_oracle import decode
from u30_run import rows
from u31_check import ints
from u31_windows import Local
from u32_check import move_set
from u32_inputs import boundary
from u33_check import graft
from u35_check import prefix,records,graph,inspect
from u36_inputs import Frame,GROUPS
from u36_walk import (sequence,policy,continuation,solve,HEAD,CHARGES,eligible)

TEST = 'group region panel n fresh optimum count runs complete proven recovery digest'
SUMMARY = ('group arm runs open initial_right cap_right proven complete joins extra support '
           'at6 at18 at54 at108 saved more matched_better matched_worse '
           'index_rows index_queries excluded samples moves order_changes order_bytes')
TIME = 'group arm runs prefix_cpu search_cpu compile_cpu cpu support_cpu support_wall median_cpu max_cpu peak_rss'


def grade(frame,root,build,g):
    frame.verify(root)
    tests,receipts = [],[]
    raw = rows(root/g/'inputs.tsv')
    labels = rows(root/g/'oracle.tsv')
    source = {'real':frame.windows,'donor':lambda:frame.donors(receipts),'random':frame.fresh}[g]()
    for i,(z,original,truth) in enumerate(zip(raw,source,labels,strict=True)):
        r = Local(z)
        best,count = ints(truth,'optimum count')
        physical = g!='random'
        obs = boundary(original) if physical else original
        check(tuple(map(str,obs))==tuple(z.values()) and r.name==truth['region'] and
              0<count<=int(truth['tested'])<=int(truth['total'])==volume((r.all,)) and
              r.lower<=best<=int(truth['cap'])<=r.score,'independent problem')
        if not physical or not i%2:
            known = {'graphs':set()}
            if physical:
                known['graft'] = graft(original)
        paid,seed,scans = prefix(r)
        completed = proved = recovered = 0
        paths = {}
        for arm in sequence(g,i):
            v,c,clock,dag,moves = records(root,g,r,arm)
            path,mode,route = policy(r,arm,paid[seed])
            if route not in paths:
                visits = paid.copy()
                a,fee,log = continuation(frame.label,r,route,visits,seed,scans,move_set)
                paths[route] = a,fee,log,visits[a]
            a,fee,log,value = paths[route]
            check(ints(v,'dictionary entry prefix depth extra steps cap')==
                  (len(paid),paid[seed],r.size*len(paid),mode,fee,len(log),value) and
                  encode(a)==v['seed'] and fee==r.size*int(v['new_prices']),'different price or route')
            check([tuple(map(str,x)) for x in log]==[tuple(x.values())[3:] for x in moves],
                  'incorrect fan')
            check(int(v['eligible'])==int(eligible(r)) and int(v['quota'])==r.quota and
                  v['initial']==z['score'] and v['floor']==z['lower'],'boundary drift')
            check(int(c['ord_samples'])<=int(c['front']) and int(c['idx_rows'])<=int(c['checks'])
                  and int(c['idx_queries'])<=int(c['probes']) and
                  (path=='order/solver' or int(c['ord_legal'])==0) and
                  (path!='solver' or int(c['idx_rows'])==0),'unpaid overhead')
            lines = graph(dag)
            score = int(v['score'])
            check(int(v['prefix'])+fee+sum(ints(c,CHARGES))==int(v['spent'])<=216*r.quota
                  and best<=score<=value<=paid[seed]<=r.score
                  and r.price(decode(v['witness'],r.all))==score and
                  int(v['complete'])==int(bool(lines)) and
                  int(v['proven'])==int(bool(lines) or score==r.lower),'wrong transaction')
            if lines:
                check((score,int(v['count']))==(best,count),'oracle disagreement')
                check(inspect(r,lines,v['witness'],best,count,known)==v['signature'],'name or support')
                freq = known['freq']
                check(ints(v,'clades rules visits')==(len(freq[0]),len(freq[1]),
                      len(lines)+r.size+sum(line[3].count('/') for line in lines)),'bad work')
                completed += 1
            else:
                check(score==value and v['signature']=='-' and not any(ints(v,'count visits rules clades')),
                      'partial count')
            proved += int(v['proven'])
            for k in ('cpu','wall'):
                a,b,d,f = ints(clock,f'prefix_{k} search_{k} {k} support_{k}')
                check(0<=a<=b<=d<=f,'invalid times')
        if not completed:
            m,recovered,lines = solve(build,r,'solver',8 if eligible(r) else 0,
                                      paid[seed],4096*r.quota)
            check(m['price']+r.offset==best and m['count']==count,'missing oracle')
            inspect(r,tuple(lines),None,best,count,known)
        tests.append((g,r.name,r.panel,r.size,int(original.fresh) if physical else '-',best,count,
                      len(sequence(g,i)),completed,proved,recovered,known['sha256']))
        print(*tests[-1][:-1],flush=True)
    if g=='donor':
        check([tuple(map(str,x)) for x in receipts]==[tuple(z.values())
              for z in rows(root/f'u{frame.n}-conditions.tsv')],'pregrant identity')
    return tests


def summary(frame,root,dest,write_time):
    joined = {k:[] for k in ('runs','costs','time')}
    best = {}
    for g in GROUPS:
        for i,z in enumerate(rows(root/g/'oracle.tsv')):
            best[g,z['region']] = int(z['optimum'])
            for arm in sequence(g,i):
                r,c,t,_,_ = records(root,g,Local(rows(root/g/'inputs.tsv')[i]),arm)
                for k,v in zip(joined,(r,c,t),strict=True):
                    check(list(v)==HEAD[k].split(),'wrong receipt')
                    joined[k].append(v)
    for k,data in joined.items():
        if k!='time' or write_time:
            table(dest/f'u{frame.n}-{k}.tsv',HEAD[k],(v.values() for v in data))
    base = {(v['group'],v['region']):int(v['spent']) for v in joined['runs'] if v['arm']=='eight'}
    totals,clocks = [],[]
    for population in ('all','physical',*GROUPS):
        for arm in sequence('real',0):
            chosen = [(v,c,t) for v,c,t in zip(*joined.values(),strict=True)
                      if v['arm']==arm and (population in ('all',v['group']) or
                         population=='physical' and v['group']!='random')]
            if not chosen:
                continue
            r,c,t = zip(*chosen)
            def value(v):
                return best[v['group'],v['region']]
            def delta(v):
                return base[v['group'],v['region']]-int(v['spent'])
            def total(k,records=r):
                return sum(int(z[k]) for z in records)
            def complete(h):
                return sum(int(v['complete']) for v in r if int(v['spent'])<=h*int(v['quota']))
            totals.append((population,arm,len(r),len(r)-total('complete'),
                *(sum(int(v[k])==value(v) for v in r) for k in ('initial','cap')),
                total('proven'),total('complete'),total('spent'),total('extra'),total('visits'),
                *(complete(k) for k in (6,18,54,108)),sum(max(0,delta(v)) for v in r),
                sum(max(0,-delta(v)) for v in r),sum(delta(v)>0 for v in r),sum(delta(v)<0 for v in r),
                *(total(k,c) for k in ('idx_rows','idx_queries','idx_excluded','ord_samples')),
                total('steps'),total('ord_changed',c),max(int(z['ord_peak']) for z in c)))
            ts = [int(z['support_cpu']) for z in t]
            clocks.append((population,arm,len(r),*(total(k,t) for k in
                ('prefix_cpu','search_cpu','compile_cpu','cpu','support_cpu','support_wall')),
                median(ts),max(ts),max(max(ints(z,'python_rss native_rss')) for z in t)))
    table(dest/f'u{frame.n}-summary.tsv',SUMMARY,totals)
    if write_time:
        table(dest/f'u{frame.n}-summary-time.tsv',TIME,clocks)


if __name__=='__main__':
    p = ArgumentParser()
    p.add_argument('data',type=Path)
    p.add_argument('root',type=Path)
    p.add_argument('build',type=Path)
    p.add_argument('group',choices=(*GROUPS,'summary'))
    args = p.parse_args()
    frame = Frame(args.data)
    if args.group=='summary':
        summary(frame,args.root,args.root,True)
    else:
        tests = grade(frame,args.root,args.build,args.group)
        table(args.root/f'verified-{args.group}.tsv',TEST,tests)
