"""Measure A33 d2 under the pinned A32 observations and fee partition."""
from pathlib import Path
import sys

from a15_d2_report import table
from a29_d2 import solve
from a31_d2 import direct, local, source, routed
from a33_d2_conflicts import filters
from a32_d2 import four, solve_four
from a30_d2 import PUB, check, records, tail_request

PLAN = PUB/'A33-B33/d2-plan.tsv'


def problem(data,out,name):
    box,arm,h = name.split('-')
    if arm=='single':
        check(box in ('3','5') and h in ('0','1'),'unsupported four-mark job')
        b,h = int(box),int(h)
        raw,free,earned,missing = four(data,out,b,arm)
        floor = (13 if b==3 else 9)+h
        check(not missing and earned==(int(b==3),1,1,1),'different refunds')
        mask = sum(v<<i for i,v in enumerate(earned))
        def recode(s,control):
            fields = s.split()
            fields[0] = str((3456 if b==3 else 2048)<<20)
            fields[4] = str(0 if control else floor)
            fields[5] = str(0 if control else mask)
            fields[7] = str(h)
            return ' '.join(fields)+'\n'
        return 'four',floor,recode(raw,False),recode(free,True),earned,missing
    if box=='91':
        h = int(h)
        check(arm[0] in 'epqjkuv' and h in (0,1,2,3),'unknown exchange reading')
        joint = arm[0] in 'jkuv'
        if joint:
            old,_ = source(data)
            a,b = (old.axes[k]['mark'][1:] for k in (2,1))
            delta = [(j,local(*a,j),local(*b,j)) for j in range(old.n+1)
                     if local(*a,j)!=local(*b,j)]
            check(delta==[(14,2,1),(55,2,1)] and h in (1,2),'unverified fourth axis')
        p = direct(data,'p'+arm[1:],h)
        q = direct(data,'q'+arm[1:],h)
        floor = 10+h
        def recode(i):
            values = list(map(int,p[i].split()))
            old = list(map(int,q[i].split()))
            n = values[2]
            k = 10+11
            check(n==76 and old[k]==9 and values[k]==3 and values[:k]==old[:k]
                  and values[k+1:]==old[k+1:] and values[24]==13 and values[10+n]==14,
                  'changed branch or root')
            values[0] = (768 if h<=1 else 1536 if h==2 else 2560)<<20
            values[k] = {'p':3,'q':9,'e':10,'j':3,'k':10,'u':3,'v':10}[arm[0]]
            values[24] = 15
            values[10+n] = 33 if joint else 22
            if arm[0] in 'uv' and i==0:
                check(arm[1:]=='00' and h==1,'unknown exclusion arm')
                cuts = {routed(x,(n,55,None)) for x in filters(data)}
                for j in range(11+n,len(values),4):
                    x = (values[j]<<64)|values[j+1]
                    if x in cuts:
                        cuts.remove(x)
                        values[j+3] = 255
                check(not cuts,'missing conditional exclusion')
            return str(0 if i else floor)+' '+' '.join(map(str,values))+'\n'
        mode = 'joint' if joint else 'exchange'
        return mode,floor,recode(0),recode(1),(),[11] if arm[0]=='q' else []
    if box=='3' and arm in ('0','2'):
        h = int(h)
        prefix = 3 if arm=='0' else 2
        floor = 13+h
        raw,free,bonus,missing = tail_request(data,out,name,128+32*prefix+floor-prefix)
        def cap(s,control):
            fields = s.split()
            if control:
                fields[0] = '128'
            fields[1] = str(7360<<20)
            return ' '.join(fields)+'\n'
        return 'tail',floor,cap(raw,False),cap(free,True),bonus,missing
    raise ValueError(name)


def acquire(data,out,tools,names):
    work = []
    for name in names:
        mode,floor,raw,free,earned,missing = problem(data,out,name)
        run,tool = (solve_four if mode in ('four','joint') else solve),tools/mode
        work.append(run(tool,raw,earned,out/f'charts/{name}.json'))
        if work[-1][1]=='ok':
            work.append(run(tool,free,(),out/f'charts/{name}-free.json'))
        table(out/'d2-cost.tsv','query status work bytes nanoseconds',work)


if __name__=='__main__':
    acquire(*map(Path,sys.argv[1:4]),sys.argv[4:] or [r['query'] for r in records(PLAN)])
