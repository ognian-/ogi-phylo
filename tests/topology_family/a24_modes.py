"""One-way A24 held quartet forecasts. No complete four-way tests here."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import time
import zlib

import numpy as np
from a19_repack import check, pin, records, table
from a21_modes import digest

INPUTS='1858822f14f76ace4d64aafb82259cf183bfdd5599fbb0b9e7a16dfbfa06fc22'
PLAN='31fab04c47a9b388e2603eedb9c218c50cd2af8b7863be4e9f4c79a97b30912e'
NULLS=tuple('shuffle'+str(j) for j in range(15))
METHODS=('deficit','density','marginal','spectral',*NULLS)
BUDGETS=(8,32,256,1024)
BASE='case cohort parent box piece path'
COST='events options remain edges prefixes possible cover obvious star unresolved probes products contractions'


def read(raw):
    return np.fromstring(raw,dtype=np.int64,sep=' ').reshape(-1,9)


def identify(q):
    return tuple(map(int,q[:4]))


def order(a,n):
    # Stable lexicographic identity, higher deficit, then ascending risk of a join.
    base = tuple(a[:,j] for j in (3,2,1,0))+(-a[:,4],)
    identity = np.lexsort(base)
    limit = max(BUDGETS)
    def score(v):
        # The cutoff is the kth order statistic, including all ties.
        # Stable sorting the survivors in base order retains exact tie
        # semantics without repeating four lexical sorts per null draw.
        rows = identity
        if len(v)>limit:
            cut = np.partition(v,limit-1)[limit-1]
            rows = identity[v[identity]<=cut]
        return rows[np.argsort(v[rows],kind='stable')[:limit]]
    by = identity[np.argsort(a[identity,7],kind='stable')]
    ranks = {'deficit':identity[:limit],'density':score(a[:,6]),
             'marginal':by[:limit],'spectral':score(a[:,8])}
    ratio = (a[by,8]+.5)/(a[by,7]+.5)
    bands = len(by)//128*128
    for j,m in enumerate(NULLS):
        rng = np.random.default_rng(20261224+97*n+j)
        perm = np.empty_like(ratio)
        if bands:
            perm[:bands] = rng.permuted(ratio[:bands].reshape(-1,128),axis=1).ravel()
        perm[bands:] = rng.permutation(ratio[bands:])
        values = np.empty_like(perm)
        values[by] = np.rint(perm*(a[by,7]+.5))
        ranks[m] = score(values)
    return ranks


def acquisition(item):
    path,r,binary = item
    n = int(r['case'])
    start = time.monotonic()
    p = path/'inputs'/f'{n}.z'
    pin(p,r['digest'])
    raw = zlib.decompress(p.read_bytes())
    proc = subprocess.run([binary],input=raw,stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True)
    split = time.monotonic()
    work = list(map(int,proc.stderr.split()))
    z = path/'forecasts'/f'{n}.z'
    z.write_bytes(zlib.compress(proc.stdout,1))
    a = read(proc.stdout)
    check(len(a)==work[8]+work[9] and len(work)==len(COST.split()),'acquisition size')
    key = [r[k] for k in BASE.split()]
    locked = []
    for group,mask in (('all',a[:,5]>0),('larger',a[:,5]>2)):
        indices = np.flatnonzero(mask)
        ranks = order(a[mask],n)
        for m,v in ranks.items():
            selected = indices[v[:max(BUDGETS)]]
            locked.append((*key,group,m,','.join(map(str,selected)) or '-'))
    return (*key,*work,digest(z)),locked,(n,split-start,time.monotonic()-split)


def seal(path,binary,workers):
    check(not (path/'seal.sha256').exists(),'existing forecast seal')
    pin(path/'inputs.tsv',INPUTS)
    pin(Path(__file__).with_name('a24_modes_protocol.txt'),PLAN)
    (path/'forecasts').mkdir(exist_ok=True)
    t = [(path,r,binary) for r in records(path/'inputs.tsv')]
    check(len(t)==80 and 1<=workers<=2,'expected panel')
    work,orders,times = [],[],[]
    with ThreadPoolExecutor(max_workers=workers) as pool:
        for i,(bill,menus,cost) in enumerate(pool.map(acquisition,t),1):
            work.append(bill)
            orders.extend(menus)
            times.append(cost)
            if i%4==0:
                print(i,'cases',round(sum(sum(x[1:]) for x in times),2),'worker seconds',flush=True)
    table(path/'work.tsv',BASE+' '+COST+' digest',work)
    table(path/'lock.tsv',BASE+' pool method positions',orders)
    table(path/'timing.tsv','case generation ranking',times)
    files=['work.tsv','lock.tsv','inputs.tsv']
    with (path/'seal.sha256').open('x') as stream:
        for name in files:
            print(digest(path/name),' '+name,file=stream)
        for suffix in ('.py','_inputs.py','_protocol.txt','.hpp','_predict.cpp'):
            name='a24_modes'+suffix
            print(digest(Path(__file__).with_name(name)),' code/'+name,file=stream)
    print('lock',digest(path/'lock.tsv'))
    print('seal',digest(path/'seal.sha256'))


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('path',type=Path)
    p.add_argument('binary',type=Path)
    p.add_argument('--workers',type=int,default=1)
    seal(**vars(p.parse_args()))
