"""Adjudicate sealed A24 quartet orders and measure exact block work."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import time
import zlib

import numpy as np
from a19_repack import check, pin, records, table
from a21_modes import digest
from a24_modes import BASE, METHODS, BUDGETS, identify, read


def checkseal(root):
    for line in (root/'seal.sha256').read_text().splitlines():
        sha,name = line.split()
        target=Path(__file__).parent/Path(name).name if name.startswith('code/') else root/name
        pin(target,sha)
    check(len(list(records(root/'work.tsv')))==80,'incomplete acquisition')


def run(args):
    root, binary, r, work, locked = args
    n=int(r['case'])
    addr=[r[k] for k in BASE.split()]
    check(addr==[work[k] for k in BASE.split()],'wrong case')
    path=root/'inputs'/f'{n}.z'
    order=root/'forecasts'/f'{n}.z'
    pin(path,r['digest'])
    pin(order,work['digest'])
    data=zlib.decompress(path.read_bytes())
    raw=read(zlib.decompress(order.read_bytes()))
    start=time.monotonic()
    proc=subprocess.run([binary],input=data,stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True)
    time1=time.monotonic()
    exact=np.fromstring(proc.stdout,dtype=np.int64,sep=' ').reshape(-1,3)
    check(len(exact)==len(raw) and np.array_equal(exact[:,0],np.arange(len(exact))), 'wrong order')
    hits=exact[:,2]
    star=raw[:,5]==0
    check((hits[star]==1).all(), 'star missed')
    controls=[]
    for group,mask in (('all',~star),('larger',raw[:,5]>2)):
        arms = locked[group]
        check(tuple(arms)==METHODS,'method mismatch')
        positive=int(hits[mask].sum())
        support=int(mask.sum())
        for method,seq in arms.items():
            idx=np.fromstring(seq,dtype=np.int64,sep=',') if seq!='-' else np.array([],dtype=np.int64)
            check(len(idx)==len(set(idx))==min(support,max(BUDGETS)) and mask[idx].all(),'wrong budget')
            for size in BUDGETS:
                chosen=idx[:size]
                valid=chosen[hits[chosen]==1]
                controls.append((*addr,group,method,size,len(chosen),support,positive,len(valid),
                                 int(raw[valid,4].sum()),int(exact[chosen,1].sum())))
    strong=subprocess.run([binary,'strong'],input=data,stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True)
    time2=time.monotonic()
    rods=[]
    for i in np.flatnonzero(hits):
        rods.append((1,*identify(raw[i])))
    extra=[tuple(map(int,line.split())) for line in strong.stdout.splitlines()]
    status=[*addr,len(rods),int(hits[star].sum()),*(sum(q[0]==v and len(q)==k+1 for q in extra)
            for k,v in ((3,2),(4,2),(4,3))),*map(int,proc.stderr.split()),*map(int,strong.stderr.split())]
    check(len(set(rods+extra))==len(rods)+len(extra),'duplicate obstruction')
    charges=root/'charges'/f'{n}.tsv'
    charges.write_text(''.join('\t'.join(map(str,row))+'\n' for row in sorted(rods+extra)))
    return controls,(*status,digest(charges)),(n,time1-start,time2-time1)


def grade(root,binary,workers):
    checkseal(root)
    locked=defaultdict(lambda:defaultdict(dict))
    for r in records(root/'lock.tsv'):
        locked[int(r['case'])][r['pool']][r['method']]=r['positions']
    tasks=[(root,binary,r,w,locked[int(r['case'])]) for r,w in
           zip(records(root/'inputs.tsv'),records(root/'work.tsv'),strict=True)]
    (root/'charges').mkdir(exist_ok=True)
    checks,work,times=[],[],[]
    with ThreadPoolExecutor(max_workers=workers) as pool:
        for i,(scores,bill,timing) in enumerate(pool.map(run,tasks),1):
            checks.extend(scores)
            work.append(bill)
            times.append(timing)
            if i%4==0:
                print(i,'cases, charges',*[sum(r[j] for r in work) for j in (6,8,9,10)],flush=True)
    table(root/'effects.tsv',BASE+' pool method budget offered candidates positives hits deficit steps',checks)
    table(root/'exact.tsv',BASE+' quads star three2 four2 four3 tests steps strong_tests strong_steps extensions digest',work)
    table(root/'exact-times.tsv','case join controls_strong',times)
    print('exact',digest(root/'exact.tsv'))


if __name__ == '__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('binary',type=Path)
    p.add_argument('--workers',type=int,default=1)
    grade(**vars(p.parse_args()))
