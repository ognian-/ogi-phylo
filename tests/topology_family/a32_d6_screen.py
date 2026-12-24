"""Retrospective test of when the 960 root tie could affect A32 rows."""
from collections import Counter
from pathlib import Path
import sys

from a26_marked import check, read
from a32_d6 import PRIORITIES, ROW_HEADER, premises, prior


def screen(out,data):
    p,infos,groups=premises(data)
    mass,_=prior.collect(p,groups)
    (left,_),(right,menus)=prior.designs(infos,groups,mass)
    varying={int(r['key']) for r in read(out,'d6-aligned.tsv') if r['method']!='fixed'}
    # For detached left score two, a singleton root state 1 and a
    # tied root agree whenever the right root set includes state 1.
    sensitive=set()
    with (p.a31/'d6-right.txt').open() as stream:
        for i,line in zip(range(len(menus)),stream,strict=True):
            n,*data_=line.split()
            check(len(data_)==int(n)*3,'truncated right profile')
            if any(int(m)>>18&3==2 for m in data_[::3]):sensitive.add(i)
    possible=Counter()
    related=Counter()
    changed=Counter()
    rows=0
    with (out/'d6-rows.tsv').open() as stream:
        check(tuple(stream.readline().split())==ROW_HEADER,'different headings')
        for line in stream:
            fields=line.split()
            b,c,i,x,y,e,k=map(int,fields[:7])
            ref=(b,c)
            check(k==left[ref,x] and (x,y,e)==groups[ref][i-1][1:4],'unexpected identity')
            rows+=1
            if k in varying:
                related[k]+=1
                if right[ref,y] in sensitive:possible[k]+=1
            if fields[ROW_HEADER.index('five')]!=fields[ROW_HEADER.index('joint')]:
                changed[k]+=1
    check(rows==sum(map(len,groups.values())) and not changed,'unexpected A32 screen')
    print('right profiles with any singleton state 2',len(sensitive),'of',len(menus))
    print('varying 960 keys',len(varying),'rows',sum(related.values()))
    print('possibly sensitive keys',len(possible),'rows',sum(possible.values()))
    print('priority rows possibly sensitive',sum(possible[i] for i in PRIORITIES))
    print('different five and joint row counts',sum(changed.values()),'of',rows)
    print('key rows possibly_sensitive')
    for i,n in sorted(possible.items(),key=lambda z:(-z[1],z[0])):print(i,related[i],n)


if __name__=='__main__':
    out,data=map(Path,sys.argv[1:])
    screen(out,data)
