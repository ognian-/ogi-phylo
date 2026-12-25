"""Reprice filtered fans, failed charts and named optimal supports."""
from pathlib import Path
import sys
from unittest.mock import patch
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
from u34_walk import CHARGES,CLOCKS,eligible
from u35_check import prefix,records,graph,inspect
from u36_grade import TEST
from u36_inputs import Frame,GROUPS
from u37_frame import PREVIOUS
from u37_walk import sequence,policy,continuation,solve,FIELDS,HEADER
import u36_grade


def audit(folder,build,r,path,mode,stage,span,v,c,clock):
    k=('group','region','arm')
    stages=rows(folder/'charts.tsv')
    stamps=rows(folder/'stamps.tsv')
    check(len(stages)==1+int(bool(stage) and int(stages[0]['price'])<0),'lost restart')
    initial=int(v['entry'])
    remaining=216*r.quota-int(v['prefix'])
    for j,(d,t) in enumerate(zip(stages,stamps,strict=True),1):
        first=stage and j==1
        if not first:
            remaining-=int(v['extra'])
        cap=initial if first else int(v['cap'])
        budget=min(stage*r.quota,remaining) if first else remaining
        check(all(v[h]==d[h]==t[h] for h in k) and int(t['stage'])==j and
              ints(d,'stage cap allowed')==(j,cap,budget) and
              0<=sum(ints(d,CHARGES))==int(d['spent'])<=budget,'wrong chart payment')
        remaining-=int(d['spent'])
        if j<len(stages):
            # Repeat every failed first chart, including the native index.
            meta,bill,lines=solve(build,r,path,mode,initial,budget)
            check(not lines and bill==int(d['spent']) and int(d['price'])==-1 and
                  all(meta[h]==int(d[h]) for h in ('price count '+FIELDS).split()),'unpaid refusal')
        else:
            check(int(d['count'])==int(v['count']) and int(d['price'])==
                  (int(v['score'])-r.offset if int(v['complete']) else -1),'chart mismatch')
        check(min(ints(t,'cpu wall rss'))>0 and min(ints(t,CLOCKS))>=0,'invalid time')
    for h in FIELDS.split():
        check(int(c[h])==(max if h=='ord_peak' else sum)(int(z[h])for z in stages),'lost cost '+h)
    check(int(v['spent'])==216*r.quota-remaining and
          all(sum(int(z[h])for z in stamps)==int(clock[h])for h in CLOCKS.split()) and
          int(clock['native_rss'])==max(int(z['rss'])for z in stamps),'lost stage')
    return 0 if stage and len(stages)==1 else span


def grade(frame,root,build,g,arrange=sequence,plan=policy):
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
        for arm in arrange(g,i):
            v,c,clock,dag,moves = records(root,g,r,arm)
            path,mode,stage,span=plan(r,arm,paid[seed])
            route=audit(root/g/r.name/arm,build,r,path,mode,stage,span,v,c,clock)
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
                      len(arrange(g,i)),completed,proved,recovered,known['sha256']))
        print(*tests[-1][:-1],flush=True)
    if g=='donor':
        check([tuple(map(str,x)) for x in receipts]==[tuple(z.values())
              for z in rows(root/f'u{frame.n}-conditions.tsv')],'pregrant identity')
    return tests


def report(frame,root,dest,write=True,arrange=sequence):
    with patch.object(u36_grade,'sequence',arrange):
        u36_grade.summary(frame,root,dest,write)
    result=[]
    bills=[]
    for arm in arrange('real',0):
        group=[]
        for g in GROUPS:
            for z in rows(root/g/'inputs.tsv'):
                folder=root/g/z['region']/arm
                r,=rows(folder/'runs.tsv')
                stages=rows(folder/'charts.tsv')
                group.append((r,stages))
                bills.extend(v.values()for v in stages)
        result.append((arm,len(group),sum(int(r['extra'])>0 for r,s in group),
                sum(len(s) for r,s in group),sum(len(s)==2 for r,s in group),
                sum(int(s[0]['spent'])for r,s in group if len(s)==2),
                sum(int(r['complete'])for r,s in group if len(s)==2),
                sum(r['entry']!=r['cap'] for r,s in group if len(s)==2)))
    table(dest/f'u{frame.n}-charts.tsv',HEADER,bills)
    table(dest/f'u{frame.n}-restarts.tsv','arm runs bought charts failures lost recovered better',result)


def process(frame,root,build,group,arrange=sequence,plan=policy):
    if group=='summary':
        report(frame,root,root,True,arrange)
    else:
        tests=grade(frame,root,build,group,arrange,plan)
        table(root/f'verified-{group}.tsv',TEST,tests)


if __name__=='__main__':
    data,root,build=map(Path,sys.argv[1:4])
    process(Frame(data,PREVIOUS),root,build,sys.argv[4])
