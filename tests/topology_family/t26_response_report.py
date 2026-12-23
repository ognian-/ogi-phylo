"""Paired forecast diagnostics without treating repeated offers as independent."""
from collections import Counter,defaultdict
from fractions import Fraction
from itertools import combinations
from math import log2
from pathlib import Path
import sys

from a15_founder import check,table
from a15_founder_native import digest,read
from t21_menu import uncode
from t25_response_acquire import checkpins,writepins
from t26_response_labels import directory,load,lock,integer,PANELS

TABLES=('support','bundle','event','gaps','charges','transfer','locks','scope','followup')
TASKS=('bundle','usage','change','recovery')
BILLS=('construction','packet','pair','bank','temporal','all','charts','avoid','joins',
       'mask_products','block_words','scans','profile','tbr','evaluation')


def ratio(a,b):
    return f'{a/b:.6f}' if b else '-'


def preference(a,b):
    return int(a>b)-int(a<b)


def compare(rows,name):
    """rows is a list of (outcome, score dictionary) tuples, one menu."""
    win=total=0
    for (a,x),(b,y) in combinations(rows,2):
        if a==b: continue
        total+=2
        win+=1+preference(a,b)*preference(x[name],y[name])
    return win,total


def concordance(menus,name):
    results=[compare(rows,name) for rows in menus if rows]
    valid=[w/n for w,n in results if n]
    total=sum(n for w,n in results)
    return [len(valid),total//2,ratio(sum(w for w,n in results),total),ratio(sum(valid),len(valid))]


def event(rows,name):
    labels=[(v,x[name]) for batch in rows for v,x in batch]
    positives=sum(v for v,p in labels)
    hits=eligible=0
    for batch in rows:
        if len(set(v for v,x in batch))>1:
            eligible+=1
            hits+=max(batch,key=lambda r:r[1][name])[0]
    brier=ratio(sum((v-p)**2 for v,p in labels),len(labels)) if name!='exposure' else '-'
    return [len(labels),positives,*concordance(rows,name),hits,brier]


def winner(rows,name):
    regret=bits=hits=pricehits=w=t=l=rank0=0
    for batch in rows:
        best=max(q for q,r in batch)
        selected=max(range(len(batch)),key=lambda i:batch[i][1][name])
        rank0+=selected==0
        actual=batch[selected][0]
        direct=max(batch,key=lambda r:r[1]['direct'])[0]
        regret+=best[0]-actual[0]
        pricehits+=actual[0]==best[0]
        if best[0]==actual[0]:bits+=log2((1+best[1])/(1+actual[1]))
        hits+=actual==best
        w+=actual>direct
        t+=actual==direct
        l+=actual<direct
    return [len(rows),rank0,pricehits,hits,regret,f'{bits:.6f}',w,t,l,*concordance(rows,name)]


def panel_metrics(archive,panel,report):
    folder=directory(archive,panel)
    lock(folder)
    checkpins(folder,folder/'labels.sha256')
    groups=load(folder/'prefix.json')
    labels=load(folder/'labels.json')
    forecasts=read(folder/'forecast.tsv')
    names=list(forecasts[0])[5:]
    scores={(r['task'],int(r['horizon']),int(r['group']),int(r['offer']),int(r['pair'])):
            {k:float(r[k]) for k in names} for r in forecasts}
    check(len(scores)==len(forecasts),'duplicate forecast')
    if panel=='d10':
        stress={(int(r['group']),int(r['offer']),int(r['pair'])):
                (integer(r['gap1']),integer(r['gap2'])) for r in read(folder/'stress.tsv')}
    for h in (1,2):
        work=[r for r in read(folder/'charges.tsv') if int(r['h'])==h]
        report['charges'].append([panel,h,len(groups),*[sum(int(r[k]) for r in work) for k in BILLS]])
        for part in ('all','selected','other'):
            counts=Counter()
            menus=defaultdict(list)
            errors=defaultdict(Counter)
            for group,targets in zip(groups,labels,strict=True):
                g=group['g']
                target=targets[h-1]
                gr=defaultdict(list)
                matched=defaultdict(list)
                donations=[uncode(z['donor']) for z in targets[:h]]
                for j,(item,after) in enumerate(zip(group['items'],target['items'],strict=True)):
                    if (part=='selected' and j) or (part=='other' and not j):continue
                    counts['offers']+=1
                    counts['strict']+=after['score']<target['score']
                    counts['positive']+=after['extra']>0
                    drift=any(after['hist'].get(k,0)*item['count']!=v*after['count']
                              for k,v in item['hist'].items())
                    counts['drift']+=drift
                    y=(-after['score'],after['extra'])
                    sr=scores['bundle',h,g,j,-1].copy()
                    sr['first']=-j
                    gr['bundle'].append((y,sr))
                    signal=(int(drift),scores['usage',h,g,j,-1])
                    gr['usage'].append(signal)
                    matched[item['score'],Fraction(item['extra'],item['count'])].append(signal)
                    for k,(p,(q,c)) in enumerate(zip(item['pairs'],after['pairs'],strict=True)):
                        old=p['gap']
                        task='change' if old is not None else 'recovery'
                        sc=scores[task,h,g,j,k].copy()
                        costs={'persist':old,'bank':p['estimate']}
                        if panel=='d10':
                            costs['stress']=stress[g,j,k][h-1]
                            sc['stress']=int(costs['stress']!=old)
                        gr[task].append((int(q!=old),sc))
                        counts['finite' if old is not None else 'infeasible']+=1
                        if old is None:
                            whole=any(not uncode(p['pair'])&s for s in donations)
                            check(not whole or q is not None,'lost recovery')
                            counts['recovered']+=q is not None
                            counts['whole']+=whole
                        else:
                            counts['rise']+=q>old
                            counts['fall']+=q<old
                            counts['zero']+=q==0
                        for model,guess in costs.items():
                            c=errors[task,model]
                            c['n']+=1
                            c['exact']+=guess==q
                            c['changed']+=guess!=old
                            c['tp']+=guess!=old and q!=old
                            if guess is not None and q is not None:
                                c['comparable']+=1
                                c['absolute']+=abs(guess-q)
                for task,values in gr.items():
                    menus[task].append(values)
                    counts[task+'_groups']+=len({v for v,s in values})>1
                menus['matched'].extend(batch for batch in matched.values() if len(batch)>1)
            fields='offers strict positive bundle_groups drift usage_groups finite rise fall zero change_groups infeasible recovered whole recovery_groups'
            report['support'].append([panel,h,part,*[counts[k] for k in fields.split()]])
            for task,seq in menus.items():
                if not seq:continue
                for name in seq[0][0][1]:
                    if task=='bundle':
                        if part!='selected':
                            report['bundle'].append([panel,h,part,name,*winner(seq,name)])
                    else:
                        report['event'].append([panel,h,part,task,name,*event(seq,name)])
            for (task,model),c in sorted(errors.items()):
                report['gaps'].append([panel,h,part,task,model,
                    *[c[k] for k in ('n','exact','changed','tp','comparable','absolute')]])


def transfer_metrics(archive,report):
    folder=archive/'followup'
    checkpins(folder,folder/'forecast.sha256')
    checkpins(archive,folder/'training.sha256')
    labels=read(folder/'labels.tsv')
    forecasts=read(folder/'forecast.tsv')
    key=lambda r:tuple(r[k] for k in ('panel','group','offer','pair','h'))
    future={key(r):r for r in labels}
    check(len(future)==len(labels)==len(forecasts),'missing followup')
    names=list(forecasts[0])[6:]
    for panel in ('d7','d10'):
        for h in (1,2):
            for subset in ('all','hit'):
                batches=defaultdict(list)
                whole=0
                for r in forecasts:
                    if r['panel']!=panel or int(r['h'])!=h: continue
                    if subset=='hit' and not int(r['hits']):continue
                    q=future[key(r)]
                    whole+=int(q['whole'])
                    batches[r['group']].append((int(q['recovered']),{k:float(r[k]) for k in names}))
                for name in names:
                    report['transfer'].append([panel,h,subset,name,whole,*event(list(batches.values()),name)])


def scope(archive,panel,report):
    """Count repeated names explicitly. Horizons and arms share histories."""
    if panel.startswith('new-'):
        base=archive/'followup'
        groups=load(base/panel[4:]/'prefix.json')
        labels=read(base/'labels.tsv')
        keyed={(int(r['group']),int(r['offer']),int(r['pair']),int(r['h'])):int(r['recovered'])
               for r in labels if r['panel']==panel[4:]}
    else:
        base=directory(archive,panel)
        groups=load(base/'prefix.json')
        labels=load(base/'labels.json')
    for h in (1,2):
        for task in ('recovery',) if panel.startswith('new-') else ('change','recovery'):
            rows=[]
            for group in groups:
                g=group['g']
                for j,item in enumerate(group['items']):
                    for k,p in enumerate(item['pairs']):
                        if (p['gap'] is None)!=(task=='recovery'): continue
                        if panel.startswith('new-'):y=keyed[g,j,k,h]
                        else:y=int(labels[g][h-1]['items'][j]['pairs'][k][0]!=p['gap'])
                        rows.append((g,p['pair'],y))
            for g in ['all',*sorted({g for g,p,y in rows})]:
                take=[r for r in rows if g=='all' or r[0]==g]
                pairs=defaultdict(set)
                for group,key,y in take:pairs[group,key].add(y)
                report['scope'].append([panel,h,task,g,len(take),sum(y for i,p,y in take),
                    len({i for i,p,y in take}),len({i for i,p,y in take if y}),
                    len({p for i,p,y in take}),len(pairs),sum(1 in x for x in pairs.values()),
                    sum(len(x)>1 for x in pairs.values())])


def transfer_work(archive,report):
    base=archive/'followup'
    for panel in ('d7','d10'):
        sources=read(base/panel/'sources.tsv')
        fees=[r for r in read(base/'fees.tsv') if r['panel']==panel]
        prefix=load(base/panel/'prefix.json')
        donors=read(base/panel/'donors.tsv')
        for h in (1,2):
            prior=[r for r in donors if int(r['step'])<=h]
            report['followup'].append([panel,h,len(sources),
              sum(int(r['sample_work']) for r in sources),
              sum(g['bill']['units'] for g in prefix),
              sum(int(r['strict']) for r in fees),sum(int(r['probe']) for r in fees),
              sum(int(r['profile']) for r in prior),sum(int(r['tbr']) for r in prior)])


def report(archive,dest):
    dest.mkdir(parents=True,exist_ok=True)
    data=defaultdict(list)
    for panel in PANELS:
        panel_metrics(archive,panel,data)
        folder=directory(archive,panel)
        data['locks'].append([panel,digest(folder/'forecast.sha256'),digest(folder/'labels.sha256')])
    transfer_metrics(archive,data)
    transfer_work(archive,data)
    for panel in (*PANELS,'new-d7','new-d10'):scope(archive,panel,data)
    f=archive/'followup'
    data['locks'].append(['followup',digest(f/'forecast.sha256'),digest(f/'labels.tsv')])
    h='panel h subset '
    pairs='informative pairs concordance macro'
    events='n positive '+pairs+' top_hits brier'
    titles={'support':h+'offers strict positive bundle_groups drift usage_groups finite rise fall '
        'zero change_groups infeasible recovered whole recovery_groups',
        'bundle':h+'model groups first score_hits joint_hits regret lost_bits '
        'wins ties losses '+pairs,
        'event':h+'task model '+events,
        'gaps':h+'task model n exact predicted_changes true_changes comparable absolute_error',
        'charges':'panel h groups '+' '.join(BILLS),
        'transfer':h+'model whole '+events,
        'locks':'panel forecasts labels',
        'scope':'panel h task group rows positives histories positive_histories '
                'distinct_names group_pairs positive_group_pairs mixed_group_pairs',
        'followup':'panel h groups construction screening neighbors probe profile tbr'}
    for key in TABLES:
        table(dest/('t26-response-'+key+'.tsv'),titles[key],data[key])


if __name__=='__main__':
    report(*(Path(v).resolve() for v in sys.argv[1:]))
