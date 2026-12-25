"""Give each cherry proved too expensive for one reading a scalar exclusion."""
from collections import defaultdict
from pathlib import Path
import sys
from a15_d2_report import table
from a35_d2 import check,records,solve_four
from a35_d2_incidence import chart,events,orientation


def issue(out):
    groups=defaultdict(list)
    for r in records(out/'d2-choices.tsv'):
        groups[r['arm'],int(r['trigger'])].append(int(r['split'],16))
    for (arm,trigger),cuts in groups.items():
        check(len(set(cuts))==len(cuts) and 0<len(cuts)<=24,'duplicated cuts')
        yield arm,trigger,tuple(cuts)


def problem(data,arm,cuts):
    mode,floor,text,_,_,_=chart(data,arm,1)
    raw=list(map(int,text.split()))
    initial=events(raw)
    rows=initial.copy()
    for x in cuts:
        z=orientation(x)
        check(z not in rows,'not a new edge')
        rows[z]=(0,255)
    fields=raw[:12+raw[3]]
    fields[4]=len(rows)
    check(len(rows)<=127 and floor==11,'overwide panel')
    for x in sorted(rows,key=lambda y:(y.bit_count(),y)):
        fields.extend((x>>64,x&((1<<64)-1),*rows[x]))
    check(events(fields)==rows,'lost physical event')
    return ' '.join(map(str,fields))+'\n'


def acquire(data,out,tool):
    (out/'charts').mkdir(parents=True,exist_ok=True)
    costs=[]
    for arm,trigger,cuts in issue(out):
        f=out/f'charts/{arm}-{trigger}.json'
        row=solve_four(tool,problem(data,arm,cuts),(),f)
        costs.append(row)
        table(out/'d2-cost.tsv','query status work bytes nanoseconds',costs)
        check(row[1]=='ok','refused veto chart')


if __name__=='__main__':
    acquire(*map(Path,sys.argv[1:]))
