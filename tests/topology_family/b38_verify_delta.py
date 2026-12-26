"""Recheck the three marked increments after identifying duplicated edit levels."""
from b36_coverage import numbers,records,write
from optimal import check


def load(path):
    names={r['id']:r['words']for r in records(path/'profiles.tsv')}
    levels=[{}for _ in range(3)]
    for r in records(path/'exterior.tsv'):
        level=levels[int(r['budget'])]
        key=tuple(sorted(names[i]for i in r['ports'].split(',')))
        check(key not in level,'repeated terminal')
        level[key]=int(r['charge'])
    return levels


def kept(front,d):
    return {k:v for k,v in front[d].items()if all(k not in f or f[k]>v for f in front[:d])}


def delta(root,anchors,dest):
    increments=[]
    contrasts=[]
    duplicate=[]
    for state in anchors:
        path=root/'batch'/str(state)
        old=load(root/'duo'/str(state))
        new=load(path)
        v=[*map(numbers,records(path/'delta.tsv'))]
        t=[*map(numbers,records(path/'frontier.tsv'))]
        check(len(v)==len(t)==3 and len(set(z['work']for z in t))==1,'incomplete direct')
        # Both variants are compared to full pricing. The one omitting
        # zero edits is a diagnostic only, never the source of a price.
        carried_siblings=int(records(path/'zero-carried.tsv')[0]['siblings'])
        for mode in ('omitted','carried'):
            audit=[*map(numbers,records(path/f'zero-{mode}.tsv'))]
            check(len(audit)==3,'incomplete contrast')
            for d,z in enumerate(audit):
                r=v[d]
                check(z['budget']==r['budget']==d==t[d]['budget'] and
                      z['direct']==len(new[d])==t[d]['frontier'] and
                      z['prior']==len(old[d])==r['previous'] and
                      z['candidate']==z['direct']-z['missing']+z['redundant'] and
                      z['control_kept']==len(kept(new,d)) and
                      z['prior_only']<=z['redundant'] and z['equal']in(0,1),'incorrect layer counts')
                lost=old[d].keys()-new[d].keys()
                if mode=='carried':
                    check(z['equal']==r['direct']==1 and z['kept']==z['control_kept'] and
                          not z['price_mismatch'] and not z['missing'] and
                          z['candidate']==r['frontier'] and z['redundant']==z['prior_only']==len(lost)
                          and z['propagated']==r['propagated'] and r['below']>=z['siblings'] and
                          r['cheaper']==sum(new[d][k]<old[d][k]for k in new[d].keys()&old[d].keys())
                          and r['changed_failed']<=r['failed'] and r['best']==629,'wrong merged front')
                    for key in sorted(lost):
                        found=[p for p in range(d)if key in new[p]and new[p][key]<=old[d][key]]
                        check(found,'uncovered old terminal')
                        h=found[0]
                        duplicate.append(dict(state=state,budget=d,arity=len(key),price=old[d][key],
                                              earlier=h,replacement=new[h][key],ports='/'.join(key)))
                else:
                    check(not any(z[k] for k in ('roots','labels','parents','tests','siblings')),
                          'control leaked zero marks')
                joins=(r['background']+r['below']-carried_siblings+
                       z['siblings']+z['propagated']+z['tests'])
                contrasts.append(dict(state=state,mode=mode,joins=joins,**z))
                if mode=='carried':
                    check(joins==r['background']+r['below']+r['propagated']+z['tests'],'incorrect join bill')
                    increments.append(dict(state=state,full_cost=t[d]['work'],incremental=joins,tests=z['tests'],
                                      checks=sum(q['probes']for q in audit),raw_direct=z['direct'],
                                      nondominated=z['kept'],**r))
    check(duplicate,'lost regression')
    write(dest,{'zero':contrasts,'duplicates':duplicate})
    return increments
