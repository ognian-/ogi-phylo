"""Sparse top junctions, exact query identities, and paired replay."""
from collections import Counter
from pathlib import Path
from subprocess import run
from argparse import ArgumentParser
import os

from a26_marked import check,table,read,key
from a32_d6 import cells
from a35_d6 import premises,terms,contexts,LI,PANEL
from a35_d6_star import emit,exact_children,DEFAULT_OPPOSITE,request

HERE=Path(__file__).parent
PREVIOUS='larch3-A35-B35.uaa3dHT0/d6'
# Query labels are distinct from the full-key shortlist indices.
QUERIES={
    0:('2222222222222',0), 5:('2222222222122',0),
    18:('2222222222222',3), 31:('2222222222212',4), 139:('2222222222121',3),
    46:('2322222222122',3), 50:('2322222222112',3), 90:('2222222222212',3),
}


def compile_star(build):
    build.mkdir(parents=True,exist_ok=True)
    tag='  template<bool replay>\n  void run() {'
    raw=(HERE/'a35_d6_star.cpp').read_text()
    def change(a,b):
        nonlocal raw
        check(raw.count(a)==1,'changed junction '+a)
        raw=raw.replace(a,b)
    # The dense reverse recurrence is left in place for replay.
    change(tag,'#include "a36_sparse.hpp"\n'+tag+'\n    Sparse sparse(*this);')
    a=raw.index('      auto split=')
    b=raw.index('        ++splits;',a)
    c=raw.index('      split(split,0,0,1);',b)
    raw=raw[:a]+'      auto combine=[&](int left,U ways) {\n'+raw[b:c]+(
        '      if constexpr (replay) {\n'+raw[a:b]+'        combine(left,ways);\n'
        '      };\n      split(split,0,0,1);\n'
        '      } else sparse.each(*this,i,active,kinds,digits,combine);')+raw[c+len('      split(split,0,0,1);'):]
    change('        group<replay>(table,outside);\\n        kept'.replace('\\n','\n'),
           '        group<replay>(table,outside);\n        if (!table.cells.empty()) sparse.mark(i);\n        kept')
    change('      check(kept<=32\'000\'000);',
           '      check(kept<=105\'000\'000);\n      if (!table.cells.empty()) sparse.mark(i);')
    change('    auto& top=dp.back().cells;',
           '    std::cerr<<"scans "<<sparse.scans<<"\\n";\n    auto& top=dp.back().cells;')
    (build/'sparse.cpp').write_text(raw)
    run([os.environ.get('CXX','g++'),'-O3','-march=native','-std=c++17','-I',HERE,
         build/'sparse.cpp','-lgmpxx','-lgmp','-o',build/'star'],check=True)


def inventory(p,infos,chosen,replay):
    # Do not assume that a measured key fixes all nested readings.
    words={}
    for t in terms(p,True):
        if t.measured in chosen and t.previous:
            words[t.measured,t.r,t.x]=t
    result={}
    for (k,r,x),t in sorted(words.items()):
        volume,probe=exact_children(infos[r],0,x,PANEL,replay)
        groups=result.setdefault(k,{})
        groups.setdefault((volume,tuple(probe)),set()).add((r,x))
    for k in chosen:
        for i,((volume,probe),pairs)in enumerate(result[k].items()):
            cap,room=QUERIES[k]
            ops=list(DEFAULT_OPPOSITE)
            if k in (0,5): ops[4]=1
            q=(tuple(map(int,cap)),tuple(ops),room)
            yield k,i,volume,probe,pairs,q


def solve(data,build,dest,chosen,replay=False):
    p,infos=premises(data)
    dest.mkdir(exist_ok=True,parents=True)
    for k,i,v,probe,pairs,q in inventory(p,infos,chosen,replay):
        folder=dest/f'key-{k}-{i}'
        folder.mkdir(exist_ok=True)
        print(k,i,len(probe),len(pairs),q,flush=True)
        raw=emit(request(probe,*q))
        (folder/'input').write_bytes(raw)
        with (folder/'cells').open('wb')as out,(folder/'work').open('wb')as trace:
            run([build/'star',str(int(replay))],input=raw,stdout=out,stderr=trace,check=True)
        print('finished',k,i,flush=True)


def collect(data,source,dest,chosen,replay=False):
    p,infos=premises(data)
    queries=[]
    products=[]
    stock={}
    for k,i,v,probe,pairs,q in inventory(p,infos,chosen,replay):
        folder=source/f'key-{k}-{i}'
        check((folder/'input').read_bytes()==emit(request(probe,*q)),'left identity')
        hist=Counter()
        log=(folder/'work').read_text().splitlines()
        scans=[int(z.split()[1])for z in log if z.startswith('scans ')]
        work=[tuple(map(int,z.split()[1:]))for z in log if z.startswith('measured ')]
        caps,opp,room=q
        with (folder/'cells').open()as stream:
            for j,(((m,s),count),scan,w,line)in enumerate(zip(probe,scans,work,stream,strict=True)):
                observed=cells(line)
                check(len(observed)==w[-1] and all(x>0 for x in observed.values()),'cell counts')
                for (u,h),n in observed.items():
                    due=sum(max(0,(h>>(4*l)&15)+int(not(u>>(2*l))&b)-a)
                            for l,(a,b)in enumerate(zip(caps,opp,strict=True)))
                    check(due<=room,'query filter')
                    hist[u,h]+=count*n
                products.append((k,i,j,len(m),count,scan,*w))
        queries.append((k,i,len(pairs),len(probe),room,*(''.join(map(str,z))for z in q[:2]),
                        v,len(hist),sum(hist.values())))
        check(0<=sum(hist.values())<=v,'left volume')
        for r,x in pairs:
            check((r,x)not in stock,'overlapping queries')
            stock[r,x]=(k,i,q,hist)
    table(dest/'d6-queries.tsv','measured_key variant words cases room allowances opposite volume cells priced',queries)
    table(dest/'d6-products.tsv','measured_key variant case degree copies scans subsets splits '
          'retained products tested passed cells',products)
    return stock


if __name__=='__main__':
    parser=ArgumentParser()
    parser.add_argument('mode',choices=('compile','solve','collect'))
    parser.add_argument('data',type=Path)
    parser.add_argument('build',type=Path)
    parser.add_argument('dest',type=Path)
    parser.add_argument('keys',nargs='*',type=int)
    parser.add_argument('--reverse',action='store_true')
    args=parser.parse_args()
    if args.mode=='compile':
        compile_star(args.build)
    elif args.mode=='solve':
        solve(args.data,args.build,args.dest,args.keys or QUERIES,args.reverse)
    else:
        collect(args.data,args.dest,args.dest,args.keys or QUERIES,args.reverse)
