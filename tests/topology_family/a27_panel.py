"""Exploratory conditional site pricing on the new upper-count frontier."""
from argparse import ArgumentParser
from decimal import Decimal
from pathlib import Path
from tempfile import TemporaryDirectory
from a19_repack import check,table,records
from a19_repack_rows import terms,parse_terms
from a27_entropy import price_at
from a27_events import coupling
from a27_assemble import exposures,blocks
from a27_moment import SCALES,TRIAL
from a27_modes_base import current
from a27_tail import limit,TooLarge
from a27_soft import Layers,strengthen

PANEL = 96
HEADER = 'position rank box piece path raised triggers pivots active before exponential threshold max_degree tail best'


def run(root,data,fit):
    with TemporaryDirectory() as tmp:
        s = current(Path(tmp),data)
        for name in ('history.tsv','cohort.tsv'):
            check((root/'residual'/name).read_bytes()==(Path(tmp)/name).read_bytes(),'changed history')
    old = {k:s.panel[k][-1] for k in s.keys}
    values = blocks(root,old,exposures(root,old)[-1])
    panel = sorted(range(1,len(s.keys)+1),key=lambda j:-values[s.keys[j-1]])[:PANEL]
    prices = iter(()) if fit else iter(records(root/'soft-prices.tsv',TRIAL.split()))
    model = Layers(297,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    receipts,out = [],[]
    for z,n in enumerate(panel,1):
        s.setup(n)
        k = s.k
        p,_ = coupling(s)
        a,b = strengthen(p,model,s.b,s.panel[k][0][0])
        if fit:
            y,piv = p.propose()
        else:
            row = next(prices)
            check(tuple(row[f] for f in TRIAL.split()[:4])==tuple(map(str,(n,*k))),'wrong soft address')
            y,piv = parse_terms(row['weights']),int(row['pivots'])
        cert = p.prove(y)
        exp = min(price_at(p.f,cert,r)[-1] for r in SCALES)
        try:
            t,d,tail = limit(p.f,cert,16)
        except TooLarge:
            t=d=tail='-'
        best = min(values[k],exp,exp if tail=='-' else tail)
        receipts.append((n,*k,piv,terms(y)))
        out.append((z,n,*k,a,b,piv,len(y),values[k],exp,t,d,tail,best))
        if z%8==0 or z<=6:
            print(z,'rank',n,'raised',a,b,'improvement',format(Decimal(values[k])/max(1,best),'.4e'),
                  'closed',sum(not r[-1] for r in out),flush=True)
    check(next(prices,None) is None,'unapplied licence')
    for name,h,src in (('soft-prices',TRIAL,receipts),('d10-soft',HEADER,out)):
        path = root/(name+'.tsv')
        if fit:
            table(path,h,src)
        else:
            check([dict(zip(h.split(),map(str,r),strict=True)) for r in src]==
                  list(records(path,h.split())),'soft panel mismatch')
    print('weighted soft trials',len(receipts),'ratio',Decimal(sum(x[9] for x in out))/max(1,sum(x[-1] for x in out)))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--fit',action='store_true')
    a = p.parse_args()
    run(a.root,a.data,a.fit)
