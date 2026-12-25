"""Differences in the price of two offers on the same d6 resolution."""
from collections import Counter
from functools import lru_cache
from io import StringIO
from pathlib import Path
from subprocess import run
from itertools import combinations
import os,sys

from a26_marked import read,key,table,check
from a26_marked_prices import curve,hierarchy
from a28_d6 import MENUS
from a31_d6 import layout
from a32_d6 import cells
from a35_d6 import premises,terms,contexts,LI,PANEL
from a35_d6_credit import right_bank,replies
from a35_d6_wide import cost
from a36_d6 import PREVIOUS,HERE

BLOCK=(807,2205,1815)
TRIO=tuple(PANEL.index(i)for i in BLOCK)


def build_saturated(build):
    # Seven is above all the breakpoints and above any passing
    # detachment (requested allowance <=3, at most four units spare).
    s=(HERE/'a31_d6_left.cpp').read_text()
    check(s.count('if ((score+cap)&flags) continue;')==2,'old transfer changed')
    for v in ('score','next'):
        s=s.replace('if (('+v+'+cap)&flags) continue;',v+'=saturate('+v+');')
    tag='  explicit Response(int width)'
    s=s.replace(tag,'''  Word saturate(Word x)const {
    Word h=flags&x;
    return (x^h)|(h-(h>>3));
  }
'''+tag)
    (build/'saturated.cpp').write_text(s)
    run([os.environ.get('CXX','g++'),'-O3','-std=c++17',build/'saturated.cpp',
         '-lgmpxx','-lgmp','-o',build/'saturated'],check=True)


def common(build,infos,ts,reverse):
    cases={r:[]for r in MENUS}
    for t in ts:cases[t.r].append((0,t.x,0,0))
    ids,menus=layout(infos,cases,0,BLOCK[::-1]if reverse else BLOCK)
    s=StringIO()
    print(3,7,7,7,file=s)
    for k,nodes in menus.items():
        print(len(nodes),file=s)
        for n,tips,children in nodes:
            if reverse:tips,children=tips[::-1],children[::-1]
            print(len(tips),len(children),*tips,*children,file=s)
    receipt=run([build/'saturated'],input=s.getvalue(),text=True,capture_output=True,check=True)
    records=[cells(t)for t in receipt.stdout.splitlines()]
    result={}
    for (r,x),i in ids.items():
        h,volume=hierarchy(infos[r][-1][0],x)
        block={}
        for (root,score),n in records[i].items():
            values=tuple(4*(score>>(4*j)&15)+(root>>(2*j)&3)for j in range(3))
            block[values[::-1]if reverse else values]=n
        check(sum(block.values())==volume,'common response mass')
        for j,s in enumerate(BLOCK):
            exact=Counter()
            for u,z,n in curve(h,infos[r][4][infos[r][2].index(s)]):
                exact[4*min(z,7)+u]+=n
            joint=Counter()
            for y,n in block.items():joint[y[j]]+=n
            check(exact==joint,'different physical marginal')
        result[r,x]=block
    print('shared triples',len(ids),len(menus),receipt.stderr.strip(),flush=True)
    return result


