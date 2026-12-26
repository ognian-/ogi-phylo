"""Verify the additional active slice and historical union on physical names."""
from pathlib import Path
import sys
from optimal import check
from b36_distance import OBS,rows,card
from b36_distance_report import write,one,observations,donors,domains,direct,receipts,active,table
from b38_distance import PICKS,ANCHORS,A37,PUB
from b38_extra import EXTRA


def report(out,data,dest):
    folder=out/'plus'
    path=folder/str(EXTRA)
    r,=active(folder)
    c=table(out/'U-candidates.tsv')[EXTRA]
    old=one(dest/'d10-distance-union.tsv')
    check(r['state']==EXTRA and all(r[k]==c[k] for k in ('tips','image','mask'))
          and r['before']==old['final'] and r['active_new']-r['active_old']==r['added']==r['after']-r['before']>0
          and r['active_new']*c['inside']==r['active_old']*c['full'],'wrong splice')
    check(not r['previous']&14,'crossing major splice')
    gate=one(path/'gate.tsv')
    proof=direct(path)
    check(gate['state']==EXTRA and gate['trees']==r['active_new'] and gate['added']==r['added']
          and 0<=gate['miss']<=gate['original_exposed'] and proof['tips']==r['tips']
          and proof['before']==r['active_old'] and proof['after']==r['active_new'],'unpriced slice')
    if proof['outside_products']:
        check(gate['original_exposed']==proof['outside0'] and gate['miss']==proof['miss0'],
              'interior floor')
    a,b=[folder/f'{EXTRA}-{tag}.tsv'for tag in ('old','new')]
    tips=observations(data/OBS)
    witnesses=donors(path,r['mask'],a,b,tips,proof)
    links=domains(str(EXTRA),a,r['mask'],tips,witnesses)
    receipt,work,arities,spectra=receipts(0,'plus',EXTRA,path,proof)
    check(sum(v['cases']for v in arities.values())==receipt['cases'],'missing replies')
    audit=one(folder/'audit.tsv')
    check(all(r[k]==v for k,v in audit.items()if k!='full')
          and audit['full']==int(card(data/A37/'enrichment/full/restricted.tsv'))
          and old['trees']+old['uncertified_at_three']==audit['full'],'wrong union domain')
    parent,=rows(folder/'parents.tsv')
    check(parent['relation']=='installed' and all(int(parent[k])==c[k]for k in ('inside','full','tips'))
          and int(parent['before'])==r['active_old'] and int(parent['after'])==r['active_new']
          and int(parent['matched_products'])>=int(parent['new_products'])>=int(parent['parent_states'])
          >=int(parent['parent_spans'])>0,'wrong parent correspondence')
    history=rows(folder/'history.tsv')
    prior={q['panel']:q for q in rows(dest/'d10-distance-history.tsv')}
    check(len(history)==len(prior) and set(prior)=={q['panel']for q in history},'old coverage')
    check({'opt34','V34'}<=prior.keys(),'missing projection controls')
    for v in history:
        p=prior[v['panel']]
        # See B35's reconstructed V and T projections. Their unconstrained
        # maxima were never added to the priced union.
        v['priced']=int(v['panel'] not in ('opt34','V34'))
        v['growth']=int(v['shared_both'])-int(v['shared_control'])
        check(p['trees']==v['trees'] and p['common_final']==v['shared_control']
              and 0<=v['growth']<=r['added'] and int(v['shared_both'])<=int(v['trees'])
              and not v['priced']*v['growth'],'a new tree already counted')
    # Two four-choice projections were made with the previous chart.
    forecasts=[]
    for q in rows(PUB/'A37-B37/d10-distance-shortlist.tsv'):
        if int(q['slots'])!=4 or not int(q['best_in_class']):continue
        minor=int(q['minor'])
        menu=tuple(map(int,q['major'].split(',')))
        n=r['before' if minor else 'major']
        check((not minor and menu==PICKS[1:]+(EXTRA,) or (minor,*menu)==PICKS)
              and int(q['trees'])==n and int(q['priced'])==0,'wrong menu projection')
        forecasts.append(dict(minor=minor,major=q['major'],forecast=q['trees'],measured=n,
                              common=r['common'],exclusive=n-r['common']))
    check(len(forecasts)==2,'missing projection')
    mixed=r['after']+r['common']-r['before']-r['major']
    check(mixed>=0 and r['common']<min(r['before'],r['major'])<=max(r['before'],r['major'])<r['after'],
          'broken intersection')
    total=old['trees']+r['added']
    merged=dict(old,trees=total,additional=total-old['previous'],final=r['after'],
                uncertified_at_three=audit['full']-total)
    check(merged['retained']==total-r['after'] and total<=audit['full']
          and merged['score']==629 and not merged['strict_at_radius_three'],'wrong retention')
    results=dict(gate=[gate],literal=[proof],conflicts=[receipt],work=[work],domains=list(links),
                 donors=[{k:v for k,v in q.items()if not k.endswith('_tree')}for q in witnesses],
                 parents=[parent],history=history,projections=forecasts,union=[merged],
                 growth=[dict(r,mask=f"{r['mask']:x}",mixed=mixed)])
    if spectra:results['witnesses']=spectra
    if arities:results['arity']=[dict(ports=n,**q)for n,q in sorted(arities.items())]
    # Publish the union of every priced name under the same title as
    # its predecessors. The four-choice control has its own receipt.
    write(dest,{'four-union':[old],'union':results.pop('union'),
                **{'plus-'+k:v for k,v in results.items()}})
    print('Extended union',total,'extra',r['added'],'interaction',mixed,flush=True)


if __name__=='__main__':
    report(*map(Path,sys.argv[1:]))
