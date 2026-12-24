"""One-worker derivative confirmation. Run, verify or rebuild without model fitting."""
from collections import Counter,defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory
import sys

from a15_founder import check,table
from a15_founder_native import digest
from t21_menu import uncode
from t25_response_acquire import Physical,writepins,checkpins
from t27_response_frame import HERE,save,load
from t27_response_labels import future,audit_prices,RAW
from t27_response_hazard import NAMES,verify,freeze
from t27_response_prefix import open_prefix,pair,select
from t27_response_report import fraction,exact,choice,f,concordance,risk

TABLES=['t27-response-confirm-'+s+'.tsv' for s in ('groups','risk','bundle','work')]
SCRIPTS=('t27_response_confirm.py','t27_response_labels.py','t27_response_report.py')


def acquire(root,archive):
    verify(root,archive)
    select(root,archive)
    folder=archive/'temporal'
    check(not any(folder.glob('main-*')),'closed confirmation')
    with (folder/'prospective.sha256').open('x') as out:
        out.write(writepins(archive,['forecast.sha256']))
    for g in range(10):
        pair.pair((root,folder,g))
    checkpins(archive,folder/'prospective.sha256')
    verify(root,archive)


def observe(root,archive,dest):
    verify(root,archive)
    select(root,archive)
    folder=archive/'temporal'
    checkpins(archive,folder/'prospective.sha256')
    e=Physical(root,'d10')
    frames=load(archive/'prefix.json')
    answers=[future(e,g,folder) for g in frames]
    save(dest/'labels.json',answers)
    files=['prospective.sha256']+[f'main-{g}/{k}' for g in range(10) for k in RAW]
    (dest/'physical.sha256').write_text(writepins(folder,files))
    print('T27 derivative scalar checks',audit_prices(root,frames,answers),flush=True)


def control(menus,name):
    n=tied=hits=wins=draws=losses=price=regret=0
    expected=0.
    for menu in menus:
        top=choice(menu,name)
        best=max(y for y,v,z in menu)
        y=menu[top[0]][0]
        base=menu[choice(menu,'source')[0]][0]
        n+=1
        tied+=len(top)>1
        hits+=y==best
        expected+=sum(menu[j][0]==best for j in top)/len(top)
        price+=y[0]==best[0]
        regret+=best[0]-y[0]
        wins+=y>base
        draws+=y==base
        losses+=y<base
    return [n,tied,hits,f(expected),price,regret,wins,draws,losses,
            *concordance([[(y,v) for y,v,z in batch] for batch in menus],name)]


def rank_events(batches,name):
    n=positive=0
    expected=0.
    for batch in batches:
        if len(set(y for y,a in batch))<2:continue
        peak=max(a[name] for y,a in batch)
        winners=[y for y,a in batch if a[name]==peak]
        n+=len(winners)>1
        expected+=sum(winners)/len(winners)
    hits=[(y,a[name]>0) for batch in batches for y,a in batch]
    return [*risk(batches,name)[:-1],n,f(expected),sum(u for y,u in hits),sum(y*u for y,u in hits)]


