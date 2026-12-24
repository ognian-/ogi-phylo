"""Price first, named volume second. Distinguish paid returns from opportunity labels."""
from collections import defaultdict
from itertools import product

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t33_bills import COST,paths
from t33_effects import compare,mean,member,merit,vote,wtl
from t34_rule import LIMITS,METHODS,SEEDS,SCREENS

FILES = ('t34-primary.tsv','t34-summary.tsv','t34-hits.tsv','t34-effects.tsv',
         't34-groups.tsv','t34-challengers.tsv','t34-seed-effects.tsv','t34-agreement.tsv')
PANELS = ('new','fresh','reserve','informative','repeat')
CONTROLS = ('screen','tolerance','four','reserve')
ARMS = ('first',*SCREENS,'two','three','four')
CHECKPOINTS = ('grant2','purchase','grant3')


def eligible(r,panel,plans):
    if panel=='informative':
        return member(r,'new') and plans[r['trial']]['variable']=='1'
    return member(r,panel)


def summarize(rows,controls):
    costs = {k:sum(int(r[k]) for r in rows) for k in COST}
    summary = dict(n=len(rows),complete=sum(int(r['complete']) for r in rows),
                   retained_final=sum(r['stage']=='grant3' for r in rows),
                   attempts=sum(int(r['attempts']) for r in rows),
                   reserved=sum(int(r['reserved']) for r in rows),
                   eligible=sum(r['alt']!='0' for r in rows),
                   funded=sum(r['promoted']!='0' for r in rows),
                   hit629=sum(r['price']=='629' for r in rows),
                   **{'mean_'+k:mean(rows,k) if rows else '-'
                      for k in ('price','count','room',*COST)},**costs)
    for k,target in controls.items():
        pairs = [(r,target[r['trial']]) for r in rows]
        same = [(r,s) for r,s in pairs if r['complete']==s['complete']=='1']
        for prefix,part in [(k,pairs),(k+'_complete',same)]:
            summary.update({prefix+'_'+field:val for field,val in compare(part).items()})
    return summary


def stage_hits(v,branch,plans):
    rows = []
    by = {k:int(plans[k]['best']) for k in ARMS}
    for k in ARMS:
        node = dict(panel=v['panel'],group=v['group'],lane=v['lane'],trial=v['trial'],
                    variable=v['variable'],method=k,choice=by[k],changed=int(by[k]!=by['screen']),
                    vs_four_pick=int(by[k]==by['four']),leaders=v['lead'])
        for stage in CHECKPOINTS:
            cohort = [branch[stage,j] for j in range(1,5)]
            top = max(cohort,key=merit)
            left,right = cohort[by[k]-1],cohort[by['four']-1]
            node.update({stage+'_'+name:value for name,value in dict(
                varies=int(len({merit(u) for u in cohort})>1),
                price_varies=int(len({u['price'] for u in cohort})>1),
                loss=merit(top)[0]-merit(left)[0],hit=int(merit(left)==merit(top)),
                four=vote(left,right),grammar=int(left['grammar']==right['grammar']),
                paid=int(left['payment']==right['payment']),
                version=int(left['version']==right['version'])).items()})
        rows.append(node)
    return rows


def challenger(v,branch,base,policy):
    i,j = int(policy['best']),int(policy['alt'])
    if not j:
        return None
    a,b = branch['grant2',i],branch['grant2',j]
    buy,offer = branch['purchase',i],branch['purchase',j]
    x,y = branch['grant3',i],branch['grant3',j]
    check(int(a['price'])+1==int(b['price']),'wrong challenger price')
    funded = int(policy['promoted']!='0')
    row = dict(panel=v['panel'],group=v['group'],lane=v['lane'],trial=v['trial'],
               method=policy['method'],cap=policy['cap'],attempts=policy['attempts'],
               best=i,alt=j,base=a['state'],candidate=b['state'],room=a['room'],extra_room=b['room'],
               price=a['price'],worse=b['price'],base_count=a['count'],alt_count=b['count'],
               buy=buy['buy'],alt_buy=offer['buy'],bought_count=buy['count'],alt_bought_count=offer['count'],
               regular=x['state'],control_price=x['price'],control_count=x['count'],
               third=y['state'],new_price=y['price'],new_count=y['count'],
               active=int(int(offer['buy'],16)>0),released=int(y['released'],16).bit_count(),
               recovered=int(int(y['price'])<=int(a['price'])),opportunity=vote(y,x),
               improved=int(int(y['price'])<int(x['price'])),funded=funded,
               winner=policy['winner'],retained=int(y['state']==policy['winner']),
               realized=vote(policy,base),
               **{k:policy[k] for k in ('extra_tbr','extra_profile','extra_grammar')})
    if policy['method']!='any':
        check(int(b['room'])>int(a['room']),'uncharged room tie')
    if funded:
        check(policy['winner'] in {x['state'],y['state'],a['state']} and
              vote(policy,a)>=0,'lost paid champion')
    return row


