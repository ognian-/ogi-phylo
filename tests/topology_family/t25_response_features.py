"""Prefix-only edit responses on tied donor candidates, with acquisition charges.

An anonymous row may test equality within its own menu or across its history.
It never uses a physical production identifier as a numeric covariate.
"""
from collections import Counter
from pathlib import Path
import sys

from a15_founder import check, nni, table
from t19_replan import merged
from t24_predict import contexts, triples
from t25_response_acquire import Physical, cases, checkpins, load, writepins


def bins(d):
    return min(3,max(-2,d))


def identity(t):
    return {(c,x|s,p) for (x,s),c,p in nni(t)}


def response(e,t,menu,bill,detail=False):
    """Fitch price and response at the parent, including the observed UA."""
    _,outside=contexts(e,t,bill)
    score=e.score(t)
    bill['joins']+=1
    result={}
    for p,c,s in triples(t):
        f,w=outside(p.mask)
        for x,y in ((c.left,c.right),(c.right,c.left)):
            m=x.mask|s.mask
            local=(m,tuple(sorted((x.mask,s.mask))))
            upper=(p.mask,tuple(sorted((m,y.mask))))
            if local in menu and upper in menu:
                continue
            a,d=e.fitch.join(x.profile,s.profile)
            b,h=e.fitch.join(y.profile,f)
            _,z=e.fitch.join(a,b)
            gain=score-(w+x.cost+y.cost+s.cost+d+h+z)
            bill['joins']+=3
            diff=0
            if detail:
                q,_=e.fitch.join(a,y.profile)
                bill['delta']+=1
                diff=len(e.active)-e.fitch.empty(q^p.profile).bit_count()
            key=(c.mask,m,p.mask)
            check(key not in result,'duplicate operation')
            result[key]=(gain,diff,(x.mask,s.mask))
    bill['op']+=2*(e.n-2)
    return result


def direct(rows):
    vals=[r[0] for r in rows.values()]
    return {'size':len(vals),'best':max(vals,default=-1),'zero':vals.count(0),
            'strict':sum(i>0 for i in vals),'total':sum(max(0,i) for i in vals)}


def profile(rows):
    """Whole relative price spectrum, absolute mass and changed site counts."""
    hist=Counter((bins(v),min(2,d)) for v,d,_ in rows.values())
    out={f'f{b}_{d}':hist[b,d]/max(len(rows),1) for b in range(-2,4) for d in range(3)}
    out.update(direct(rows))
    out['diff']=sum(d for v,d,_ in rows.values())
    out['neutralDelta']=sum(d for v,d,_ in rows.values() if v==0)
    return out


def shrink(rows,base):
    return {k:r for k,r in rows.items() if k not in base}


def moment(rows):
    strict=[r[0] for r in rows.values() if r[0]>0]
    return (len(strict),sum(strict),max(strict,default=0),sum(v==0 for v,d,a in rows.values()))


def child_response(e,t,rows,menu,bill):
    """Anonymous multiset of summaries after every strictly improving NNI."""
    sequences=[]
    for gain,diff,act in rows.values():
        if gain<=0: continue
        start=e.work.copy()
        u=e.move(t,act)
        check(u and e.score(u)==e.score(t)-gain,'inconsistent NNI price')
        w=e.work-start
        bill['paths']+=w['join']+w['reference']
        children=response(e,u,menu,bill)
        novel=shrink(children,rows)
        a,b,c,d=moment(children)
        p,q,r,s=moment(novel)
        sequences.append((gain+c,gain+r,a,b,c,d,p,q,r,s,diff,gain*p,gain*s))
    fields={}
    for j in range(13):
        vals=[x[j] for x in sequences]
        fields[f'max{j}']=max(vals,default=0)
        fields[f'sum{j}']=sum(vals)
    return fields


def temporal(rows,prior):
    """Detect new, lost and stable operations relative to the preceding tree."""
    out={}
    for j,part in enumerate((shrink(rows,prior),shrink(prior,rows),
                             {k:r for k,r in rows.items() if k in prior and prior[k][0]!=r[0]})):
        for k,v in direct(part).items(): out[f't{j}_{k}']=v
    for event,test in enumerate((lambda x:x<0, lambda x:x==0, lambda x:x>0)):
        for event2,test2 in enumerate((lambda x:x<0, lambda x:x==0, lambda x:x>0)):
            out[f'r{event}_{event2}']=sum(test(r[0]) and test2(prior[k][0])
                                           for k,r in rows.items() if k in prior)
    return out


def menu_features(e,prior,peers):
    menu=merged(peers)
    now=Counter()
    second=Counter()
    history=Counter()
    prev=response(e,prior,menu,history)
    scans=[response(e,t,menu,now,True) for t in peers]
    data=[]
    for t,r in zip(peers,scans,strict=True):
        new=shrink(r,scans[0])
        a=direct(new)
        raw=(a['best'],a['strict'],a['zero'])
        blocks={'d':direct(r),'n':a,'p':profile(r),'q':profile(new),
                'c':child_response(e,t,r,menu,second),'h':temporal(r,prev)}
        row={f'{name}_{k}':v for name,b in blocks.items() for k,v in b.items()}
        data.append((raw,row))
    # Charge all six, with separate intermediate counters kept for repricing.
    n=len(peers)
    seq=len(e.active)
    words=(e.n+63)//64
    def slots(b):
        return ((b['joins']+b['paths'])*seq+(b['scans']+b['op'])*words)
    names=n*(2*e.n-1+2*(e.n-2))*words
    bill=[names,slots(now),now['delta']*seq,slots(second),slots(history),
          now['joins'],now['delta'],second['joins']+second['paths'],history['joins']]
    return data,bill


def features(root,out):
    checkpins(out,out/'prefix.sha256')
    rows=[]
    bills=[]
    e={}
    for part in ('train','held'):
        for p,i in cases(part):
            if p not in e: e[p]=Physical(root,p)
            past,peers=load(e[p],out/part/f'{p}-{i}')
            data,bill=menu_features(e[p],past[-1],peers)
            bills.append([part,p,i,*bill])
            for j,(raw,row) in enumerate(data):
                keys=tuple(sorted(row))
                rows.append([part,p,i,j,*raw,*[row[k] for k in keys]])
        print('priced prefixes',part,len(rows),flush=True)
    table(out/'features.tsv','part panel seed slot best strict neutral '+' '.join(keys),rows)
    table(out/'discovery.tsv','part panel seed names direct delta children history '
                               'parent_joins delta_joins child_joins prior_joins',bills)
    (out/'features.sha256').write_text(writepins(out,['features.tsv','discovery.tsv']))


if __name__=='__main__':
    features(*(Path(s).resolve() for s in sys.argv[1:]))
