"""Audit support, permute identities, replay prices and package the T25 evidence."""
from collections import Counter
from copy import copy
from dataclasses import replace
from itertools import product
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory
import sys

from a15_founder import check, parse, proper, table
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import literal_tree,merged
from t25_response_acquire import HERE,Physical,cases,checkpins,load,prefix
from t25_response_features import features,identity,menu_features,response

TABLES=('results','support','rates','receivers','locks','scale','factors')


def checkpoints(parent):
    for out in (parent,parent/'transfer'):
        checkpins(HERE,out/'code.sha256')
        for k in ('prefix','features','train','forecast','held','report'):
            checkpins(out,out/(k+'.sha256'))
    checkpins(parent,parent/'scale.sha256')
    checkpins(HERE,parent/'transfer/transfer.sha256')
    checkpins(parent/'transfer/expanded',parent/'transfer/expanded/report.sha256')


def invariant(e,folder):
    """Shuffle tip names and child order. All anonymous coordinates must agree."""
    trail,peers=load(e,folder)
    active=merged(peers)
    t=peers[0]
    ops=response(e,t,active,Counter(),True)
    check(ops.keys()<=identity(t),'off-menu operation')
    for gain,diff,act in ops.values():
        u=e.move(t,act)
        check(e.score(t)-e.score(u)==gain,'mispriced neighbor')
    index=list(range(e.n))
    Random('T25-audit').shuffle(index)
    def rename(m):
        return sum(1<<j for i,j in enumerate(index) if m&(1<<i))
    perm=copy(e)
    perm.tips={rename(m):replace(t,mask=rename(m)) for m,t in e.tips.items()}
    def flip(t): return perm.read(frozenset(map(rename,proper(t))))
    before=menu_features(e,trail[-1],peers)
    after=menu_features(perm,flip(trail[-1]),[flip(v) for v in peers])
    check(before==after and identity(t)!=identity(flip(t)),'name dependence')
    return len(ops)


def unpruned(e,active):
    """Independent coefficient extraction with all prices retained."""
    d={m:Counter({(u.profile,0):1}) for m,u in e.tips.items()}
    total={m:1 for m in d}
    work=0
    for m,(a,b) in sorted(active):
        c=d.setdefault(m,Counter())
        total[m]=total.get(m,0)+total[a]*total[b]
        work+=len(d[a])*len(d[b])
        check(work<=2000000,'audit cap')
        for ((x,i),p),((y,j),q) in product(d[a].items(),d[b].items()):
            r,v=e.fitch.join(x,y)
            c[r,i+j+v]+=p*q
    hist=Counter()
    for (x,i),n in d[e.full].items():
        hist[i+e.fitch.join(x,e.fitch.leaves[0])[1]]+=n
    check(sum(hist.values())==total[e.full],'lost coefficient')
    return min(hist),hist[min(hist)]


