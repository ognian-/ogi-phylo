"""Separate recovery follow-up. Learn only from the locked perturbations."""
from collections import Counter
import json
from pathlib import Path
import sys

from a15_founder import check,table,parse
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import literal_tree
from t21_menu import uncode
from t25_response_acquire import Physical,PINS,writepins,checkpins
from t25_response_features import response
from t26_acquire import TOOL,BINARY
from t26_response_core import HERE,save,units
from t26_response_fit import observations,model,check_lock
from t26_response_labels import load,reprice
from t26_response_replica import make,call,SOURCE,PHYSICAL,PANELS

PINS['d7']='4e77fbec019e801306ee8898da8e7259ba3a6c9ab77b7cef52c7a8ce950b347f'
TEST=('d7','d10')
SCRIPTS=('t26_response_transfer.txt','t26_response_transfer.py',
         't25_response_features.py','t26_response_replica.py')
METHODS=('source','nni','ridge','temporal','spectral','shuffle',
         'local','local_temporal','local_spectral','local_shuffle')


def batch(root,panel,groups,sources,labels,learn):
    """For every pair, keep menu forecasts and all source-only NNI controls."""
    e=Physical(root,panel)
    costs=[]
    result=[]
    for group,r in zip(groups,sources,strict=True):
        g=group['g']
        check(g==int(r['group']),'group drift')
        t=e.read(parse(r['clades']))
        check(t.key.hex()==r['key'],'entry drift')
        active=literal_tree(t)
        bill=Counter()
        rows=response(e,t,frozenset(),bill)
        strict=sorted(((v[0],v[2]) for v in rows.values() if v[0]>0),key=lambda v:(-v[0],v[1]))
        neighbors=[]
        start=e.work.copy()
        for gain,act in strict:
            u=e.move(t,act)
            check(e.score(u)==e.score(t)-gain,'inconsistent trial')
            neighbors.append((gain,literal_tree(u)))
        w=e.work-start
        bill['joins']+=w['join']+w['reference']
        bill['scans']+=bill['op']+len(neighbors)*(2*e.n-1)
        series=labels.get(g) if learn else [None,None]
        for (key,p,y1,_),(_,_,y2,_) in zip(observations(group,'recovery',series[0]),
                                            observations(group,'recovery',series[1]),strict=True):
            pair=uncode(p['pair'])
            hits=len(active&pair)
            scores=[(j,k) for j,(k,menu) in enumerate(neighbors,1) if not pair&menu]
            bill['scans']+=2*(1+len(neighbors))
            first,gain=scores[0] if scores else (0,0)
            x=[hits,len(neighbors),len(scores)/max(1,len(neighbors)),
               1/first if first else 0,gain/max(1,strict[0][0]) if strict else 0,gain]
            result.append([(panel,*key),p,x,(y1,y2),[int(first and first<=h)
                           if strict else int(not hits) for h in (1,2)]])
        costs.append([panel,g,len(strict),units(e,bill)])
    return result,costs


