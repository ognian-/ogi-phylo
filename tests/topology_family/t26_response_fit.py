"""Fit d10 T25 only. A complete prefix lock must precede any live donor label."""
from collections import Counter
import json
from pathlib import Path
from random import Random
import sys
import numpy as np

from a15_founder import check,table
from a15_founder_native import digest
from t25_response_acquire import writepins,checkpins
from t26_response_core import HERE,bits,live,save

SOURCES=('t26_response_protocol.txt','t26_response_core.py','t26_response_fit.py',
         't25_response_acquire.py','t25_paths.py','t18_walk.py','b25_packet.py')
MODELS=('exposure','persist','direct','ridge','temporal','spectral','shuffle')
TASKS=('bundle','usage','change','recovery')
LAMBDA=0.1
RANK=8


def changed(a,b):
    # JSON object keys are strings. Normalize in case an in-memory replay
    # supplies integer masks.
    x={int(k):v for k,v in a['hist'].items()}
    y={int(k):v for k,v in b['hist'].items()}
    return any(x[k]*b['count']!=y.get(k,0)*a['count'] for k in x)


def merit(a,b):
    # Minimum score dominates. Volume is measured relative to the background.
    return b['score']-a['score']+.25*bits(a['extra'])/max(1,bits(a['count']))


def observations(group,task,target=None):
    """Task-specific design with dense row order independent of outcomes."""
    for j,item in enumerate(group['items']):
        label=target['items'][j] if target is not None else None
        if task in ('bundle','usage'):
            present=merit(item,group) if task=='bundle' else 0
            direct=present if task=='bundle' else 1-item['hist'].get('0',item['hist'].get(0,0))/item['count']
            actual=None if label is None else (merit(label,target) if task=='bundle'
                                               else int(changed(item,label)))
            yield (group['g'],j,-1),item,actual,[item['expo'],present,direct]
        else:
            for k,p in enumerate(item['pairs']):
                if (p['gap'] is None)!=(task=='recovery'): continue
                actual=None
                if label is not None:
                    q=label['pairs'][k][0]
                    check(p['gap'] is None or q is not None,'lost finite replacement')
                    actual=int(q!=p['gap'])
                proxy=int(p['estimate']!=p['gap'])
                yield (group['g'],j,k),p,actual,[item['expo'],0,proxy]


def center(x,keys):
    out=x.copy()
    for g in sorted({k[0] for k in keys}):
        rows=[j for j,k in enumerate(keys) if k[0]==g]
        out[rows]-=out[rows].mean(axis=0)
    return out


def design(train,test,name):
    x=np.array([r[1][name] for r in train+test],dtype=float)
    n=len(train)
    s=x[:n].std(axis=0)
    keep=s>1e-10
    x=np.clip(((x-x[:n].mean(axis=0))[:,keep])/s[keep],-5,5)
    return x/max(1,x.shape[1])**.5


def solve(x,n,y):
    # x is training-scaled. Fit in primal space rather than constructing
    # a square sample kernel for variable numbers of pairs.
    p=x[:n].T@x[:n]+n*LAMBDA*np.eye(x.shape[1])
    return x@np.linalg.solve(p,x[:n].T@y)


def model(train,test,task):
    d=design(train,test,'d')
    t=design(train,test,'t')
    n=len(train)
    y=np.array([r[2] for r in train],dtype=float)
    m=float(y.mean())
    if task=='bundle':
        y=center(y,[r[0] for r in train])
        m=0.
    z=y-m
    main=solve(d,n,z)
    residual=z-main[:n]
    def extra(x):
        # Remove training-predictable direct coordinates. Decompose only
        # training residual features, then apply their basis out of sample.
        r=x-solve(d,n,x[:n])
        _,s,v=np.linalg.svd(r[:n],full_matrices=False)
        valid=s>1e-8
        k=min(RANK,int(valid.sum()))
        a=r@v[:k].T
        fraction=float(sum(s[:k]**2)/max(1.e-12,sum(s**2)))
        return solve(r,n,residual),solve(a,n,residual),int(valid.sum()),k,fraction
    full,trunc,rank,k,fraction=extra(t)
    rng=Random('t26-response-'+task)
    shuffled=t.copy()
    for lo,hi in ((0,n),(n,len(t))):
        for g in sorted({r[0][0] for r in (train+test)[lo:hi]}):
            indices=[j for j in range(lo,hi) if (train+test)[j][0][0]==g]
            shuffled[indices]=t[rng.sample(indices,len(indices))]
    null=extra(shuffled)[1]
    result=np.stack((m+main,m+main+full,m+main+trunc,m+main+null),axis=1)[n:]
    if task!='bundle': result=np.clip(result,0,1)
    check(np.isfinite(result).all(),'nonfinite prediction')
    return result,[n,len(test),round(m,9),int(np.sum(z*z)>0),d.shape[1],t.shape[1],
                   rank,k,round(fraction,9)]


def fit(train,groups,save_to):
    forecasts=[]
    summary=[]
    for h in (1,2):
        for task in TASKS:
            tr=[r for frame,targets in train for r in observations(frame,task,targets[h-1])]
            te=[r for g in groups for r in observations(g,task)]
            if not te:continue
            outputs,rec=model(tr,te,task)
            summary.append([task,h,*rec])
            for (key,_,_,bench),out in zip(te,outputs,strict=True):
                forecasts.append([task,h,*key,*[f'{s:.10f}' for s in (*bench,*out)]])
    table(save_to/'forecast.tsv','task horizon group offer pair '+' '.join(MODELS),forecasts)
    table(save_to/'fit.tsv','task horizon train test mean varied direct_width temporal_width '
                           'rank retained energy',summary)


def lock(path,root_training):
    check(not (path/'forecast.sha256').exists(),'closed forecast')
    if path!=root_training:
        (path/'train.json').write_bytes((root_training/'train.json').read_bytes())
    train=json.loads((path/'train.json').read_text())
    groups=json.loads((path/'prefix.json').read_text())
    fit(train,groups,path)
    (path/'code.sha256').write_text(writepins(HERE,SOURCES))
    names=['train.json','prefix.json','code.sha256','fit.tsv','forecast.tsv','inputs.sha256']
    (path/'forecast.sha256').write_text(writepins(path,names))
    print('forecast',digest(path/'forecast.sha256'),flush=True)


def check_lock(path):
    checkpins(path,path/'forecast.sha256')
    checkpins(HERE,path/'code.sha256')


def primary(root,path):
    folder=path.parent/'temporal'
    check(not (path/'forecast.sha256').exists(),'closed forecast')
    save(path/'prefix.json',live(root,folder))
    (path/'inputs.sha256').write_text(writepins(folder,['opening.sha256']))
    lock(path,path)


if __name__=='__main__':
    primary(*(Path(x).resolve() for x in sys.argv[1:]))
