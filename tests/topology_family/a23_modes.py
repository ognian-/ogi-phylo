"""Seal d10 residual triple decisions from two parent point views."""
from collections import Counter
import json
from pathlib import Path
import sys

import numpy as np
from a19_repack import check, pin, records, table
from a19_repack_rows import parse_terms
from a20_separate import UNIT
from a21_inputs import parents
from a21_modes import BUDGET, FORMAT, NULLS, digest
from a22_modes import METERS, append, location
from a23_inputs import INPUTS, predecessor

METHODS = ('direct','matched','primal','modes','shuffle',
           'residual-direct','residual-modes','residual-shuffle')
NULL_NAMES = ('residual-shuffle', *(f'null{j}' for j in range(1,NULLS)))
EXTRA = ('unprojected','no-history','no-prefix',*NULL_NAMES[1:])
CATALOG = 'larch3-A19-B19.eMcgLgLA/repacking/catalog.tsv'
PAIR_HASH = 'e9af10950b102177f2cc4e1ab7d046eb9e313a1ae817681098b4ded9d366e9c1'
WIDTH = 16


def catalog(data):
    path = data/CATALOG
    pin(path,'b39befec1a22a6eb51c576289c6a7bf9b13544fe94794331bb8f6dd86ed3203d')
    return {int(r['row']):parse_terms(r['body']) for r in records(path)}


def events(view):
    return {tuple(row[1:4]):row for row in view.get('detail',[])}


def load_matrix(keys,rows):
    values = []
    sites = set()
    for ids in keys:
        v = Counter()
        for i in ids:
            v.update({-i:1} if i<0 else rows[i])
        values.append(v)
        sites.update(v)
    index = {x:i for i,x in enumerate(sorted(sites))}
    x = np.zeros((len(values),len(sites)))
    for i, row in enumerate(values):
        for j,c in row.items():
            x[i,index[j]] = c
    return x / np.linalg.norm(x,axis=1)[:,None]


def spectral(x,w):
    # Active directions in the metric of site load after conditioning
    # on the initial proof. Each row is a triple, not a single event.
    gram = x.T @ (w[:,None]*x)
    s,u = np.linalg.eigh(gram)
    s,u = s[::-1],u[:,::-1]
    k = min(4,int((s>1.e-8).sum()))
    while k and k<len(s) and abs(s[k]-s[k-1])<1.e-8:
        k+=1
    return ((x@u[:,:k])**2).sum(1),k


def correction(features,signal):
    x = np.column_stack(features)
    x = (x-x.mean(0)) / np.maximum(x.std(0),1e-8)
    y = signal-signal.mean()
    err = y-x@np.linalg.lstsq(x,y,rcond=1e-9)[0]
    return np.round(np.clip(err/max(.05,err.std()),-2,2),8)


