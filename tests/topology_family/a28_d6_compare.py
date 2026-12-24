"""Optional equal-row timing experiment on the two frozen A28 d6 arms.

Usage: python3 -B tests/topology_family/a28_d6_compare.py [--overflow] OUTDIR RESULTS_ROOT
The native CPU totals exclude the common ranking and the row-specific replay.
"""
from collections import Counter
import os
from pathlib import Path
import resource
import subprocess
import sys
import tempfile

from a28_d6 import EQUAL, MENUS, RUNS, divided, profiles, requests, sources, weights
from a28_d6_check import records, reconcile


def compare(p,out,engine):
    rows=records(p,out)
    reconcile(p,rows,out)
    infos={r:divided(p,r) for r in MENUS}
    totals=Counter()
    for ref,ranked in rows.items():
        factor=weights(p,ref)
        for i,(_,x,y,e,t,a,d,h,ok,w,l,z,q) in enumerate(ranked):
            label='priced' if i<EQUAL else 'next' if i<2*EQUAL else 'rest'
            totals[label,'prior']+=(w if i<EQUAL else t)*factor[e]
            totals[label,'end']+=q*factor[e]
    inherited=sum(p.prior[a] for r in MENUS for a in p.aliases[r])
    residual=inherited-sum(totals[label,'prior'] for label in ('priced','next','rest'))
    print('ranks','previous','joint',sep='\t')
    for label in ('priced','next','rest'):
        print(label,totals[label,'prior'],totals[label,'end'],sep='\t')
    print('untouched',residual,residual,sep='\t')
    wide=(('pair',0,(813,735),(5,5)),('triple',1,(1551,717,192),(5,5,5)))
    print('arm','profile','words','distinct','cells','native_cpu_seconds','children_peak_so_far_kib',sep='\t')
    for name,start,tasks in [('coverage',EQUAL,wide),('depth',0,RUNS[:3])]:
        selection={r:entries[start:start+EQUAL] for r,entries in rows.items()}
        for run in tasks:
            order,menus,query=requests(infos,selection,run)
            start_cpu=resource.getrusage(resource.RUSAGE_CHILDREN)
            result=profiles(engine,query,run[-1],menus)
            stop=resource.getrusage(resource.RUSAGE_CHILDREN)
            dt=stop.ru_utime+stop.ru_stime-start_cpu.ru_utime-start_cpu.ru_stime
            print(name,run[0],len(order),len(menus),sum(map(len,result.values())),
                  f'{dt:.3f}',stop.ru_maxrss,sep='\t',flush=True)


def overflow(p,out):
    """What could eliminating every missing left cell save in the original head?

    This removes real families deliberately. Its output is never a certificate.
    All scalar caps stay in place, so the difference also accounts for overlap
    with the old A27 row price.
    """
    from a27_marked_budget import local_floor
    from a28_d6 import SITES, bank_data, check, row_price, selected_caps, side_cache
    ranks=records(p,out)
    reconcile(p,ranks,out)
    infos={r:divided(p,r) for r in MENUS}
    left,right=bank_data(infos,ranks,out)
    known={x:(pair,full,[]) for x,(pair,full,rest) in left.items()}
    print('box','class','rows','exposed','joint','max_saving',sep='\t')
    for ref,info in infos.items():
        rows=ranks[ref][:EQUAL]
        _,k,ids,_,q,forces,factors=info
        ii=tuple(ids.index(s) for s in SITES)
        # Candidate observations for a future right-hand extension.
        check(q[ids.index(657)]==q[ids.index(1842)]!=q[ids.index(1188)],'changed duplicate site')
        for s in (657,1842,1188):
            col=q[ids.index(s)]
            check(len({z for i,z in enumerate(col) if factors[0][0]>>i&1})==1,
                  'mixed first side of candidate')
        caps=selected_caps(p,ref,info,[r[:5] for r in rows])
        sides=[{w:local_floor(f,w,q,forces,ii) for w in {r[j+1] for r in rows}}
               for j,f in enumerate(factors)]
        full=side_cache(left,right)
        reduced=side_cache(known,right)
        count=total=saving=0
        factor=weights(p,ref)
        for _,x,y,e,t,*answer in rows:
            args=(ref,x,y,e,t,caps[x,y],ii,2*len(q)-k,sides)
            before=row_price(*args,full)[-1]
            after=row_price(*args,reduced)[-1]
            check(after<=before==answer[-1],'inconsistent counterfactual')
            count+=before>after
            total+=before*factor[e]
            saving+=(before-after)*factor[e]
        print(*ref,len(rows),count,total,saving,sep='\t',flush=True)
        for fun in (*full,*reduced):fun.cache_clear()


if __name__=='__main__':
    if sys.argv[1:2]==['--overflow']:
        out,data=map(Path,sys.argv[2:])
        overflow(sources(data),out)
        sys.exit(0)
    out,data=map(Path,sys.argv[1:])
    with tempfile.TemporaryDirectory() as build:
        engine=Path(build)/'a27'
        cpp=Path(__file__).with_name('a27_marked.cpp')
        subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O3',cpp,
                        '-lgmpxx','-lgmp','-o',engine],check=True)
        compare(sources(data),out,engine)
