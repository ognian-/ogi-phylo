"""Check all obstruction deletions and compare siblings with disconnected rules."""
from collections import Counter
import csv
from functools import reduce
from itertools import combinations
from math import prod
from operator import and_
from pathlib import Path
import subprocess as sp
import sys
from optimal import check
from s38_five import Test,kind,Hierarchy,schedules,data,locks,save
from s36_adjacent import resolve
from s37_separator_trials import bits


def records(f):
    with f.open()as fp:return list(csv.DictReader(fp,delimiter='\t'))


def explicit(tool,n,domains):
    check(0<len(domains)<=12,'literal panel')
    lines=[f'{n} {len(domains)}']
    for z in domains:lines.append(' '.join(map(str,(z.score,*z.rows))))
    response=sp.run([tool],input='\n'.join(lines)+'\n',text=True,stdout=sp.PIPE,check=True)
    records=response.stdout.splitlines()
    check(records.pop()==f'-1 {prod(range(1,2*n-2,2))}','incomplete census')
    names=[set()for _ in domains]
    for v in records:
        i,*masks=map(int,v.split())
        key=tuple(sorted(masks))
        check(len(set(key))==n-1 and key[-1]==(1<<n)-1 and key not in names[i],'duplicated tree')
        names[i].add(key)
    for z,group in zip(domains,names,strict=True):
        check(len(group)==z.joint(())[0],'incorrect named support')
    return [sorted(a)for a in names]


def signature(test,names):
    every=(1<<len(names))-1
    leaves={1<<j:every for j in range(test.z.n)}
    for i,tree in enumerate(names):
        for x in tree:leaves[x]=leaves.get(x,0)|1<<i
    members=[leaves[a]&leaves[b]&leaves[c]for a,b,c in test.rules]
    check(all(members) and sum(x.bit_count()for x in members)==len(names)*(test.z.n-1),
          'lost literal edge')
    return leaves,members,every


def price(test,members,family,group,lock,active):
    z=test.z
    clades={x for i in group for x in test.rules[i]}
    mass=reduce(and_,(members[i]for i in group),family).bit_count()
    assign=reduce(and_,(test.ids[i]for i in group),active)
    calls=sum(resolve(z.n,(*clades,*test.plans[j][2]))for j in bits(assign))
    value,bill=z.joint(clades,**locks(z,lock))
    check(value==mass and bool(mass)==bool(assign) and calls>=mass,'unsupported query')
    return value,bill,assign.bit_count(),calls


def audit(tool,dest,k):
    n=k*2
    table=records(dest/f's38-failures-{k}.tsv')
    if k==4:
        pub=Path(__file__).resolve().parents[2]/'publication/A37-B37/s37-hierarchy.tsv'
        control=[r for r in records(pub)if r['k']=='4']
        def key(r):
            return r['n'],r['idx'],r['lock']
        for v,w in zip(sorted(table,key=key),sorted(control,key=key),strict=True):
            check(tuple(v[t]for t in ('n','idx','lock','level4'))==
                  tuple(w[t]for t in ('n','idx','lock','minimal')),'wrong literal baseline')
    parents={i:p for i,(p,extra)in enumerate(schedules(n))if not extra}
    targets=[r for r in table if int(r[f'level{k}'])]
    check(targets and all(int(r['n'])==n and int(r['idx'])in parents for r in targets),
          'new minimal domain')
    models=[Hierarchy(data(p))for p in parents.values()]
    examples=explicit(tool,n,models)
    physical=[]
    control=[]
    for idx,z,names in zip(parents,models,examples,strict=True):
        test=Test(z)
        leaves,members,every=signature(test,names)
        records_by_idx=[r for r in targets if int(r['idx'])==idx]
        for r in records_by_idx:
            lock=r['lock']
            active=test.active(lock)
            cond=locks(z,lock)
            family=every
            for x in cond['present']:family&=leaves[x]
            for x in cond['absent']:family&=~leaves[x]
            check(family.bit_count()==z.joint((),**cond)[0],'lock')
            count=0
            for ids in test.search(active,k,Counter()):
                tests=[price(test,members,family,g,lock,active)
                       for g in [ids,*[ids[:i]+ids[i+1:]for i in range(k)]]]
                joint=tests[0][0]
                check(joint==0 and min(z0[0]for z0 in tests[1:])>0,'nonminimal obstruction')
                count+=1
                physical.append(dict(n=n,idx=idx,lock=lock,kind=kind([test.rules[i]for i in ids]),
                       rules=','.join('%x/%x'%test.rules[i][:2]for i in ids),family=family.bit_count(),
                       joint=joint,omit=','.join(str(v)for v,b,p,a in tests[1:]),
                       signed=sum(b for v,b,p,a in tests),assignments=sum(p for v,b,p,a in tests),
                       raw=sum(a for v,b,p,a in tests),names=sum(v for v,b,p,a in tests)))
            check(count==int(r[f'level{k}']),'lost occurrence')
        # Positive controls. Take the first actual rule set for each
        # incidence shape on every alignment. Charge the corresponding
        # signed solver, including each purchase on its own.
        lock='?'*(k-1)
        active=test.active(lock)
        prior={}
        for i in range(len(names)):
            present=[j for j,s in enumerate(members)if s>>i&1]
            for group in combinations(present,k):
                label=kind([test.rules[x]for x in group])
                if label in prior:continue
                prior[label]=group
            if len(prior)==4:break
        for label,group in sorted(prior.items()):
            v,b,p,a=price(test,members,every,group,lock,active)
            separate=[price(test,members,every,(i,),lock,active)for i in group]
            check(0<v<=min(w[0]for w in separate),'missing literal member')
            control.append(dict(n=n,idx=idx,kind=label,trees=len(names),
                   rules=','.join('%x/%x'%test.rules[i][:2]for i in group),joint=v,visits=b,
                   assignments=p,raw=a,marginal=min(w[0]for w in separate),single=sum(w[1]for w in separate)))
        test.union.cache_clear()
        print('literal',n,idx,len(names),len(physical),flush=True)
    check({'siblings','separate','disconnected'}<={r['kind']for r in control},'physical controls')
    save(dest/f's38-literal-{k}.tsv',physical)
    save(dest/f's38-positive-{k}.tsv',control)


if __name__=='__main__':
    tool,dest=map(Path,sys.argv[1:3])
    for k in map(int,sys.argv[3:]or ['4','5']):audit(tool,dest,k)