def responses(t,c,bank,infos,reverse):
    pieces=Counter()
    volume=0
    for right,n in replies(t,c,bank,infos):
        volume+=n
        free=t.room-sum(cost(c.L[6][j],z,c.fees[j],reverse)for j,z in enumerate(right)
                        if j not in LI)
        if free>=0:
            req=tuple((right[j]&3,c.fees[j]-right[j]//4)for j in LI)
            pieces[req,free]+=n
    check(volume==c.R[-1],'incomplete right mass')
    return pieces


def separate(infos,r,x):
    info=infos[r]
    h,v=hierarchy(info[-1][0],x)
    return tuple(tuple(4*z+u for u,z,n in curve(h,info[4][info[2].index(s)]))for s in PANEL)


def convolution(groups,free):
    """Maximise the paid quote subject to the actual allowance."""
    reach={0:0}
    for pairs in groups:
        nxt={}
        for x,y in pairs:
            for a,b in reach.items():
                if a+x<=free:nxt[a+x]=max(nxt.get(a+x,-1),b+y)
        reach=nxt
    return max(reach.values(),default=-1)


def evaluate(data,build,dest,reverse=False):
    p,infos=premises(data)
    source=data/PREVIOUS
    bad={(key(r),int(r['rank'])):r for r in read(source,'d6-credit.tsv')if int(r['exact'])}
    queries=read(source,'d6-queries.tsv')
    ts=[t for t in terms(p)if (t.r,t.i)in bad]
    check(len(ts)==len(bad)==40 and {t.measured for t in ts}=={46,50,90},'wrong transfer panel')
    bank=right_bank(p,source,{(t.r,t.y):t for t in ts})
    shared=common(build,infos,ts,reverse)
    rows=[]
    samples=[]
    @lru_cache(maxsize=None)
    def contrast(r,x,caps,ops,req,free):
        def pair(j,y):
            m,a=req[j]
            return cost(y,m,a,reverse),cost(y,ops[j],caps[j],reverse)
        raw=separate(infos,r,x)
        groups=[{pair(j,y)for y in q}for j,q in enumerate(raw)]
        if sum(min(a for a,b in q)for q in groups)>free:return
        simple=[max(b-a for a,b in q)for q in groups]
        base=free+sum(simple)
        singles=convolution(groups,free)
        best=[base,singles,base,singles]
        # Saturation at seven must preserve every difference, not
        # only membership of the cheapest assignment.
        for j in TRIO:
            check(max(caps[j],req[j][1])<=7 and req[j][1]+free<=7,'unsafe saturation')
        for size in (2,3):
            for subset in combinations(TRIO,size):
                idx=tuple(TRIO.index(j)for j in subset)
                values=set()
                for y in shared[r,x]:
                    pairs=[pair(j,y[k])for j,k in zip(subset,idx,strict=True)]
                    values.add((sum(a for a,b in pairs),sum(b for a,b in pairs)))
                keep=[j for j in range(len(PANEL))if j not in subset]
                unconstrained=free+sum(simple[j]for j in keep)+max(b-a for a,b in values)
                conditional=convolution([values,*(groups[j]for j in keep)],free)
                offset=0 if size==2 else 2
                best[offset]=min(best[offset],unconstrained)
                best[offset+1]=min(best[offset+1],conditional)
        check(best[2]<=best[0]<=base and best[3]<=best[1]<=singles<=base,'nonmonotone fees')
        return base,singles,*best
    for t,c in zip(ts,contexts(infos,ts,reverse),strict=True):
        prior=bad[t.r,t.i]
        q=queries[int(prior['star'])]
        cap=tuple(map(int,q['allowances']))
        opp=tuple(map(int,q['opposite']))
        room=int(q['room'])
        misses=[0]*6
        need=0
        for (req,free),n in sorted(responses(t,c,bank,infos,reverse).items()):
            values=contrast(t.r,t.x,cap,opp,req,free)
            if values is None:continue
            need+=1
            for j,h in enumerate(values):misses[j]+=h>room
            if values[0]>room:
                samples.append((*t.r,t.i,t.measured,'/'.join(f'{m},{a}'for m,a in req),free,
                                n,room,*values))
        check((misses[0],need)==(int(prior['exact']),int(prior['cells'])),'old failure mismatch')
        rows.append((*t.r,t.i,t.measured,need,*misses,int(prior['joint'])*t.weight))
    stages='separate conditional pair conditional_pair triple conditional_triple'
    table(dest/'d6-common.tsv','box class rank measured_key replies '+stages+' weight',rows)
    table(dest/'d6-differences.tsv','box class rank measured_key demand free copies room '+stages,samples)
    print(len(samples),[sum(r[j]>0 for r in rows)for j in range(5,11)],flush=True)


if __name__=='__main__':
    data,build,dest=map(Path,sys.argv[1:4])
    reverse=len(sys.argv)>4
    if not reverse:build_saturated(build)
    evaluate(data,build,dest,reverse)
