"""Reprice projected blocks with shared, named display variables on wave 19."""
from a27_entropy import Price


def coupling(s):
    k = s.k
    p = Price(s.b,s.panel[k][0][:2])
    ix = {i:j for j,i in enumerate(s.b.copies)}
    for j in sorted(s.active):
        s.license(len(s.b.rows)+j)
        body,rhs = s.cuts[j]
        p.rows.append((tuple((ix[i],a) for i,a in body),rhs))
    # If a projected block is tight, choose a single surviving option.
    # Measure which clades it requires or crosses in the same topology.
    # Compress only the option projections used by this particular LP.
    mask = sum(s.b.bit[x] for x in p.bits)
    events = 0
    for j,group in sorted(s.atlas.groups.items()):
        if j in s.c.raised:
            continue
        a,b = s.atlas.event(j)
        if sum(s.c.paid.get(i,0)*v for i,v in a)>b:
            continue
        signatures = set()
        for o in group:
            if not o&s.c.drop:
                signatures.add((mask&o,mask&s.atlas.kills(o)))
        if not signatures or (0,0) in signatures or len(signatures)>16:
            continue
        events += 1
        cols = []
        for pos,neg in sorted(signatures):
            cols.append((pos,neg,len(p.bounds)))
            p.bounds.append((0,1))
            p.objective.append(0)
        p.rows.append((tuple((ix[i],v) for i,v in a)+tuple((t,1) for _,_,t in cols),b+1))
        p.rows.append((tuple((t,-1) for _,_,t in cols),-1))
        for x,i in p.bits.items():
            active = s.b.bit[x]
            yes = tuple((t,-1) for pos,neg,t in cols if pos&active)
            no = tuple((t,-1) for pos,neg,t in cols if neg&active)
            if yes:
                p.rows.append((((i,1),*yes),0))
            if no:
                p.rows.append((((i,-1),*no),-1))
    return p,events


def run(root,data,fit):
    from tempfile import TemporaryDirectory
    from pathlib import Path
    from decimal import Decimal
    from a19_repack import check,table,records
    from a19_repack_rows import terms,parse_terms
    from a27_entropy import price_at
    from a27_assemble import exposures
    from a27_moment import SCALES,TRIAL
    from a27_modes_base import current
    from a27_tail import limit,TooLarge
    with TemporaryDirectory() as tmp:
        s = current(Path(tmp),data)
        for name in ('history.tsv','cohort.tsv'):
            check((root/'residual'/name).read_bytes()==(Path(tmp)/name).read_bytes(),'changed history')
    old = {k:s.panel[k][-1] for k in s.keys}
    values = exposures(root,old)[-1]
    bank = sorted(range(1,len(s.keys)+1),key=lambda j:-values[s.keys[j-1]])[:96]
    prices = iter(()) if fit else iter(records(root/'block-prices.tsv',TRIAL.split()))
    receipts,out = [],[]
    for z,n in enumerate(bank,1):
        s.setup(n)
        k = s.k
        p,count = coupling(s)
        if fit:
            y,piv = p.propose()
        else:
            row = next(prices)
            check(tuple(row[f] for f in TRIAL.split()[:4])==tuple(map(str,(n,*k))),'wrong block address')
            y,piv = parse_terms(row['weights']),int(row['pivots'])
        cert = p.prove(y)
        exp = min(price_at(p.f,cert,r)[-1] for r in SCALES)
        try:
            t,d,tail = limit(p.f,cert,16)
        except TooLarge:
            t=d=tail='-'
        best = min(values[k],exp,exp if tail=='-' else tail)
        receipts.append((n,*k,piv,terms(y)))
        out.append((z,n,*k,len(s.active),count,len(p.rows),piv,len(y),values[k],exp,t,d,tail,best))
        if z%8==0 or z<=4:
            print(z,'rank',n,'improvement',Decimal(values[k])/max(1,best),flush=True)
    check(next(prices,None) is None,'unapplied licence')
    header = 'position rank box piece path extra events rows pivots active before exponential threshold max_degree tail best'
    for name,h,src in (('block-prices',TRIAL,receipts),('d10-block-events',header,out)):
        path = root/(name+'.tsv')
        if fit:
            table(path,h,src)
        else:
            check([dict(zip(h.split(),map(str,r),strict=True)) for r in src]==
                  list(records(path,h.split())),'block event mismatch')
    print('block trials',len(receipts),'ratio',Decimal(sum(x[10] for x in out))/max(1,sum(x[-1] for x in out)))


if __name__=='__main__':
    from argparse import ArgumentParser
    from pathlib import Path
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--fit',action='store_true')
    a = p.parse_args()
    run(a.root,a.data,a.fit)
