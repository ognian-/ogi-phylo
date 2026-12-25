"""Replay old caps, exchanges, packed flags and reverse query histograms."""
from collections import Counter
from pathlib import Path
from t29_live_open import save
import sys
from optimal import check
from c36_debits import d2,d6
from c36_tables import rows
from a36_balance import balance
from a37_proof import PANEL,BUDGET,SPLITS,incoming,init
from a37_d6 import previous,TASKS
from b37_fees import receipt
from b36_credit import run as credit
from c37_sources import A36


def reverse(a,b,banks=('narrow','full')):
    for f in a.glob('d6-*.tsv'):
        check((b/f.name).read_bytes()==f.read_bytes(),'reverse class '+f.name)
    for name in banks:
        q='d6-queries.tsv'
        check((a/name/q).read_bytes()==(b/name/q).read_bytes(),'reverse query')
        x='d6-products.tsv'
        for l,r in zip(rows(a/name/x),rows(b/name/x),strict=True):
            check(all(l[k]==r[k]for k in 'measured_key variant case degree copies subsets retained cells'.split())
                  and int(r['scans'])==0 and int(l['splits'])<=int(r['splits']),
                  'changed reverse histogram')


def verify(data,raw,large,source=A36,number=37,earlier=previous,tasks=TASKS,
           panel=PANEL,budget=BUDGET,splits=SPLITS,start=incoming,reset=init):
    balance(raw/'proof',data,True,panel,start,reset,63,budget,splits)
    _,old,saved=earlier(data)
    d2(old.parent/'d2',raw/'d2')
    d6(data,old,raw/'d6',saved,tasks)
    accounts(data,raw,large,source,number,True)


def groups(sources,large,out,verify):
    report=[]
    for tag,root in sources.items():
        base=root/tag
        passes=rows(base/'flow.tsv')
        check(passes[0]['stage']=='start','wrong payment origin')
        by={label:Counter() for label in ('initial','late','prefix','draw')}
        tested=rows(large/'replies'/('test-'+tag)/'reuse.tsv')
        for q,p in zip(tested,passes[1:],strict=True):
            k=q['stage']
            check(p['stage']==k and int(q['screened'])==
                 sum(int(q[t])for t in ('eligibility','changed','unchanged')),'bad dependency menu')
            label={'A':'prefix','D':'draw','P':'initial' if k in ('P1','P2') else 'late'}[k[0]]
            z=by[label]
            z['updates']+=1
            for source,fields in ((p,'added edges changed_inside changed_outside'),
                 (q,'screened eligibility changed unchanged cells saved_cells')):
                z.update({name:int(source[name])for name in fields.split()})
        for label,z in by.items():
            if z:
                report.append(dict(chart=tag,scope=label,**z))
    if verify:
        check(rows(out)==[{k:str(v)for k,v in r.items()} for r in report],'lost reuse window')
    else:
        save(out,report)


def accounts(data,raw,large,source,number,verify):
    prior,now='B'+str(number-1),'B'+str(number)
    out=raw/'replies'
    out.mkdir(parents=True,exist_ok=True)
    for tag in (prior,now):
        base=large/f'replies/test-{tag}'
        receipt(base/'subset.tsv',base/'subset-time.tsv',base/'passes.tsv')
        first=rows(base/'budgets.tsv')
        offers=rows(base/'second.tsv')
        check(len({int(r['rights'])for r in first if r['name'].endswith('equal')})==1
              and len({int(r['total_rights'])for r in offers if r['size']=='equal'})==1
              and len(offers)==8 and all(int(r['total'])==int(r['base'])+int(r['gain'])
              and int(r['gain'])==int(r['quoted'])+int(r['extra']) for r in offers),'unequal purchase')
    sources={prior:data/source/'replies',now:large/'replies'}
    groups(sources,large,out/'workloads.tsv',verify)
    credit(sources,out,(prior,now),verify)


if __name__=='__main__':
    mode=sys.argv[1]
    args=list(map(Path,sys.argv[2:]))
    if mode=='reverse':
        reverse(*args)
    elif mode=='accounts':
        accounts(*args,A36,37,False)
    elif mode=='check':
        verify(*args)
    else:
        raise ValueError(mode)