def summary(archive,tables):
    tables.mkdir(exist_ok=True,parents=True)
    frames=load(archive/'prefix.json')
    observations=load(archive/'labels.json')
    groups=[]
    scores=[]
    choices=[]
    work=[]
    for h in (1,2):
        sets=defaultdict(list)
        ranks=defaultdict(list)
        costs=Counter()
        for g,seq in zip(frames,observations,strict=True):
            step=seq[h-1]
            current=step['actual']
            source=uncode(g['tree_rules'])
            active=uncode(g['active'])
            arrived=[uncode(z['donor']) for z in seq[:h]]
            supplied=frozenset.union(*arrived)
            missing=frozenset.union(*(source-t for t in arrived))
            packets=[uncode(p['packet']) for p in g['items']]
            union=frozenset().union(*packets)
            menu=[]
            events=[]
            z=Counter()
            for j,(p,target) in enumerate(zip(g['items'],current['values'],strict=True)):
                values=p['risk'][h-1]
                hazard=values['old_rule']
                central=exact(p['source'])
                y=int(fraction(p['source'])!=fraction(target))
                contact=int(bool(missing&uncode(p['sensitive'])))
                z['strict']+=target[0]<current['bg'][0]
                z['touch']+=contact
                z['detect']+=y*contact
                z['changes']+=y
                z['selected']+=y and not j
                z['no_paid']+=y and not packets[j]&(active|supplied)
                z['any']+=values['ever']
                z['tp']+=y*values['ever']
                events.append((y,dict(values,observed_contact=contact)))
                pick=dict(direct=exact(p['direct']),source=central,
                          low=(central,-hazard),high=(central,hazard),first=-j,reverse=j)
                menu.append((exact(target),pick,None))
            for key,sel in [('all',range(len(menu))),('other',range(1,len(menu))),
                            ('no_paid',[j for j,r in enumerate(packets)
                                        if not r&(active|supplied)])]:
                if not sel:continue
                sets[key].append([events[j] for j in sel])
                ranks[key].append([menu[j] for j in sel])
            groups.append([h,g['g'],len(menu),len(active),len(active&supplied),
                len(supplied&(union-active)),*[z[k] for k in ('strict','changes','selected',
                                         'no_paid','any','tp','touch','detect')]])
            costs['offers']+=len(menu)
            for k,v in zip(('direct','source','tilts'),g['bill']):costs[k]+=v
            for k in ('marginal_work','verified'):costs[k]+=g[k]
            for k in ('profile','tbr','evaluation','diagnosis'):costs[k]+=step[k]
        for key,batches in sets.items():
            for name in (*NAMES,'observed_contact'):
                scores.append([h,key,name,*rank_events(batches,name)])
            for name in ranks[key][0][0][1]:
                choices.append([h,key,name,*control(ranks[key],name)])
        work.append([h,len(frames),len({g['tree'] for g in frames}),
                     len({s[h-1]['donor'] for s in observations}),
                     *[costs[k] for k in ('offers','direct','source','tilts','marginal_work',
                                          'verified','profile','tbr','evaluation','diagnosis')]])
    heads=['h group offers anticipated supplied additional strict changed selected no_paid '
           'ever ever_detected observed observed_detected',
           'h subset model rows positives positive_groups informative pairs concordance macro '
           'top tied expected nonzero detected',
           'h subset model groups tied hits expected price_hits regret wins draws losses '
           'informative pairs concordance macro',
           'h groups sources donors offers direct source tilts marginal_work checked '
           'profile tbr evaluation diagnosis']
    for name,title,rows in zip(TABLES,heads,(groups,scores,choices,work),strict=True):
        check(all(len(x)==len(title.split()) for x in rows),'wrong header')
        table(tables/name,title,rows)


def manifest(archive,tables):
    return ''.join(f'{digest(path/k)}  {kind}/{k}\n' for kind,path,keys in
                 [('archive',archive,['forecast.sha256','labels.json','physical.sha256']),
                  ('source',HERE,SCRIPTS),('tables',tables,TABLES)] for k in keys)


def main(phase,root,campaign,tables):
    archive=campaign/'response/confirmation'
    folder=archive/'temporal'
    if phase in ('open','run'):
        open_prefix(root,archive)
        if phase=='open':return
    if phase in ('freeze','run'):
        check(not any(folder.glob('main-*')),'forecast too late')
        freeze(root,archive,archive)
        if phase=='freeze':return
    seal=archive/'results.sha256'
    if phase in ('continue','run'):
        acquire(root,archive)
        observe(root,archive,archive)
        summary(archive,tables)
        seal.write_text(manifest(archive,tables))
    else:
        check(phase in ('check','audit'),'unknown stage')
        verify(root,archive)
        checkpins(folder,archive/'physical.sha256')
        checkpins(archive,folder/'prospective.sha256')
        check(seal.read_text()==manifest(archive,tables),'derivative receipt drift')
        with TemporaryDirectory(dir=archive) as tmp:
            dest=Path(tmp)
            summary(archive,dest)
            for k in TABLES:check(digest(dest/k)==digest(tables/k),('table drift',k))
            if phase=='audit':
                freeze(root,archive,dest)
                observe(root,archive,dest)
                for k in ('forecast.sha256','labels.json','physical.sha256'):
                    check(digest(dest/k)==digest(archive/k),('replay drift',k))
    print('T27 derivative confirmation passed',flush=True)


if __name__=='__main__':
    main(sys.argv[1],*(Path(x).resolve() for x in sys.argv[2:5]))
