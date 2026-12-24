"""Standard-library paired comparisons on the two locked T27 panels."""
from collections import Counter,defaultdict
from fractions import Fraction
from itertools import combinations
from pathlib import Path
import sys

from a15_founder import check,table
from a15_founder_native import digest,read
from t21_menu import uncode
from t26_response_report import concordance,preference,ratio
from t27_response_frame import load
from t27_response_labels import PANELS,paths

TITLES={
    'groups':'panel h group offers offered anticipated supplied new_rights external direct_change '
             'changes shifted_equal_price selected_changes volume_only local_only remote '
             'interaction lost strict reversals broken_ties locked_ties hits_source',
    'shifts':'panel h group packet source_overlap grant_overlap old_price old_count old_extra '
             'source_price source_count source_extra paid_price paid_count paid_extra '
             'remote_price remote_count remote_extra price count extra source_share actual_share '
             'paid_effect remote_effect interaction rank_change',
    'ranking':'panel h subset model groups tied hits expected wins ties losses changed price_hits '
              'regret informative pairs concordance macro mae rmse',
    'risk':'panel h subset model rows positives positive_groups informative pairs concordance '
           'macro top brier',
    'order':'panel h subset model comparisons histories source_ties reversals newly_tied '
            'informative pairs concordance macro',
    'work':'panel h groups sources donors offers direct source augmented profile tbr '
           'evaluation intervention',
    'locks':'panel forecasts labels',
}
FILES=['t27-response-'+k+'.tsv' for k in TITLES]


def exact(v):
    return -v[0],v[2]


def fraction(v):
    return Fraction(v[2],v[1])


def utility(v,bg):
    return bg[0]-v[0]+fraction(v)


def f(x):
    return f'{float(x):.9f}'


def labels(group,step):
    return [exact(z) for z in step['actual']['values']]


def choice(menu,name):
    peak=max(p[name] for v,p,q in menu)
    return [i for i,(v,p,q) in enumerate(menu) if p[name]==peak]


def award(menu,name):
    return menu[choice(menu,name)[0]][0]==max(v for v,p,q in menu)


def ranking(menus,name):
    m=Counter()
    for menu in menus:
        top=choice(menu,name)
        best=max(v for v,s,y in menu)
        value=menu[top[0]][0]
        previous=choice(menu,'source')[0]
        base=menu[previous][0]
        m['tied']+=len(top)>1
        m['hits']+=value==best
        m['expectation']+=sum(menu[j][0]==best for j in top)/len(top)
        m['wins']+=value>base
        m['losses']+=value<base
        m['ties']+=value==base
        m['changed']+=top[0]!=previous
        m['prices']+=value[0]==best[0]
        m['regret']+=best[0]-value[0]
        for _,s,y in menu:
            m['n']+=1
            err=abs(s[name]-float(y))
            m['absolute']+=err
            m['square']+=err**2
    pairs=[[(v,s) for v,s,y in menu] for menu in menus]
    return [len(menus),m['tied'],m['hits'],f(m['expectation']),
            *[m[k] for k in ('wins','ties','losses','changed','prices','regret')],
            *concordance(pairs,name),f(m['absolute']/m['n']),f((m['square']/m['n'])**.5)]


def risk(menus,name):
    eligible=positive=top=0
    loss=[]
    for menu in menus:
        eligible+=len(menu)
        positive+=any(y for y,v in menu)
        if len({y for y,v in menu})>1:
            top+=max(menu,key=lambda r:r[1][name])[0]
        loss.extend((y-v[name])**2 for y,v in menu)
    return [eligible,sum(y for menu in menus for y,v in menu),positive,
            *concordance(menus,name),top,f(sum(loss)/len(loss))]


def order(menus,name):
    cases=Counter()
    changed=[]
    for menu in menus:
        batch=[]
        for (x,a,q),(y,b,r) in combinations(menu,2):
            before=preference(a['source'],b['source'])
            after=preference(x,y)
            if before==after:continue
            cases['pairs']+=1
            cases['broken']+=not before
            cases['reversed']+=bool(before and after)
            cases['new']+=not after
            if after:batch.append(((x,a),(y,b)))
        if batch:changed.append(batch)
    # Pooled concordance over newly discriminating pairs, then macro by history.
    values=[]
    for batch in changed:
        values.append([1+preference(a[name],b[name])*preference(x,y)
                       for (x,a),(y,b) in batch])
    n=sum(map(len,values))
    return [cases['pairs'],len(menus),cases['broken'],cases['reversed'],cases['new'],
            len(values),n,ratio(sum(map(sum,values)),2*n),
            ratio(sum(sum(v)/2/len(v) for v in values),len(values))]