def pick(a,b,rows):
    proposed = {name:[] for name in (*METHODS,*EXTRA)}
    if b['witness']=='-':
        return proposed,[],[0]*8
    for m in METHODS[:5]:
        src,mode = (b,'direct') if m=='matched' else (a,m)
        proposed[m] = list(map(tuple,src['order'][mode]))
    head = proposed['matched'][:WIDTH]
    old,new = events(a),events(b)
    rest = sorted((old.keys()|new.keys())-set(head))
    if not rest:
        for m in (*METHODS[5:],*EXTRA):
            proposed[m] = head
        return proposed,[],[len(old),len(new),len(head),0,0,0,0,0]
    keys = head+rest
    all_vectors = load_matrix(keys,rows)
    first, x = all_vectors[:len(head)], all_vectors[len(head):]
    gram = first@first.T
    z = x-(x@first.T)@np.linalg.pinv(gram,rcond=1.e-10)@first if head else x.copy()
    exposure = (x@first.T).max(1) if head else np.zeros(len(x))
    unexplained = (z*z).sum(1)
    def deficit(view):
        return np.array([1-sum(view['gaps'][str(i)] for i in ids)/UNIT for ids in rest])
    d0,d1 = deficit(a),deficit(b)
    p,q = np.maximum(0,d0),np.maximum(0,d1)
    credit = np.array([float((new.get(ids) or old[ids])[6]) for ids in rest])
    support = np.array([float((new.get(ids) or old[ids])[7]) for ids in rest])
    base = (.20*p+.65*q+.15*np.maximum(0,q-p))*credit*(.5+.5*support)
    w = (.1+p+q+abs(p-q))*credit
    y,k = spectral(z,w)
    raw,j = spectral(x,w)
    direct = [p,q,q-p,abs(q-p),credit,support,exposure,base]
    adjust = correction([*direct,unexplained],y)
    unprojected = correction(direct,raw)
    # Dynamic common direct marginal. The spectral score alters the
    # preference only, never the active membership or exact certificate.
    def greedy(score, initial):
        similarity = initial.copy()
        remaining = np.ones(len(rest),dtype=bool)
        selected = list(head)
        while len(selected)<BUDGET and remaining.any():
            utility = np.round(score*(1-.80*similarity),10)
            i = int(np.argmax(np.where(remaining,utility,-np.inf)))
            selected.append(rest[i])
            remaining[i] = False
            similarity = np.maximum(similarity,x @ x[i])
        return selected
    proposed['residual-direct'] = greedy(base,exposure)
    proposed['residual-modes'] = greedy(base*(1+.25*adjust),exposure)
    proposed['no-history'] = greedy(q*credit*(.5+.5*support),exposure)
    proposed['no-prefix'] = greedy(base,np.zeros(len(base)))
    proposed['unprojected'] = greedy(base*(1+.25*unprojected),exposure)
    order = np.argsort(-base*(1-.80*exposure),kind='stable')
    for r,m in enumerate(NULL_NAMES):
        rng = np.random.default_rng(20261223+97*r+a['parent'])
        perm = np.arange(len(order))
        for band in np.array_split(order,max(1,len(order)//64)):
            perm[band] = rng.permutation(band)
        proposed[m] = greedy(base*(1+.25*adjust[perm]),exposure)
    details = [(a['parent'],*ids,*(f'{v[i]:.10g}' for v in
                (d0,d1,credit,support,exposure,unexplained,y,base,adjust))) for i,ids in enumerate(rest)]
    return proposed,details,[len(old),len(new),len(head),len(rest),x.shape[1],(int(np.linalg.matrix_rank(gram)) if head else 0),k,j]


def seal(data,run,out):
    old = predecessor(data)
    paths = [run/'proof/parents.tsv', run/'forecast/parent-pairs-prices.tsv']
    pin(paths[0],INPUTS)
    pin(paths[1],PAIR_HASH)
    addresses = parents(old)
    labels = [list(records(path)) for path in paths]
    views = [list(map(json.loads,(out/(name+'.jsonl')).read_text().splitlines())) for name in ('base','matched')]
    check(all(len(x)==len(addresses)==96 for x in labels+views),'incomplete parent views')
    check(not (out/'lock.tsv').exists() and not (out/'seal.sha256').exists(),'existing seal')
    body = catalog(data)
    lock,extra,work,features,bills = [],[],[],[],[]
    for p,key in enumerate(addresses,1):
        a,b = (v[p-1] for v in views)
        for name,v,source in zip(('base','matched'),(a,b),labels,strict=True):
            r = source[p-1]
            check(location(r)==key==tuple(v['key']) and v['witness']==r['witness'] and v['parent']==p,'address')
            bills.append([p,name,int(v['witness']=='-'),*(v.get('work',{}).get(x,0) for x in METERS.split())])
        proposal,lines,bill = pick(a,b,body)
        for m,ids in proposal.items():
            append(lock if m in METHODS else extra,(p,*key),m,ids)
        work.append([p,*key,*bill])
        features.extend(lines)
        if p%8==0:
            print('locked',p,flush=True)
    table(out/'work.tsv','parent box piece path base matched first remainder sites rank retained raw_rank',work)
    table(out/'acquisition.tsv','parent view strict '+METERS,bills)
    table(out/'features.tsv','parent i j k original_deficit matched_deficit capacity support exposure orthogonal spectral direct residual',features)
    table(out/'extra.tsv',FORMAT,extra)
    table(out/'lock.tsv',FORMAT,lock)
    files = [(out/f,f) for f in ('base.jsonl','matched.jsonl','work.tsv','acquisition.tsv','features.tsv','lock.tsv','extra.tsv')]
    files.extend((run/f,f) for f in ('proof/parents.tsv','proof/parent-strict.tsv','forecast/parent-pairs-prices.tsv'))
    files.extend([(data/'larch3-A22-B22.UlN4aieW/proof/leaves-13.tsv','A22/leaves-13.tsv'),
                  (data/CATALOG,'A19/catalog.tsv')])
    for name in ('a23_modes.py','a23_modes_views.py','a23_modes_protocol.txt','a21_modes.py','a22_modes.py','a23_inputs.py'):
        files.append((Path(__file__).with_name(name),'code/'+name))
    with (out/'seal.sha256').open('x') as stream:
        for path,tag in files:
            print(digest(path),' '+tag,file=stream)
    print('lock',digest(out/'lock.tsv'))
    print('seal',digest(out/'seal.sha256'))


if __name__ == '__main__':
    seal(*map(Path,sys.argv[1:]))
