"""Reissue A34 input masks with the wider A35 price and event support."""
from pathlib import Path
import sys
from a15_d2_report import table
from a29_d2 import check, records, solve
from a34_d2 import PUB,problem as last,solve_four

PLAN = PUB/'A35-B35/d2-plan.tsv'


def four(data,out,name):
    box,arm,h = name.split('-')
    check((box,arm) in (('3','exact'),('3','wide'),('5','wide')) and h=='2',
          'unexpected four-mark tail')
    mode,floor,raw,free,earned,miss = last(data,out,box+'-'+arm+'-1')
    check(not miss and mode=='four' and earned==(int(box=='3'),1,1,1),'changed grants')
    def fields(text,control):
        v = list(map(int,text.split()))
        check(v[4]==(0 if control else floor) and v[7]==1,'changed previous grade')
        v[0] = 6980<<20
        v[4] += int(not control)
        v[7] = 2
        return ' '.join(map(str,v))+'\n'
    return mode,floor+1,fields(raw,False),fields(free,True),earned,miss


def problem(data,out,name):
    if name.startswith('91-'):
        from a35_d2_incidence import chart
        _,arm,h = name.split('-')
        return chart(data,arm,int(h))
    if name in ('5-0-5','5-h-4'):
        from a30_d2 import tail_request
        # Both readings start at total credit 14. The first two
        # scores can each recover one unit, 574 recovers none.
        raw,free,earned,miss = tail_request(data,out,name,128+64+12)
        check(earned==(1,1,0) and miss==([] if name=='5-0-5' else [5]),
              'wrong slack-five credit')
        def recode(text,control):
            v = text.split()
            if control:
                v[0] = '128'
            v[1] = str(5888<<20)
            return ' '.join(v)+'\n'
        return 'tail',14,recode(raw,False),recode(free,True),earned,miss
    if name in ('52-loose-3','53-loose-3'):
        from a32_d2 import secondary
        from a28_d2 import routed
        b = int(name[:2])
        floor = 14+(b==53)
        raw,free,earned,miss = secondary(data,b,'loose',3,floor-1)
        check(earned==(0,1,0) and miss==[4,67+(b==53)],'wrong released observations')
        def reroot(text):
            v = list(map(int,text.split()))
            n = v[3]
            v[1] = 5504<<20
            v[11+n],v[11+7] = v[11+7],v[11+n]
            v[11+n],v[11+5] = v[11+5],v[11+n]
            events = []
            for j in range(12+n,len(v),4):
                x = v[j]<<64|v[j+1]
                y = routed(routed(x,(n,7,None)),(n,5,None))
                check(routed(routed(y,(n,5,None)),(n,7,None))==x,'changed physical edge')
                events.append((y,v[j+2],v[j+3]))
            v = v[:12+n]
            for x,m,t in sorted(events,key=lambda e:(e[0].bit_count(),e[0])):
                v += [x>>64,x&((1<<64)-1),m,t]
            return ' '.join(map(str,v))+'\n'
        return 'credit',floor,reroot(raw),reroot(free),earned,miss
    return four(data,out,name)


def measure(data,out,tools,name):
    mode,floor,raw,free,earned,missing = problem(data,out,name)
    tool = tools/mode
    run = solve_four if mode in ('four','joint') else solve
    rows = [run(tool,raw,earned,out/f'charts/{name}.json')]
    if rows[-1][1]=='ok':
        rows.append(run(tool,free,(),out/f'charts/{name}-free.json'))
    return rows


def acquire(data,out,tools,names):
    work = []
    for name in names:
        work.extend(measure(data,out,tools,name))
        table(out/'d2-cost.tsv','query status work bytes nanoseconds',work)


if __name__=='__main__':
    acquire(*map(Path,sys.argv[1:4]),sys.argv[4:] or [r['query'] for r in records(PLAN)])