def measure(group,step,donated,forecasts,h,panel,data):
    g=group['g']
    active=uncode(group['active'])
    rights=[uncode(z['packet']) for z in group['items']]
    union=frozenset().union(*rights)
    rows=[]
    events=[]
    m=Counter()
    ranks=labels(group,step)
    original=[exact(v['source']) for v in group['items']]
    for a,b in combinations(range(len(original)),2):
        before=preference(original[a],original[b])
        after=preference(ranks[a],ranks[b])
        m['reversals']+=before*after<0
        m['broken']+=not before and bool(after)
        m['locked']+=bool(before) and not after
    for j,item in enumerate(group['items']):
        old=item['direct']
        src=item['source']
        paid,other,real=(step[k]['values'][j] for k in ('paid','external','actual'))
        f0,fs,fp,fo,fr=map(fraction,(old,src,paid,other,real))
        m['direct']+=fr!=f0
        m['change']+=fr!=fs
        m['chosen']+=fr!=fs and not j
        m['volume']+=fr==fs and real[2]!=src[2]
        price=group['source'][0]-src[0]
        now=step['actual']['bg'][0]-real[0]
        m['equal']+=fr!=fs and price==now
        m['strict']+=now>0
        m['lost']+=bool(fs) and not fr
        m['only']+=fr!=fs and fp==fr and fo==fs
        m['remote']+=fr!=fs and not rights[j]&(active|donated)
        interaction=fr-fo-fp+fs
        m['interaction']+=bool(interaction)
        shift=any(preference(original[j],k)!=preference(ranks[j],r)
                  for k,r in zip(original,ranks))
        if fr!=fs or shift or price!=now or interaction:
            data['shifts'].append([panel,h,g,j,len(active&rights[j]),len(donated&rights[j]),
                                   *old,*src,*paid,*other,*real,
                                   *map(f,(fs,fr,fp-fs,fo-fs,interaction)),int(shift)])
        record=forecasts[g,j,h]
        predictions={k:float(v) for k,v in record.items()
                     if k not in ('group','packet','h') and not k.startswith('risk_')}
        for k,r in [('direct',old),('source',src)]:
            check(abs(predictions[k]-float(utility(r,group[k])))<=1.e-11,'forecast quote drift')
        predictions.update(first=-j,reverse=j)
        truth=utility(real,step['actual']['bg'])
        rows.append((ranks[j],predictions,truth))
        risk={k[5:]:float(v) for k,v in record.items() if k.startswith('risk_')}
        risk.update(persist=0.,source_exposure=float(fs),
                    purchased_overlap=float(bool(active&rights[j])),
                    displacement=abs(float(fs-f0)),
                    tilt_shift=min(1.,abs(predictions['tilt']-predictions['source'])),
                    stable_shift=min(1.,abs(predictions['stable']-predictions['source'])))
        events.append((int(fr!=fs),risk))
    data['groups'].append([panel,h,g,len(rights),len(union),len(active),len(active&donated),
            len((union-active)&donated),step['outside'],
            *[m[k] for k in ('direct','change','equal','chosen','volume','only','remote',
                             'interaction','lost','strict','reversals','broken','locked')],
            int(award(rows,'source')) if rows else '-'])
    return rows,events,rights


def report(archive,dest):
    dest.mkdir(exist_ok=True,parents=True)
    data=defaultdict(list)
    for panel in PANELS:
        src,_=paths(archive,panel)
        frames=load(src/'prefix.json')
        answers=load(src/'labels.json')
        predictions=read(src/'forecast.tsv')
        forecasts={(int(r['group']),int(r['packet']),int(r['h'])):r for r in predictions}
        check(len(forecasts)==len(predictions)==2*sum(len(g['items']) for g in frames),'rows')
        data['locks'].append([panel,digest(src/'forecast.sha256'),digest(src/'labels.sha256')])
        for h in (1,2):
            menus=defaultdict(list)
            events=defaultdict(list)
            work=Counter()
            for group,series in zip(frames,answers,strict=True):
                active=uncode(group['active'])
                donated=frozenset.union(*(uncode(v['donor']) for v in series[:h]))
                step=series[h-1]
                row,risks,rights=measure(group,step,donated,forecasts,h,panel,data)
                for k,v in zip(('direct','source','augmented'),group['bill']):work[k]+=v
                for k in ('profile','tbr','evaluation','diagnosis'):work[k]+=step[k]
                work['offers']+=len(row)
                for key,sel in [('all',range(len(row))),('other',range(1,len(row))),
                                ('no_paid',[j for j,r in enumerate(rights) if not (active|donated)&r]),
                                ('empty_source',range(0 if active else len(row)))]:
                    if not sel:continue
                    menus[key].append([row[j] for j in sel])
                    events[key].append([risks[j] for j in sel])
            for key,choices in menus.items():
                for name in choices[0][0][1]:
                    scores=ranking(choices,name)
                    if name in ('first','reverse'):scores[-2:]=['-','-']
                    data['ranking'].append([panel,h,key,name,*scores])
                    data['order'].append([panel,h,key,name,*order(choices,name)])
                for name in events[key][0][0][1]:
                    data['risk'].append([panel,h,key,name,*risk(events[key],name)])
            data['work'].append([panel,h,len(frames),len({r['tree'] for r in frames}),
                     len({r[h-1]['donor'] for r in answers}),
                     *[work[k] for k in ('offers','direct','source','augmented','profile',
                                         'tbr','evaluation','diagnosis')]])
    for name,title in TITLES.items():
        check(all(len(x)==len(title.split()) for x in data[name]),('row width',name))
        table(dest/f't27-response-{name}.tsv',title,data[name])


if __name__=='__main__':
    report(*(Path(x).resolve() for x in sys.argv[1:3]))
