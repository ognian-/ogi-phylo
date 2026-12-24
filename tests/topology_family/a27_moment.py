"""One shared price on the clade indicators of each physical address."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from a19_repack import check,table,pin,records
from a19_repack_rows import terms,parse_terms
from a23_priority import load
from a24_search import rank
from a27_entropy import Bank,Price,price_at
from a27_queue import PREV

SCALES = (4,5,6,7,8)
TRIAL = 'rank box piece path pivots weights'
FIELD = 'rank box piece path incoming variables inequalities active cost support scale threshold partition upper'
ARMS = ' '.join('eighths'+str(j) for j in SCALES)


def initialize(data):
    global bank
    bank = Bank(data)


def work(task):
    n,k,v,m,trial = task
    p = Price(bank,v[:2])
    if trial is None:
        prices,pivots = p.propose()
    else:
        prices,pivots = parse_terms(trial['weights']),int(trial['pivots'])
        check(pivots>=0,'wrong pivot count')
    receipt = n,*k,pivots,terms(prices)
    cert = p.prove(prices)
    offers = [(*price_at(p.f,cert,z),z) for z in SCALES]
    size,level,z,upper,scale = min(offers,key=lambda o:o[3])
    return receipt,(n,*k,m,len(p.bounds),len(p.rows),len(prices),cert[0],size,
                    scale,level,z,upper,*(r[3] for r in offers))


def tasks(data):
    src = data/PREV
    pin(src/'leaves-19.tsv','2f4738b1686a1079c0ce30cb2620e0453003c78abdb232e2b15e9f8ba92e1bc5')
    pin(src/'origins-19.tsv','316927035dac848d5b0ad3e371975e26803e80d5f983baa795f0ca5dd00ea565')
    s = load(src,19)
    return [(n,k,s[k][0],s[k][-1]) for n,k in enumerate(rank(s),1)]


def run(root,data,fit,workers):
    jobs = tasks(data)
    if fit:
        prices = [None]*len(jobs)
    else:
        prices = list(records(root/'trial.tsv',TRIAL.split()))
        for (i,k,_,_),r in zip(jobs,prices,strict=True):
            check([str(i),*map(str,k)]==[r[x] for x in ('rank','box','piece','path')],'wrong address')
    with ProcessPoolExecutor(max_workers=workers,initializer=initialize,initargs=(data,)) as pool:
        results = pool.map(work,[(*t,r) for t,r in zip(jobs,prices,strict=True)],chunksize=4)
        prices,rows = [],[]
        for receipt,row in results:
            prices.append(receipt)
            rows.append(row)
            if len(rows)%128==0:
                print(len(rows),sum(int(r[13]<r[4]) for r in rows),sum(r[4] for r in rows)/
                      max(1,sum(min(r[4],r[13]) for r in rows)),flush=True)
                if fit:
                    table(root/'trial.tsv',TRIAL,prices)
                    table(root/'events.tsv',FIELD+' '+ARMS,rows)
    if fit:
        table(root/'trial.tsv',TRIAL,prices)
        table(root/'events.tsv',FIELD+' '+ARMS,rows)
    else:
        check([dict(zip((FIELD+' '+ARMS).split(),map(str,r),strict=True)) for r in rows]==
              list(records(root/'events.tsv',(FIELD+' '+ARMS).split())),'changed events')
    print('verified',len(rows),'strict zeros',sum(not r[13] for r in rows),'solves',len(prices))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--fit',action='store_true')
    p.add_argument('--workers',type=int,default=1)
    args=p.parse_args()
    run(args.root,args.data,args.fit,args.workers)
