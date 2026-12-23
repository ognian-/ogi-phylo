"""Freeze T25 held forecasts using only training outcomes. Single BLAS thread."""
from collections import defaultdict
from math import log2
from pathlib import Path
from random import Random
import sys

import numpy as np

from a15_founder import check,table
from a15_founder_native import read
from t25_response_acquire import HERE, Physical, cases, checkpins, load, writepins
from t25_response_features import identity

GROUP=6
N=GROUP*len(cases('train'))
M=GROUP*len(cases('held'))
RANK=12
PENALTY=0.1
SOURCES=('t25_response_protocol.txt','t25_response_acquire.py','t25_response_features.py',
         't25_response_fit.py','t24_predict.py','t21_acquire.py','t18_walk.py',
         't18_policy.py','t19_native.py','a15_founder.py')
BILLS={
    'anchor':'','random':'','expose':'d','direct':'d','names':'i','relative':'dp',
    'level':'dp','current':'dpc','anon':'dpch','combined':'idpch',
    'resNames':'id','resCurrent':'dpc','resAnon':'dpch',
    'resAll':'idpch','resFull':'idpch','resShuffle':'idpch',
}


def demean(x):
    y=x.reshape((-1,GROUP)+x.shape[1:])
    return (y-y.mean(axis=1,keepdims=True)).reshape(x.shape)


def scale(k):
    tr=float(np.trace(k[:N])/N)
    check(tr>1e-12,'null kernel')
    return k/tr


def name_kernel(root,out):
    """Incidence of *all* legal rotations, independent of price or prior use.

    Form only the centered test/train and train/train products. Index tokens
    by alignment. An unseen alignment has no transferable named coordinates.
    """
    vocab=defaultdict(list)
    k=np.zeros((N+M,N))
    e={}
    ix=0
    billed=[]
    for part in ('train','held'):
        for p,i in cases(part):
            if p not in e: e[p]=Physical(root,p)
            _,peers=load(e[p],out/part/f'{p}-{i}')
            n=0
            for t in peers:
                tokens=identity(t)
                check(len(tokens)==2*(e[p].n-2),'operation count')
                if part=='train':
                    for token in tokens: vocab[p,token].append(ix)
                for token in tokens:
                    match=vocab.get((p,token),())
                    n+=len(match)
                    for j in match:
                        k[ix,j]+=1
                        if ix<N and ix!=j: k[j,ix]+=1
                ix+=1
            billed.append((p,i,n))
    k=demean(demean(k).T).T
    check(ix==N+M and np.max(np.abs(k[:N]-k[:N].T))<1e-10,'name kernel')
    return scale(k),billed,len(vocab)


def numeric(rows,keys):
    """Center within risk set then scale by training second moments only."""
    x=demean(np.array([[float(r[j]) for j in keys] for r in rows]))
    sigma=np.sqrt((x[:N]**2).mean(axis=0))
    keep=sigma>1.e-12
    x=x[:,keep]/sigma[keep]
    # Guard high leverage when a previously rare response generalizes.
    x=demean(np.clip(x,-5,5))
    return scale(x@x[:N].T),int(keep.sum())


def target(out,step):
    values=[]
    for p,i in cases('train'):
        a=[r for r in read(out/'train'/f'{p}-{i}'/'outcomes.tsv') if int(r['step'])==step]
        check([int(r['slot']) for r in a]==list(range(GROUP)),'missing target')
        size=[log2(int(r['volume'])) for r in a]
        span=max(1,max(size)-min(size))
        values.extend(-int(r['recipient'])+0.25*s/span for r,s in zip(a,size,strict=True))
    return demean(np.array(values))


def ridge(k,y,trunc=False):
    a,u=np.linalg.eigh((k[:N]+k[:N].T)/2)
    ok=np.flatnonzero(a>1e-9)
    check(len(ok)>0 and min(a)>-1e-7,'invalid covariance')
    use=ok[-RANK:] if trunc else ok
    v=u[:,use]
    beta=v@((v.T@y)/(a[use]+N*PENALTY))
    return k@beta,len(ok),len(use),a[use].sum()/a[ok].sum()


