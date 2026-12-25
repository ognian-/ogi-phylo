"""Fixed optional-read decisions by position. Fit on completed batches only."""
from collections import Counter,defaultdict
from pathlib import Path
from unittest.mock import patch
from tempfile import TemporaryDirectory
import json
import sys
from optimal import check
from a15_founder_native import read
from t29_live_open import save
from t35_founders import history
from c37_sources import A35,A36
import t36_reads


def rename(number):
    def write(path,rows):
        save(path.with_name(path.name.replace('t36-',f't{number}-')),rows)
    return write


def batches(root,studies):
    for i,tag in enumerate(studies):
        with TemporaryDirectory() as d:
            past=tuple(s+'/temporal' for s in studies[1:i])
            loader=t36_reads.cohort_history if i else lambda _:history()
            with patch.object(t36_reads,'cohort_history',loader):
                t36_reads.rewards(root,root/tag/'temporal',Path(d),past)
            yield read(Path(d)/'t36-founders.tsv')


def decisions(records):
    seen=defaultdict(list)
    for r in sorted(records,key=lambda z:int(z['seed'])):
        g=int(r['group'])
        i=len(seen[g])
        seen[g].append(r)
        check(i<4 and int(r['gain'])==2,'unexpected position')
        ret=18-int(r['cost'])
        value=ret if int(r['destination'])<=17 else 0
        yield g,i,dict(skip=0,take=ret,read=value-1)
    check(all(len(x)==4 for x in seen.values()) and len(seen)==10,'missing founder')


def train(root,studies):
    paid=[Counter() for _ in range(4)]
    for cohort in batches(root,studies):
        for g,i,file in decisions(cohort):
            paid[i].update(file)
    policy=[dict(slot=i,**v,choose=max(v,key=v.get))for i,v in enumerate(paid)]
    return json.dumps(policy,indent=2)+'\n'


def apply(root,src,dest,number,studies,plan):
    check(train(root,studies)==plan.read_text(),'changed training results')
    policy=[r['choose']for r in json.loads(plan.read_text())]
    with patch.object(t36_reads,'save',rename(number)):
        t36_reads.rewards(root,src,dest,tuple(s+'/temporal' for s in studies[1:]))
    groups=defaultdict(Counter)
    for g,i,values in decisions(read(dest/f't{number}-founders.tsv')):
        for panel in ('all','fresh' if g<8 else 'reserve'):
            for k in ('all',str(i)):
                z=groups[panel,k]
                z.update(values)
                v=values[policy[i]]
                z.update(size=1,lookups=1,optional=int(policy[i]=='read'),
                         public=v,paid=v-1,oracle=max(values['take'],0))
    save(dest/f't{number}-positions.tsv',[dict(panel=p,slot=k,choice='mixed' if k=='all' else policy[int(k)],**z)
         for (p,k),z in groups.items()])


if __name__=='__main__':
    root,plan=map(Path,sys.argv[1:3])
    raw=train(root,(A35,A36,*sys.argv[3:]))
    if plan.exists():
        check(plan.read_text()==raw,'different policy')
    else:
        plan.write_text(raw)
    print(raw)
