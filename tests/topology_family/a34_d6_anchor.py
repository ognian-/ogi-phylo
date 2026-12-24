"""Measure and challenge the associations on the retained priority keys."""
from collections import Counter
from subprocess import run

from a26_marked import check,table
from a26_marked_prices import curve,hierarchy
from a31_d6 import layout,PHYSICAL
from a32_d6 import cells
from a33_d6_tail import SITES,CAPS
import a34_d6 as mod
from a34_d6_panels import query

# Each measured program starts with the three leading residual keys.
PROGRAMS=(('s735',735,3,mod.TARGETS),('s813',813,3,mod.TARGETS))


def inventory(infos,design_,program):
    label,site,cap,targets=program
    active=mod.keys(design_)
    full=design_[3][0]
    groups={r:[]for r in infos}
    mapping={}
    for (r,x),f in full.items():
        key=active.get(f)
        if key in targets:
            groups[r].append((0,x))
            mapping[r,x]=key
    ids,bank=layout(infos,groups,0,SITES+(site,))
    order=[]
    representatives={}
    for word,i in ids.items():representatives.setdefault(i,word)
    for k in targets:
        order.extend(sorted({ids[w] for w in ids if mapping[w]==k}))
    check(sorted(order)==list(range(len(bank))),'repeated or missing anchors')
    permutation={j:i for i,j in enumerate(order)}
    return {w:permutation[k]for w,k in ids.items()},[bank[k]for k in order],[
        (representatives[k],full[representatives[k]],mapping[representatives[k]])for k in order]


def emit(bank,cap,reverse):
    return (' '.join(map(str,(7,*CAPS,cap)))+'\n'+''.join(query(n,reverse)for n in bank)).encode()


def measure(program,bank,build,target,reverse):
    label,site,cap,targets=program
    with (target/f'd6-{label}.txt').open('wb')as stream:
        with (build/f'{label}.log').open('wb')as log:
            run([build/'anchor'],input=emit(bank,cap,reverse),stdout=stream,stderr=log,check=True)
    stats=(build/f'{label}.log').read_text().splitlines()
    check(len(stats)==len(bank)+1,'wrong anchor batch')
    return (label,0,len(bank),*map(int,stats[-1].split()))


def charts(infos,design_,programs,build,out,reverse):
    rows=[]
    entries={}
    with (build/'anchors').open('w')as stream:
        for program in programs:
            label,site,cap,targets=program
            ids,bank,representatives=inventory(infos,design_,program)
            base=len(rows)
            for w,i in ids.items():entries.setdefault(w,[]).append((base+i,site))
            with (out/f'd6-{label}.txt').open()as raw:
                for i,((r,x),full,key)in enumerate(representatives):
                    line=next(raw)
                    profile=cells(line)
                    total=Counter()
                    for (m,s),v in profile.items():total[m>>12,s>>24]+=v
                    info=infos[r]
                    h,volume=hierarchy(info[-1][0],x)
                    col=info[4][info[2].index(site)]
                    check(dict(total)=={(m,s):w for m,s,w in curve(h,col)if s<=cap},
                          'changed anchor marginal')
                    print(PHYSICAL.index(site),cap,full,line,end='',file=stream)
                    rows.append((base+i,label,site,cap,full,key,len(profile),volume,sum(total.values())))
                check(not raw.read(),'unexpected anchor')
    target=build if reverse else out
    table(target/'d6-anchors.tsv','profile program site cap full_key measured_key cells volume inside',rows)
    if reverse:run(['cmp',build/'d6-anchors.tsv',out/'d6-anchors.tsv'],check=True)
    count=0
    with (build/'old').open()as source,(out/'d6-rows.tsv').open()as quotes:
        next(quotes)
        with (build/'conditional').open('w')as dest:
            for a,b in zip(source,quotes,strict=True):
                box,c,i,x=a.split(None,4)[:4]
                matches=entries.get(((int(box),int(c)),int(x)))
                if not matches:continue
                previous=b.rsplit(None,1)[-1]
                for h,site in matches:
                    print(h,site,previous,a,end='',file=dest)
                    count+=1
    print('d6 anchored cases',len(rows),count,flush=True)
