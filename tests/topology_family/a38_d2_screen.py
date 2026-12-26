"""Two more disjoint veto sets for each active and control branch."""
from pathlib import Path
import sys
from a15_d2_report import table
from a29_d2_exchange import check
from a33_d2_conflicts import direct_cover
from a34_d2_conflicts import Losses
from a35_d2 import records,solve_four
from a37_d2_screen import screen,choose,conditions
from a37_d2_native import issue,problem as original
from c37_sources import verify
from c38_sources import A37

ARMS=(('u11',1),('v11',1),('j00',0),('k00',0))


def select(data,out,audit):
    verify(data,A37,37,{'d2'})
    source=data/A37/'d2'
    previous={(arm,t):cuts for arm,t,cuts in issue(source)}
    cases=[]
    picks=[]
    for arm,t in ARMS:
        old=previous[arm,t]
        pool=screen(data,arm,t,audit)
        check(tuple(int(r[4],16)for r in choose(pool))==old,'old veto set')
        cases.extend(pool)
        options=[r for r in pool if int(r[4],16)not in old]
        selected=[]
        for name in ('a','b'):
            batch=choose(options,32,1)
            common=set.intersection(*(set(r[2:4])for r in batch))
            check(len(common)==1 and len(batch)==32,'missing star')
            center=common.pop()
            options=[r for r in options if center not in r[2:4]]
            picks.extend([(*r,name,center)for r in batch])
            selected.extend(batch)
        if audit:
            yes,no=conditions(data,arm,t)
            proof=Losses(data,sorted(yes|{int(r[4],16)for r in selected}))
            for r in selected:
                group=yes|{int(r[4],16)}
                edges,real=proof.inputs(group,frozenset(no&proof.splits))
                direct_cover(real,tuple(group),edges,r[6])
    fields='arm trigger i j split edges payment tests eligible'
    table(out/'d2-pair-screen.tsv',fields,cases)
    table(out/'d2-choices.tsv',fields+' set center',picks)


def panels(data,out):
    old={(arm,t):cuts for arm,t,cuts in issue(data/A37/'d2')}
    rows=list(records(out/'d2-choices.tsv'))
    check(len(rows)==64*len(ARMS),'incomplete selection')
    for arm,t in ARMS:
        base=old[arm,t]
        a,b=[tuple(int(r['split'],16)for r in rows if r['arm']==arm and int(r['trigger'])==t
                   and r['set']==s and r['eligible']=='1') for s in 'ab']
        check(len(base)==24 and len(a)==len(b)==32 and len(set(base+a+b))==88,'divergent cut sets')
        for tag,group in [('a',a),('b',b),('both',a+b)]:
            yield arm,t,tag,base+group


def problem(data,arm,cuts):
    v=original(data,arm,cuts).split()
    check(int(v[1])==2560<<20,'wrong original limit')
    v[1]=str(16<<30)
    return ' '.join(v)+'\n'


def acquire(data,out,tool):
    (out/'charts').mkdir(parents=True,exist_ok=True)
    # Reproduce the monolithic control at its inherited and extended
    # storage limits on the first new arm. Neither refusal contributes
    # a price. The projected chart is a separate acquisition.
    attempts=[]
    arm,t,tag,cuts=next(panels(data,out))
    check((arm,t,tag)==('u11',1,'a'),'changed control')
    f=out/f'{arm}-{t}-{tag}.json'
    check(not f.exists(),'existing quote')
    for get in (original,problem):
        text=get(data,arm,cuts)
        row=solve_four(tool,text,(),f)
        attempts.append((*row,int(text.split()[1])))
        check(row[1]=='memory' and not f.exists(),'changed monolithic control')
    table(out/'d2-attempts.tsv','query status work bytes nanoseconds limit',attempts)


if __name__=='__main__':
    data,out=map(Path,sys.argv[1:3])
    out.mkdir(exist_ok=True,parents=True)
    op=sys.argv[3]
    if op=='price':acquire(data,out,Path(sys.argv[4]))
    else:
        check(op in ('screen','audit'),'mode')
        select(data,out,op=='audit')
