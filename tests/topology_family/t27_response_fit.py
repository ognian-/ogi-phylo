"""Frozen ridge and spectral residual forecasts with exact source supply."""
from pathlib import Path
from random import Random
import sys
import numpy as np

from a15_founder import check,table
from a15_founder_native import digest
from t25_response_acquire import Physical,writepins,checkpins
from t27_response_frame import HERE,OLD,PRIMARY,EXTRA,load,save,opening,t26_live

NAMES=('direct','source','tilt','stable','ridge','temporal','spectral',
       'delta','delta_temporal','delta_spectral','delta_shuffle','delta_tilt')
FITS=('ridge','temporal','spectral','shuffle','tilt')
RANK=8
PENALTY=.1


def share(v):
    return v[2]/v[1]


def utility(v,base):
    return base[0]-v[0]+share(v)


def changed(a,b):
    return int(a[2]*b[1]!=a[1]*b[2])


def solve(x,n,y):
    p=x[:n].T@x[:n]+n*PENALTY*np.eye(x.shape[1])
    return x@np.linalg.solve(p,x[:n].T@y)


def scale(data,n):
    x=np.array(data,dtype=float)
    s=x[:n].std(0)
    keep=s>1e-10
    x=np.clip(((x-x[:n].mean(0))[:,keep])/s[keep],-5,5)
    return x/max(1,x.shape[1])**.5


def fit(train,frames,h):
    tr=[(j,g,p,v,out[h]['bg']) for j,(g,out) in enumerate(train)
        for p,v in zip(g['items'],out[h]['values'],strict=True)]
    te=[(j+len(train),g,p,None,None) for j,g in enumerate(frames) for p in g['items']]
    rows=tr+te
    n=len(tr)
    d=scale([p['d'] for j,g,p,v,q in rows],n)
    t=scale([p['t'] for j,g,p,v,q in rows],n)
    u=scale([p['t']+p['tilt']+[a-share(p['source']) for a in p['tilt']]
             for j,g,p,v,q in rows],n)
    shuffled=t.copy()
    rng=Random('t27-response')
    for key in sorted({r[0] for r in rows}):
        js=[k for k,r in enumerate(rows) if r[0]==key]
        shuffled[js]=t[rng.sample(js,len(js))]
    # Targets are full utility, displacement from known source and any
    # change of the exact extra-winner proportion.
    y=np.array([[utility(v,q),utility(v,q)-utility(p['source'],g['source']),
                 changed(p['source'],v)] for j,g,p,v,q in tr])
    m=y.mean(0)
    main=m+solve(d,n,y-m)
    error=y-main[:n]
    meta=[]
    def extra(x):
        r=x-solve(d,n,x[:n])
        _,s,v=np.linalg.svd(r[:n],full_matrices=False)
        k=min(RANK,int((s>1.e-8).sum()))
        meta.extend([x.shape[1],k,round(sum(s[:k]**2)/max(1e-12,sum(s**2)),9)])
        return main+solve(r,n,error),main+solve(r@v[:k].T,n,error)
    full,trunc=extra(t)
    _,null=extra(shuffled)
    _,tilt=extra(u)
    out=np.stack([main,full,trunc,null,tilt],axis=1)[n:]
    check(np.isfinite(out).all(),'bad fit')
    forecasts=[]
    for (_,g,p,v,q),a in zip(te,out,strict=True):
        direct=utility(p['direct'],g['direct'])
        present=utility(p['source'],g['source'])
        b=present-share(p['source'])
        scores=[direct,present,*[b+z for z in p['tilt']],*a[:3,0],*(present+a[:,1])]
        risks=[min(1,max(0,z)) for z in a[:,2]]
        forecasts.append([*[f'{z:.12f}' for z in scores],*[f'{z:.12f}' for z in risks]])
    return forecasts,[h+1,n,len(te),int(y[:,2].sum()),d.shape[1],*meta]


def freeze(root,folder,training,dest,start):
    t26_live.START=start
    dest.mkdir(exist_ok=True,parents=True)
    check(not (dest/'forecast.sha256').exists(),'closed forecast')
    check((folder/'opening.sha256').read_text()==t26_live.seal(folder),'unsealed opening')
    checkpins(HERE,training/'frame.sha256')
    checkpins(root/OLD,training/'training.sha256')
    (dest/'input.sha256').write_text(writepins(folder,['opening.sha256']))
    (dest/'code.sha256').write_text(writepins(HERE,['t27_response_fit.py','t27_response_protocol.txt']))
    (dest/'model.sha256').write_text(writepins(training,['frame.sha256','train.json','training.sha256']))
    e=Physical(root,'d10')
    frames=[opening(e,folder,g) for g in range(10)]
    save(dest/'prefix.json',frames)
    train=load(training/'train.json')
    keys=[(g['g'],j) for g in frames for j,p in enumerate(g['items'])]
    scores=[]
    metadata=[]
    for h in range(2):
        pred,m=fit(train,frames,h)
        metadata.append(m)
        for key,r in zip(keys,pred,strict=True):
            scores.append([*key,h+1,*r])
    table(dest/'fit.tsv','h train test changed direct temporal rank energy permuted perm_rank '
                          'perm_energy tilted tilt_rank tilt_energy',metadata)
    table(dest/'forecast.tsv','group packet h '+' '.join(NAMES)+' '+
          ' '.join('risk_'+x for x in FITS),scores)
    files=['input.sha256','code.sha256','model.sha256','prefix.json','fit.tsv','forecast.tsv']
    (dest/'forecast.sha256').write_text(writepins(dest,files))
    print('T27 forecast',start,len(keys),digest(dest/'forecast.sha256'),flush=True)


if __name__=='__main__':
    root,archive=(Path(x).resolve() for x in sys.argv[1:3])
    freeze(root,archive.parent/'temporal',archive,archive,PRIMARY)
