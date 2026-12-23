"""Exploratory source-only controls for the tied-bundle experiment."""
from collections import Counter,defaultdict

from a15_founder import check,table,parse
from a15_founder_native import read
from t19_replan import literal_tree
from t21_menu import uncode
from t25_response_acquire import Physical
from t25_response_features import response
from t26_response_core import conditional,summary,units
from t26_response_labels import load,directory,PANELS
from t26_response_report import concordance


def trial(e,tree,group):
    """Quote each bundle after virtual grants from the best h positive NNIs.

    Like the positive-NNI recovery proxy, each move starts at the same
    source. There is no greedy continuation to the second move.
    """
    base=uncode(group['base'])
    rights=[uncode(i['rights']) for i in group['items']]
    bill=Counter()
    choices=response(e,tree,frozenset(),bill)
    strict=sorted(((-v[0],v[2],m) for (a,b,m),v in choices.items() if v[0]>0))
    parents={m for gain,act,m in strict}
    active=literal_tree(tree)
    bill['scans']+=bill['op']+len(active)
    scores=[]
    for j,r in enumerate(rights):
        scores.append(dict(uniform=0,other=int(j!=0),reverse=j,disjoint=-len(r&rights[0]),
                           missing=-len(r&active),stable=-sum(m in parents for m,x in r)))
        bill['scans']+=3*len(r)
    def quote(menu,charge):
        background=conditional(e,menu,(),charge)
        values=[]
        for r in rights:
            rec=summary(e,menu,r,background,charge)[0]
            values.append((-rec['score'],rec['extra']))
        return values
    shared=Counter(scans=len(active))
    baseline=quote(base|active,shared)
    for h in (1,2):
        if h<=len(strict):
            gain,act,_=strict[h-1]
            start=e.work.copy()
            u=e.move(tree,act)
            change=e.work-start
            bill['joins']+=change['join']+change['reference']
            rules=literal_tree(u)
            bill['scans']+=len(rules)
            base=base|rules
        elif not strict:
            base=base|active
        grants=quote(base,bill)
        values=[dict(v,proxy=w,source=y) for v,w,y in zip(scores,grants,baseline,strict=True)]
        yield h,values,units(e,bill),units(e,shared),len(strict)


def supply(group,h,tree,donated,menu):
    """Check retention of all source permissions outside the common background."""
    first=uncode(group['items'][0]['rights'])
    offered=frozenset.union(*(uncode(i['rights']) for i in group['items']))
    missing=literal_tree(tree)-uncode(group['base'])
    check(missing<=first,'unknown canonical right')
    best=max(y for y,v in menu)
    picks=[max(range(len(menu)),key=lambda j:menu[j][1][name]) for name in ('direct','source')]
    return [group['g'],h,len(first),len(offered),len(missing),len(missing&donated),
            len((offered-missing)&donated),*picks,*[int(menu[j][0]==best) for j in picks]]


def panel_controls(root,archive,panel,retention):
    e=Physical(root,panel)
    folder=directory(archive,panel)
    forecasts=read(folder/'forecast.tsv')
    fixed={(int(r['group']),int(r['offer']),int(r['horizon'])):
           {k:float(r[k]) for k in ('direct','ridge','temporal','spectral','shuffle')}
           for r in forecasts if r['task']=='bundle'}
    labels=load(folder/'labels.json')
    menus=defaultdict(list)
    work=Counter()
    distinct=defaultdict(set)
    for group in load(folder/'prefix.json'):
        g=group['g']
        if panel=='d10':
            r,=[r for r in read(archive.parent/'temporal'/f'open-{g}'/'runs.tsv')
                if r['method']=='shortcut' and r['wave']=='1']
        else:r=read(folder/'sources.tsv')[g]
        tree=e.read(parse(r['clades']))
        check(tree.key.hex()==r['key'],'opening tree drift')
        distinct[0].add(tree.key)
        donated=set()
        for h,forecast,bill,shared,strict in trial(e,tree,group):
            target=labels[g][h-1]
            distinct[h].add(target['donor'])
            check(len(forecast)==len(target['items']),'short forecast')
            menus[h].append([((-v['score'],v['extra']),dict(forecast[j],**fixed[g,j,h]))
                             for j,v in enumerate(target['items'])])
            if panel=='d10':
                donated.update(uncode(target['donor']))
                retention.append(supply(group,h,tree,donated,menus[h][-1]))
            work[h]+=bill
            work['strict',h]+=strict>0
            work['source',h]+=shared
    for h,series in menus.items():
        for name in series[0][0][1]:
            top=tied=0
            chance=0.
            for menu in series:
                best=max(y for y,v in menu)
                value=max(v[name] for y,v in menu)
                rows=[y for y,v in menu if v[name]==value]
                tied+=len(rows)>1
                top+=rows[0]==best
                chance+=rows.count(best)/len(rows)
            yield [panel,h,name,len(series),len(distinct[0]),len(distinct[h]),
                   tied,top,f'{chance:.6f}',*concordance(series,name),work['strict',h],
                   {'proxy':work[h],'source':work['source',h]}.get(name,'-')]


def controls(root,archive,dest):
    retention=[]
    rows=[row for panel in PANELS for row in panel_controls(root,archive,panel,retention)]
    table(dest/'t26-response-retention.tsv','group h paid offered source_rights retained extra '
          'direct_choice source_choice hit_direct hit_source',retention)
    table(dest/'t26-response-controls.tsv','panel h model groups sources donors tied_top hits '
          'uniform_tie_hits informative pairs concordance macro strict_groups quote_cost',rows)
