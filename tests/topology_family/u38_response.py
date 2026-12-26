"""Reprice the same paid caps with four different third-arm matching procedures."""
from collections import defaultdict
import os
from pathlib import Path
import subprocess as sp
import sys
from time import perf_counter_ns

from campaign import table
from optimal import check
from u30_run import rows
from u31_check import ints
from u31_windows import Local
from u32_support import support,signature
from u34_walk import CHARGES,TRIPLES,CLOCKS,cpu_total
from u35_filter import FILTER
from u35_walk import WORK
from u35_check import graph
from u38_frame import GROUPS

HERE=Path(__file__).resolve().parent
MODES=('literal','full','sparse','constant')
FIELDS=('centers profiles cells bins spent_rows keys distinct unshifted hits translated negative retry '
        'trivial words lookups compared same tie_writes tie_reads installs emitted saved_pairs digest_hits')


def compile_response(build):
    folder=build/'response'
    folder.mkdir()
    original=(build/'filter/u35_core.hpp').read_text()
    a=original.index('        for (auto &x : tmp.cells) for (auto &[price,w] : last)')
    b=original.index('    // Reorient',a)
    source=original[:a]+'        responses(tmp.cells,last);\n    }\n#include "u38_response.hpp"\n'+original[b:]
    check(original[a:b].count('matches(')==1,'changed third arm')
    (folder/'u35_core.hpp').write_text(source)
    sp.run([os.environ.get('CXX','g++'),'-O3','-march=native','-std=c++20','-Wall','-Wextra','-Werror',
            '-I',folder,'-I',HERE,HERE/'u35_native.cpp','-o',folder/'solver'],check=True)

def trial(build,r,depth,cap,budget,mode):
    start=cpu_total(),perf_counter_ns()
    cols=' '.join(format(v,f'0{r.width}x') for v in [*r.tips.values(),r.above])
    run=sp.run([build/'response/solver',TRIPLES],text=True,capture_output=True,check=True,
               input=f'{r.size} {r.width} {depth} {cap-r.offset} {budget} 0 {cols}\n',
               env={**os.environ,'U34_CATALOG':str(build/'prices.bin'),'U38_CHART':mode})
    header,*body=run.stdout.splitlines()
    info=dict(zip(('price count '+WORK+' rss '+CLOCKS).split(),map(int,header.split()),strict=True))
    bill=sum(info[k]for k in CHARGES.split())
    marks={}
    for line in run.stderr.splitlines():
        kind,*values=line.split()
        if kind in ('filter','response'):
            check(kind not in marks,'two matching passes')
            names=FIELDS if kind=='response' else FILTER
            marks[kind]=dict(zip(names.split(),map(int,values),strict=True))
    check(set(marks)=={'filter','response'} and bill<=budget and bool(body)==bool(info['count'])==
          (info['price']>=0),'incomplete meter')
    dag=[]
    for row in body:
        j,m,n,v=row.split()
        dag.append((int(j),int(m),int(n),v))
    stamp=signature(*support(dag,str(len(dag)),r.all+1)) if dag else '-'
    cpu,wall=cpu_total()-start[0],perf_counter_ns()-start[1]
    return bill,tuple(dag),stamp,info,marks['response'],marks['filter'],cpu,wall