def assemble(root,archive,dest):
    dest.mkdir(exist_ok=True,parents=True)
    records=[]
    learning=[]
    tests=[]
    charges=[]
    skipped=[]
    for panel in PANELS:
        src=archive/panel
        check_lock(src)
        checkpins(src,src/'labels.sha256')
        prefix=load(src/'prefix.json')
        sources=read(src/'sources.tsv')
        labels={g:v for g,v in enumerate(load(src/'labels.json'))}
        entries,fees=batch(root,panel,prefix,sources,labels,True)
        learning+=entries
        charges+=fees
        for f in ('prefix.json','sources.tsv','labels.json'):
            records.append(f'{digest(src/f)}  {panel}/{f}\n')
    (dest/'training.sha256').write_text(''.join(records))
    files=['training.sha256','code.sha256','fees.tsv','rejected.tsv','forecast.tsv','fit.tsv']
    for panel in TEST:
        folder=dest/panel
        folder.mkdir(exist_ok=True)
        e=Physical(root,panel)
        seen=set()
        prefix=[]
        sources=[]
        for g in range(100,148):
            try: group,r=make(e,panel,g,seen)
            except RuntimeError as err:
                if 'insufficient prefix variety' not in str(err):raise
                skipped.append([panel,g,47101+g,'variety'])
                continue
            except AssertionError as err:
                # A later uphill rotation can change an earlier disjoint
                # site's exterior. Keep only genuinely neutral candidates.
                if str(err)!='non-neutral partner':raise
                skipped.append([panel,g,47101+g,'reversal'])
                continue
            prefix.append(group)
            sources.append(r)
            if len(sources)==12:break
        check(len(prefix)==12,'insufficient follow-up histories')
        save(folder/'prefix.json',prefix)
        table(folder/'sources.tsv',SOURCE,sources)
        entries,fees=batch(root,panel,prefix,read(folder/'sources.tsv'),{},False)
        tests+=entries
        charges+=fees
        files+=[f'{panel}/prefix.json',f'{panel}/sources.tsv']
    forecasts=[]
    summary=[]
    for h in (1,2):
        all_outputs=[]
        for local in (False,True):
            def convert(data):
                return [((1000*(PANELS+TEST).index(k[0])+k[1],*k[2:]),
                         dict(d=p['d']+(x if local else []),t=p['t']),y[h-1],[])
                         for k,p,x,y,b in data]
            out,meta=model(convert(learning),convert(tests),'recovery')
            all_outputs.append(out)
            summary.append([h,int(local),*meta])
        for (k,p,x,y,b),a,c in zip(tests,*all_outputs,strict=True):
            forecasts.append([*k,h,x[0],int(not x[0]),b[h-1],*[f'{s:.10f}' for s in (*a,*c)]])
    table(dest/'forecast.tsv','panel group offer pair h hits '+' '.join(METHODS),forecasts)
    table(dest/'fit.tsv','h local train test mean varied direct_width temporal_width '
                       'rank retained energy',summary)
    table(dest/'fees.tsv','panel group strict probe',charges)
    table(dest/'rejected.tsv','panel group seed reason',skipped)
    (dest/'code.sha256').write_text(writepins(HERE,SCRIPTS))
    (dest/'forecast.sha256').write_text(writepins(dest,files))
    print('recovery forecast',digest(dest/'forecast.sha256'),flush=True)


def check_transfer(archive):
    folder=archive/'followup'
    checkpins(folder,folder/'forecast.sha256')
    checkpins(archive,folder/'training.sha256')
    checkpins(HERE,folder/'code.sha256')


def execute(root,archive):
    check_transfer(archive)
    check(digest(root/BINARY)==TOOL,'changed native binary')
    for panel in TEST:
        folder=archive/'followup'/panel
        records=[]
        for r in read(folder/'sources.tsv'):
            records+=call((root,folder,panel,r))
            print('recovery donor',panel,r['group'],flush=True)
        table(folder/'donors.tsv',PHYSICAL,records)


def evaluate(root,archive,dest):
    check_transfer(archive)
    folder=archive/'followup'
    data=[]
    for panel in TEST:
        e=Physical(root,panel)
        sources=read(folder/panel/'sources.tsv')
        donors=read(folder/panel/'donors.tsv')
        check(len(donors)==2*len(sources),'missing replacement observations')
        for i,(r,group) in enumerate(zip(sources,load(folder/panel/'prefix.json'),strict=True)):
            g=group['g']
            base=uncode(group['base'])
            key=r['key']
            grants=[]
            for h in (1,2):
                dr=donors[2*i+h-1]
                t=e.read(parse(dr['clades']))
                check((dr['source'],int(dr['step']),int(dr['group']))==(key,h,g)
                      and dr['donor']==t.key.hex() and e.score(t)==int(dr['price']),'donation drift')
                key=dr['donor']
                grants.append(literal_tree(t))
                view=base|frozenset.union(*grants)
                for j,item in enumerate(group['items']):
                    menu=view|uncode(item['rights'])
                    q=price(e,menu)[0]
                    for k,p in enumerate(item['pairs']):
                        if p['gap'] is not None:continue
                        pair=uncode(p['pair'])
                        if h==1:
                            check(reprice(e,(base|uncode(item['rights']))-pair)[0] is None,'prior feasible')
                        v,n=reprice(e,menu-pair)
                        whole=any(not pair&a for a in grants)
                        check(not whole or v is not None,'lost physical donor')
                        data.append([panel,g,j,k,h,int(v is not None),int(whole),
                                     v-q if v is not None else 'inf',n])
    table(dest/'labels.tsv','panel group offer pair h recovered whole gap volume',data)


if __name__=='__main__':
    phase=sys.argv[1]
    root,archive=(Path(s).resolve() for s in sys.argv[2:4])
    dest=archive/'followup'
    if phase=='freeze':
        check(not dest.exists(),'existing recovery experiment')
        assemble(root,archive,dest)
    elif phase=='acquire':execute(root,archive)
    else:
        check(phase=='evaluate','unexpected phase')
        evaluate(root,archive,dest)
