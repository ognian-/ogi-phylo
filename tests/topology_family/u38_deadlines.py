"""Deadline accounting with setup per load, shared, or already paid."""
from pathlib import Path
import sys
from optimal import check
from t29_live_open import save
from u30_run import rows


def replay(root):
    cat,=rows(root/'catalogue.tsv')
    trial={}
    for r,t in zip(rows(root/'u38-runs.tsv'),rows(root/'u38-time.tsv'),strict=True):
        check(all(r[k]==t[k]for k in ('arm','region','group')),'price clock')
        trial.setdefault(r['arm'],[]).append((r,t))
    baseline={(r['arm'],r['setup']):r for r in rows(root/'u38-deadline-time.tsv')}
    ledger=[]
    for b in rows(root/'u38-catalogue-time.tsv'):
        arm,access=b['arm'],b['setup']
        panel=trial[arm]
        n=sum(int(r['depth'])>=8 for r,t in panel)
        builds={'warm':0,'pooled':int(n>0),'single':n}[access]
        check((int(b['trials']),int(b['loads']),int(b['builds']))==(len(panel),n,builds),
              'catalogue eligibility')
        for clock in ('cpu','wall'):
            unit=int(cat[clock+'_ns'])*builds
            tax=(unit+n-1)//n if n else 0
            elapsed=[int(t['support_'+clock])+tax*int(int(r['depth'])>=8)for r,t in panel]
            total=sum(elapsed)-n*tax+unit
            check(total==int(b['support_'+clock]),'changed setup bill')
            fields={}
            for ms in (100,500,2000,5000):
                cap=ms*1_000_000
                finish=sum(int(r['complete'])for (r,t),cost in zip(panel,elapsed,strict=True)if cost<=cap)
                if access!='pooled':
                    check(finish==int(baseline[arm,access][clock+str(ms)]),'deadline changed')
                fields['cpu_wall_complete'+str(ms)]=finish
                fields['cpu_wall_charged'+str(ms)]=sum(min(cap,v)for v in elapsed)
            ledger.append(dict(arm=arm,setup=access,clock=clock,loads=n,builds=builds,
                               cpu_wall_ns=total,cpu_wall_tax_ns=tax,**fields))
    return ledger


if __name__=='__main__':
    root=Path(sys.argv[1])
    path=root/'u38-cutoffs-time.tsv'
    ledger=replay(root)
    if '--check'in sys.argv:
        check(rows(path)==[{k:str(v)for k,v in r.items()}for r in ledger],'changed clocks')
    else:
        save(path,ledger)