def experiment(build,root,group):
    from u36_walk import solve
    known=[]
    controls=[]
    timings=[]
    labels=rows(root/group/'oracle.tsv')
    for index,(problem,truth) in enumerate(zip(rows(root/group/'inputs.tsv'),labels,strict=True)):
        r=Local(problem)
        home=root/group/r.name/'short4'
        rec,=rows(home/'runs.tsv')
        clock,=rows(home/'time.tsv')
        old=graph(rows(home/'dag.tsv'))
        depth,cap,fee,extra,full=ints(rec,'depth cap prefix extra spent')
        upstream=fee+extra
        limit=216*r.quota-upstream
        if not old:
            meta,prior,lines=solve(build,r,'filter/solver',depth,cap,65536*r.quota)
            check(prior>limit and lines and int(truth['count'])==meta['count'],'incorrect refusal')
            old=tuple(lines)
            full=prior+upstream
        stamp=signature(*support(old,str(len(old)),r.all+1))
        visits=len(old)+r.size+sum(x[3].count('/')for x in old)
        check((not int(rec['complete']) or rec['signature']==stamp and visits==int(rec['visits']))
              and r.name==rec['region']==truth['region'],'support drift')
        j=index%len(MODES)
        same={}
        amounts={}
        for mode in MODES[j:]+MODES[:j]+('rev-clash-full','rev-clash-sparse'):
            bill,dag,s,stats,m,idx,cpu,wall=trial(build,r,depth,cap,65536*r.quota,mode)
            check(dag==old and s==stamp and ints(truth,'optimum count')==
                  (stats['price']+r.offset,stats['count']),'changed physical grammar')
            for k in ('profiles','bins','centers','cells'):
                check(same.setdefault(k,m[k])==m[k],'changed legal support')
            check(m['hits']>=m['negative'] and m['same']==m['hits']+m['retry'] and
                  m['translated']<=m['hits'] and m['emitted']<=m['installs'] and
                  m['tie_reads']<=m['installs'],'incorrect response class')
            if mode.startswith('rev-'):
                normal=mode.split('-')[-1]
                for k,v in m.items():
                    if k not in ('digest_hits','words','compared','lookups'):
                        check(v==same[normal][k],'lost equality under collision '+k)
                controls.append((group,r.name,mode,stats['price']+r.offset,stats['count'],
                                 m['digest_hits'],m['same'],m['compared'],bill,stamp))
                continue
            same[mode]=m
            if mode=='literal':
                check(bill+upstream==full+m['installs'],'incorrect reprice')
            if mode=='full':
                check(m['profiles']==m['keys']==m['distinct']+m['hits'] and
                      m['distinct']<=m['unshifted']<=m['profiles'] and
                      stats['exact']==m['cells'],'lost column or shift')
            if mode=='sparse':
                check(m['keys']==m['distinct']+m['hits']+m['trivial']+m['retry'],'bad sparse lookup')
            if bill>limit:
                paid,partial,ret,*_=trial(build,r,depth,cap,limit,mode)
                check(paid<=limit and not partial and ret=='-','partial support exposed')
            else:
                paid=bill
            amounts[mode]=bill+upstream
            known.append((group,r.name,mode,r.size,r.width,depth,r.quota,upstream,cap,stats['price']+r.offset,
                         stats['count'],full,bill+upstream,paid+upstream,visits,int(bill<=limit),stamp,
                         *(stats[k]for k in CHARGES.split()),*m.values(),*idx.values()))
            timings.append((group,r.name,mode,stats['rss'],cpu,wall,cpu+int(clock['search_cpu']),
                            wall+int(clock['search_wall']),*(stats[k]for k in CLOCKS.split())))
        print(group,r.name,*(amounts[k]for k in MODES),flush=True)
    table(root/group/'responses.tsv','group region mode n width depth quota upstream cap best count original '
          'full paid visits complete signature '+CHARGES+' '+FIELDS+' '+' '.join('idx_'+k for k in FILTER.split()),known)
    table(root/group/'responses-time.tsv','group region mode rss chart_cpu chart_wall cpu wall '+CLOCKS,timings)
    table(root/group/'collisions.tsv','group region mode score count digest_hits same compared bill signature',controls)


def report(root):
    cat,=rows(root/'catalogue.tsv')
    grouped=defaultdict(list)
    for book in ('responses','responses-time','collisions'):
        records=[item for group in GROUPS for item in rows(root/group/(book+'.tsv'))]
        table(root/f'u38-{book}.tsv',' '.join(records[0]),[r.values()for r in records])
    for v,t in zip(rows(root/'u38-responses.tsv'),rows(root/'u38-responses-time.tsv'),strict=True):
        check(int(v['full'])==int(v['upstream'])+sum(ints(v,CHARGES))
              and all(v[k]==t[k] for k in ('group','region','mode')),'lost bill')
        grouped[v['mode']].append((v,t))
    results=[]
    clocks=[]
    for mode,cases in grouped.items():
        check(len(cases)==84,'wrong cohort')
        for panel in ('all',*GROUPS):
            trial=[(v,t) for v,t in cases if panel=='all' or v['group']==panel]
            total=lambda k:sum(int(v[k])for v,t in trial)
            results.append((panel,mode,len(trial),*(total(k)for k in
                ('full paid complete visits '+FIELDS).split()),
                *(sum(int(v['full'])+int(v['visits'])<=h*int(v['quota'])for v,t in trial)
                  for h in (6,18,54,108,216))))
        for access in ('warm','pooled','single'):
            def elapsed(v,t,k):
                tax=(int(cat[k+'_ns']) if int(v['depth'])>=8 else 0)
                if access=='pooled':
                    tax=(tax+loads-1)//loads if loads else 0
                return int(t[k])+(tax if access!='warm' else 0)
            for k in ('cpu','wall'):
                loads=sum(int(v['depth'])>=8 for v,t in cases)
                builds={'warm':0,'pooled':int(loads>0),'single':loads}[access]
                times=[elapsed(v,t,k) for v,t in cases]
                clocks.append((mode,access,k,loads,builds,sum(int(t[k])for v,t in cases)+builds*int(cat[k+'_ns']),
                               max(int(t['rss'])for v,t in cases),
                               *(sum(t<=ms*1000000 for t in times) for ms in (100,500,2000,5000))))
    table(root/'u38-response-summary.tsv','panel mode runs full paid complete visits '+FIELDS+
          ' at6 at18 at54 at108 at216',results)
    table(root/'u38-response-deadline-time.tsv','mode access clock loads builds cpu_or_wall_ns rss cpu_wall100 cpu_wall500 cpu_wall2000 cpu_wall5000',clocks)


if __name__=='__main__':
    build,root=map(Path,sys.argv[1:3])
    verb=sys.argv[3]
    if verb=='build':
        compile_response(build)
    elif verb=='summary':
        report(root)
    else:
        experiment(build,root,verb)