def seed_totals(batch):
    funded = [r for r in batch if r['funded']]
    return dict(eligible=len(batch),funded=len(funded),
                recovered=sum(r['recovered'] for r in batch),
                paid_recoveries=sum(r['recovered'] for r in funded),
                active=sum(r['active'] for r in funded),
                releasing=sum(r['released']>0 for r in funded),
                opportunity=wtl(r['opportunity'] for r in batch),
                funded_opportunity=wtl(r['opportunity'] for r in funded),
                funded_vs_reserve=wtl(r['realized'] for r in funded),
                retained=sum(r['retained'] for r in funded),
                **{k:sum(int(r[k]) for r in funded) for k in ('extra_tbr','extra_profile','extra_grammar')})


def effects(out,dest):
    folder = out/'live'
    states = paths(folder)
    by_id = {r['state']:r for path in states.values() for r in path.values()}
    controls = defaultdict(dict)
    for r in read(dest/'budgets.tsv'):
        controls[r['cap'],r['method']][r['trial']] = r
    plans = {r['trial']:r for r in read(folder/'t34-screens.tsv')}
    hits,primary,alternatives,groups = [],[],[],[]
    for trial,v in plans.items():
        branch = states[trial]
        assigned = {m:controls['unlimited',m][trial] for m in METHODS}
        hits.extend(stage_hits(v,branch,assigned))
        for m in METHODS:
            z = controls['primary',m][trial]
            primary.append({k:z[k] for k in ('panel','group','lane','trial','method','phase',
                'complete','attempts','reserved','best','alt','promoted','second','candidate',
                'winner','version','price','count','room',*COST)})
        for cap,m in product(LIMITS,SEEDS):
            r = challenger(v,branch,controls[cap,'reserve'][trial],controls[cap,m][trial])
            if r:
                alternatives.append(r)
    for m in METHODS:
        frame = controls['primary',m]
        baselines = {k:controls['primary',k] for k in CONTROLS}
        for k in sorted({(x['panel'],x['group']) for x in frame.values()}):
            group = [v for v in frame.values() if (v['panel'],v['group'])==k]
            groups.append(dict(panel=k[0],group=k[1],method=m,**summarize(group,baselines)))
    summary,census,seeds,agreement = [],[],[],[]
    for panel in PANELS:
        def include(v):
            return eligible(v,panel,plans)
        for k in ARMS:
            batch = [r for r in hits if r['method']==k and include(r)]
            fields = ('changed','vs_four_pick',*(f'{s}_{v}' for s in CHECKPOINTS
                      for v in ('varies','price_varies','loss','hit','four','grammar','paid','version')))
            stats = dict(panel=panel,method=k,n=len(batch),
                         unique_max=sum(r['leaders']=='1' for r in batch))
            for field in fields:
                stats[field] = (wtl(r[field] for r in batch) if field.endswith('_four')
                                else sum(r[field] for r in batch))
            census.append(stats)
        for cap in LIMITS:
            baselines = {k:controls[cap,k] for k in CONTROLS}
            for m in METHODS:
                subset = [r for r in controls[cap,m].values() if include(r)]
                summary.append(dict(panel=panel,cap=cap,method=m,**summarize(subset,baselines)))
                if m in SEEDS:
                    batch = [r for r in alternatives if r['method']==m and r['cap']==cap and include(r)]
                    seeds.append(dict(panel=panel,cap=cap,method=m,**seed_totals(batch)))
                if cap!='primary':
                    continue
                pairs = [(v,baselines['tolerance'][v['trial']]) for v in subset]
                for step in ('second','purchase','winner'):
                    objs = [(by_id[a[step]],by_id[b[step]]) for a,b in pairs
                            if '-' not in (a[step],b[step]) and by_id[a[step]]['stage']==by_id[b[step]]['stage']]
                    same = [(a,b) for a,b in objs if a['grammar']==b['grammar']]
                    agreement.append(dict(panel=panel,method=m,step=step,**compare(objs),
                            same_grammar=len(same),
                            same_paid=sum(a['payment']==b['payment'] for a,b in same),
                            same_room=sum(a['room']==b['room'] for a,b in same),
                            same_version=sum(a['version']==b['version'] for a,b in objs)))
    for f,data in zip(FILES,(primary,summary,hits,census,groups,alternatives,seeds,agreement),strict=True):
        save(dest/f,data)