def orthogonal(k,d):
    """Remove ridge-predictable direct coordinates using training rows.

    If K=Z Z_train^T and P is the cross-menu direct smoother, residual
    features are Z - P Z_train. Never fit a map on held menus.
    """
    proj=np.linalg.solve(d[:N]+N*PENALTY*np.eye(N),d.T).T
    left=k-proj@k[:N]
    return scale(left-left@proj[:N].T)


def fit(root,out,save):
    checkpins(out,out/'prefix.sha256')
    checkpins(out,out/'features.sha256')
    checkpins(out,out/'train.sha256')
    rows=read(out/'features.tsv')
    expect=[(s,p,i,j) for s in ('train','held') for p,i in cases(s) for j in range(GROUP)]
    check([(r['part'],r['panel'],int(r['seed']),int(r['slot'])) for r in rows]==expect,
          'feature order')
    idk,billed,vocab=name_kernel(root,out)
    summary=[]
    widths={'names':vocab}
    kernels={'names':idk}
    for model,prefixes in [('direct','dn'),('relative','pq'),('level','pq'),
                           ('current','pqc'),('anon','pqch')]:
        keys=[j for j in rows[0] if j[1:2]=='_' and j[0] in prefixes and
              (model!='relative' or j[2]=='f')]
        kernels[model],widths[model]=numeric(rows,keys)
    kernels['combined']=scale(idk+kernels['anon'])
    widths['combined']=widths['names']+widths['anon']
    order=[]
    rng=Random('T25-response-null')
    for i in range(0,N+M,GROUP):
        order.extend(rng.sample(range(i,i+GROUP),GROUP))
    d=kernels['direct']
    extra={
         'resNames':idk,'resCurrent':kernels['current'],'resAnon':kernels['anon'],
         'resAll':kernels['combined'],'resFull':kernels['combined'],
         'resShuffle':kernels['combined'][order][:,order[:N]],
    }
    residual={name:orthogonal(k,d) for name,k in extra.items()}
    bills={(r['panel'],int(r['seed'])):r for r in read(out/'discovery.tsv')}
    named={(p,i):v for p,i,v in billed}
    predictions=[]
    for step in (1,2):
        y=target(out,step)
        pred={}
        def add(model,k,y,cut,width):
            yhat,rank,used,frac=ridge(k,y,cut)
            summary.append([step,model,width,rank,used,f'{frac:.8f}'])
            return yhat
        for model,k in kernels.items(): pred[model]=add(model,k,y,False,widths[model])
        for model,k in residual.items():
            baseline=pred['direct']
            pred[model]=baseline+add(model,k,y-baseline[:N],model!='resFull','-')
        for lo in range(N,N+M,GROUP):
            _,p,i,_=expect[lo]
            fee=bills[p,i]
            gen=Random(f'T25-random/{p}/{i}')
            random=gen.sample(range(GROUP),GROUP)
            for model,units in BILLS.items():
                cost=sum(int(fee[name]) for c,name in (('d','direct'),('i','names'),
                         ('p','delta'),('c','children'),('h','history')) if c in units)
                hits=named[p,i] if 'i' in units else 0
                if model=='anchor': scores=[-j for j in range(GROUP)]
                elif model=='random': scores=random
                elif model=='expose':
                    raw=[tuple(int(r[k]) for k in ('best','strict','neutral'))
                         for r in rows[lo:lo+GROUP]]
                    scores=[sorted(raw).index(x) for x in raw]
                else:
                    scores=[round(float(v),10) for v in pred[model][lo:lo+GROUP]]
                check(np.isfinite(scores).all(),'invalid predictions')
                order=sorted(range(GROUP),key=lambda j:-scores[j])
                predictions.append([p,i,step,model,order[0],cost,hits,','.join(map(str,order)),
                                    ','.join(map(str,scores))])
    (save/'code.sha256').write_text(writepins(HERE,SOURCES))
    table(save/'forecast.tsv','panel seed step method slot discovery lookups rank values',predictions)
    table(save/'fit.tsv','step method width rank retained trace_share',summary)


def freeze(root,out):
    check(not (out/'forecast.sha256').exists() and
          not any((out/'held').glob('*/outcomes.tsv')),'forecast already closed')
    fit(root,out,out)
    (out/'forecast.sha256').write_text(writepins(out,[
        'prefix.sha256','features.sha256','train.sha256','code.sha256','forecast.tsv','fit.tsv']))


if __name__=='__main__':
    freeze(*(Path(s).resolve() for s in sys.argv[1:]))
