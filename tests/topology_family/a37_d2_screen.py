"""Price receiver conflicts of all eligible previously unobserved cherries at box 91."""
from collections import Counter
from itertools import combinations
from pathlib import Path
import sys
from a15_d2_report import table
from a29_d2_exchange import source,check
from a33_d2_conflicts import direct_cover
from a34_d2_conflicts import Losses
from a34_d2_trigger import exclusions
from a35_d2_branches import flag_of
from a35_d2_incidence import mandatory,chart,events,orientation
from a35_d2_proofs import closure
from a36_d2_losses import readings

ARMS=('u11','v11','j00','k00')
LEVEL={'11':0,'00':1}


def conditions(data,arm,trigger):
    yes,no=mandatory(data,arm[1:],0,trigger)
    if arm[0]in'uv':
        check(trigger,'unlicensed trigger')
        no|=exclusions(data)[0][flag_of(arm)]
    return frozenset(yes),frozenset(no)


def cherries(p,fields,yes,no):
    # The last slot is the exterior in the original coordinates.
    full=(1<<(p.n+1))-1
    already=set(events(fields))
    labels=fields[11:11+p.n]
    special=sum(1<<j for j,z in enumerate(labels) if z in (10,15))
    for i,j in combinations(range(p.n+1),2):
        x=(1<<i)|(1<<j)
        if j==p.n:x^=full
        native=orientation(x)
        check(orientation(native)==x,'bad orientation')
        if native in already or x in yes|no or (special&native).bit_count()>1:
            continue
        if all((x&t) in (0,x,t) for t in yes):
            yield i,j,x


def screen(data,arm,trigger,audit=False):
    p,_=source(data)
    yes,no=conditions(data,arm,trigger)
    fields=list(map(int,chart(data,arm,1)[2].split()))
    candidates=list(cherries(p,fields,yes,no))
    loss=Losses(data,sorted(yes|{x for i,j,x in candidates}))
    missing=frozenset(no&loss.splits)
    flags=flag_of(arm)
    high=LEVEL[arm[1:]]
    cases=[]
    for i,j,x in candidates:
        group=yes|{x}
        graph=loss.graph[x]
        payment=tests=eligible=-1
        if graph:
            payment,tests=loss.solve(group,missing)
            if payment>2*trigger+high:
                # A useful exclusion should not already be impossible
                # from the bare score-two constraints at zero slack.
                eligible=0
                for _,have,absent,marks in readings(p,flags,(0,)*4,group,no):
                    if closure(p.n,have,absent,marks,audit):
                        eligible=1
                        break
        cases.append((arm,trigger,i,j,hex(x),len(graph),payment,tests,eligible))
    if audit:
        for _,_,i,j,s,g,payment,tests,eligible in choose(cases):
            group=yes|{int(s,16)}
            edges,real=loss.inputs(group,missing)
            direct_cover(real,tuple(group),edges,payment)
    print(arm,trigger,len(cases),Counter(r[-1] for r in cases),flush=True)
    return cases


def choose(rows,limit=24,stars=2):
    possible=[r for r in rows if r[-1]==1]
    result=[]
    for _ in range(stars):
        if not possible or len(result)==limit:break
        pivot=Counter(j for r in possible for j in r[2:4]).most_common(1)[0][0]
        options=[r for r in possible if pivot in r[2:4]]
        options.sort(key=lambda r:(-r[6],-r[5],r[2],r[3]))
        result.extend(options[:limit-len(result)])
        possible=[r for r in possible if pivot not in r[2:4]]
    return result


def selection(data,out,audit):
    allcases=[]
    chosen=[]
    for arm,trigger in [('u11',1),('v11',1),('j00',0),('k00',0),('j00',1),('k00',1)]:
        cases=screen(data,arm,trigger,audit)
        allcases.extend(cases)
        chosen.extend(choose(cases))
    fields='arm trigger i j split edges payment tests eligible'
    table(out/'d2-pair-screen.tsv',fields,allcases)
    table(out/'d2-choices.tsv',fields,chosen)
    return chosen


if __name__=='__main__':
    data,out=map(Path,sys.argv[1:3])
    out.mkdir(exist_ok=True,parents=True)
    selection(data,out,'--audit'in sys.argv)