def replay(root,parent):
    from t25_response_transfer import POP,donors
    experiments={p:Physical(root,p) for p in ('d2','d5','d6','d10')}
    n=ops=0
    seen=set()
    for base,part,groups in ((parent,'train',cases('train')),(parent,'held',cases('held')),
                             (parent/'transfer','held',POP)):
        for g,(p,i) in enumerate(groups):
            e=experiments[p]
            folder=base/part/f'{p}-{i}'
            if part=='held' and i==16: ops+=invariant(e,folder)
            _,peers=load(e,folder)
            for t in peers:
                check((p,t.key) not in seen,'duplicate input')
                seen.add((p,t.key))
            for name in (('outcomes',) if base==parent else ('outcomes','expanded')):
                start=merged(peers if name=='outcomes' else donors(e,base,g))
                rows=read(folder/(name+'.tsv'))
                check(len(rows)==12,'incomplete receipt')
                for j,r in enumerate(rows):
                    if j%2==0:
                        t=peers[j//2]
                        menu=start
                    u=e.read(parse(r['clades']))
                    check(int(r['slot'])==j//2 and int(r['step'])==j%2+1 and
                          t.key.hex()==r['key'] and e.score(t)==int(r['before']) and
                          u.key.hex()==r['donor'] and e.score(u)==int(r['physical']),
                          'mismatched transaction')
                    menu=menu|literal_tree(u)
                    q,c,w=price(e,menu)
                    check((q,c,w)==tuple(int(r[k]) for k in ('recipient','volume','pairs'))
                          and unpruned(e,menu)==(q,c),'wrong score histogram')
                    t=u
                    n+=1
    print('audited',n,'charts',len(seen),'sources',ops,'local prices',flush=True)


def regenerate(root,parent,tmp):
    from t25_response_fit import fit
    from t25_response_report import report
    from t25_response_transfer import prepare,reports
    from t25_response_scale import scale
    fresh=tmp/'replicate'
    prefix(root,fresh)
    features(root,fresh)
    for k in ('prefix.sha256','features.sha256'):
        check(digest(fresh/k)==digest(parent/k),('prefix drift',k))
    fit(root,parent,fresh)
    for k in ('fit.tsv','forecast.tsv'):
        check(digest(fresh/k)==digest(parent/k),('prediction drift',k))
    copy=tmp/'transfer'
    prepare(root,parent,copy)
    check(digest(copy/'forecast.sha256')==digest(parent/'transfer/forecast.sha256'),
          'fresh history drift')
    print('regenerated both forecast manifests',flush=True)
    report(parent,fresh)
    reports(parent/'transfer',copy)
    for a,b in ((parent,fresh),(parent/'transfer',copy),(parent/'transfer/expanded',copy/'expanded')):
        check(digest(a/'report.sha256')==digest(b/'report.sha256'),'table drift')
    print('regenerated exact tariff tables',flush=True)
    scale(root,parent/'transfer',tmp)
    check(digest(tmp/'scale.sha256')==digest(parent/'scale.sha256'),'scale drift')


def publish(parent,dst):
    dst.mkdir(exist_ok=True,parents=True)
    results=[]
    rates=[]
    support=[]
    locks=[]
    for label,base in [('perturbed',parent),('six',parent/'transfer'),
                       ('full',parent/'transfer/expanded')]:
        values=read(base/'results.tsv')
        controls=read(base/'pairs.tsv')
        pairs={(r['cohort'],r['step'],r['method']):r for r in controls if r['vs']=='direct'}
        pairkeys=list(controls[0])[4:]
        for r in values:
            if label!='perturbed' and r['cohort']!='all': continue
            c=pairs[r['cohort'],r['step'],r['method']]
            results.append([label,*r.values(),*[c[k] for k in pairkeys]])
        tariff=read(base/'rates.tsv')
        rates.extend([label,*r.values()] for r in tariff)
        menus=read(base/'menus.tsv')
        collisions=read(base/'collisions.tsv')
        for step in ('1','2'):
            for panel in ['all',*sorted({r['panel'] for r in menus})]:
                if label!='perturbed' and panel!='all': continue
                def take(v):
                    return [r for r in v if r['step']==step and panel in ('all',r['panel'])]
                rows=take(menus)
                support.append([label,panel,step,len(rows),
                    *[sum(int(r[k])>1 for r in rows) for k in ('scores','distinct')],
                    *[sum(int(r[k]) for r in rows) for k in ('score_pairs','joint_pairs',
                                'score_reversals','reversals','recombinations')],
                    *[sum(int(r[k]) for r in take(collisions) if r['block']==b)
                      for b in ('direct','current','anon') for k in ('equal','joint_conflicts')]])
        for name in ('forecast','held','report'):
            if label=='full' and name!='report': continue
            locks.append([label,name,digest(base/(name+'.sha256'))])
    old=read(parent/'transfer/menus.tsv')
    new=read(parent/'transfer/expanded/menus.tsv')
    receipts=[]
    for a,b in zip(old,new,strict=True):
        check((a['seed'],a['step'])==(b['seed'],b['step']),'wrong receiver')
        rg=parent/'transfer/held'/("d10-"+a['seed'])
        def rank(k):
            return [(-int(r['recipient']),int(r['volume']))
                    for r in read(rg/(k+'.tsv')) if r['step']==a['step']]
        x,y=rank('outcomes'),rank('expanded')
        left={j for j,v in enumerate(x) if v==max(x)}
        right={j for j,v in enumerate(y) if v==max(y)}
        def order(u,v): return int(u>v)-int(u<v)
        reverse=sum(order(x[j],x[k])*order(y[j],y[k])<0 for j in range(6) for k in range(j))
        receipts.append([int(a['seed'])-16,a['step'],a['opening'],a['best'],b['best'],
                        a['volume'],b['volume'],len(left),len(right),len(left&right),reverse])
    def save(name,keys,data):
        table(dst/('t25-response-'+name+'.tsv'),keys,data)
    locks.append(['transfer','scale',digest(parent/'scale.sha256')])
    for key in ('scale','factors'):
        (dst/('t25-response-'+key+'.tsv')).write_bytes((parent/(key+'.tsv')).read_bytes())
    save('locks','scope manifest sha256',locks)
    save('results','scope '+' '.join(values[0])+' '+' '.join(pairkeys),results)
    save('rates','scope '+' '.join(tariff[0]),rates)
    save('support','scope panel step menus score_vary joint_vary score_pairs joint_pairs '
         'score_reversals reversals recombinations direct_equal direct_conflicts '
         'current_equal current_conflicts temporal_equal temporal_conflicts',support)
    save('receivers','group step opening six_score full_score six_count full_count six_best '
         'full_best overlap reversals',receipts)


if __name__=='__main__':
    phase=sys.argv[1]
    root,parent,dst=(Path(s).resolve() for s in sys.argv[2:5])
    checkpoints(parent)
    with TemporaryDirectory() as name:
        tmp=Path(name)
        if phase=='publish':
            publish(parent,dst)
        else:
            check(phase in ('check','audit'),'unknown validation mode')
            publish(parent,tmp)
            for k in TABLES:
                filename='t25-response-'+k+'.tsv'
                check(digest(tmp/filename)==digest(dst/filename),('changed publication',k))
            if phase=='audit':
                replay(root,parent)
                regenerate(root,parent,tmp)
    print('T25 response verification passed')
