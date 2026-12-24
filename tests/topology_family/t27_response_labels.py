"""Common-donor receiver labels, crossed grants and independent price replay."""
from collections import Counter
from pathlib import Path
import sys

from a15_founder import check,table
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t25_response_acquire import Physical,writepins,checkpins
from t27_response_frame import PRIMARY,EXTRA,HERE,load,save,grant,t26_live
from t27_response_extra import locked

PANELS={'primary':PRIMARY,'repeat':EXTRA}
RAW=('runs.tsv','donors.tsv','events.tsv')


def paths(archive,panel):
    return ((archive,archive.parent/'temporal') if panel=='primary'
            else (archive/'extra',archive/'extra/temporal'))


def verify(root,archive,panel):
    src,folder=paths(archive,panel)
    locked(root,archive,src,folder)
    receipt=folder/'prospective.sha256'
    if panel=='primary':
        check((digest(src/'forecast.sha256')+'  response/forecast.sha256')
              in receipt.read_text().splitlines(),'unbound forecast')
    else:
        checkpins(src,receipt)
        checkpins(HERE,src/'acquire.sha256')


def future(e,group,folder):
    g=group['g']
    path=t26_live.timeline(e,folder,g)
    check([f['wave'] for f in path[:3]]==[1,2,3],'short continuation')
    base=uncode(group['base'])
    active=uncode(group['active'])
    rights=[uncode(p['packet']) for p in group['items']]
    union=frozenset().union(*rights)
    selected=rights[0] if rights else frozenset()
    check(path[0]['tree'].key.hex()==group['tree'] and
          path[0]['menu']==base|selected and active<=selected,'source drift')
    # The four corners use predicted or realized offered rights, crossed
    # with absence or presence of all other donor rules. Cache equal sides.
    known=dict(bg=group['source'],values=[v['source'] for v in group['items']])
    stage=[]
    granted=frozenset()
    total=Counter()
    for r in path[1:3]:
        check(not r['bought'] and e.score(r['donor'])==int(r['row']['physical']),
              'physical path mismatch')
        new=literal_tree(r['donor'])
        granted|=new
        check(r['menu']==base|selected|granted,'unexpected background rights')
        real=grant(e,group,[granted])
        paid=real['values'][0][:2] if rights else list(real['bg'])
        check(list(paid)==[r['price'],r['count']],'wrong selected price/count')
        total['evaluation']+=real['work']
        paidonly=granted&union
        outside=granted-union-base
        if paidonly==active:
            supply=known
            context=real
        else:
            supply=grant(e,group,[paidonly])
            context=grant(e,group,[active|outside])
            total['diagnosis']+=supply['work']+context['work']
        stage.append(dict(donor=encode(new),actual=real,paid=supply,external=context,
                          outside=len(outside),evaluation=total['evaluation'],
                          diagnosis=total['diagnosis'],**{v:int(r['row'][v])-int(path[0]['row'][v])
                                                        for v in ('profile','tbr')}))
    return stage


def collect(root,archive,panel,dest):
    verify(root,archive,panel)
    src,folder=paths(archive,panel)
    e=Physical(root,'d10')
    t26_live.START=PANELS[panel]
    frames=load(src/'prefix.json')
    series=[future(e,g,folder) for g in frames]
    save(dest/'labels.json',series)
    names=[f'main-{g}/{name}' for g in range(10) for name in RAW]+['prospective.sha256']
    (dest/'physical.sha256').write_text(writepins(folder,names))
    (dest/'labels.sha256').write_text(writepins(dest,['physical.sha256','labels.json']))
    print('T27 repriced',panel,len(frames),sum(len(g['items']) for g in frames),flush=True)


def audit_prices(root,frames,labels):
    """Use the ordinary price-only implementation for all distinct corners."""
    e=Physical(root,'d10')
    seen={}
    def scalar(menu):
        if menu not in seen:seen[menu]=price(e,menu)[:2]
        return seen[menu]
    for g,future in zip(frames,labels,strict=True):
        base=uncode(g['base'])
        active=uncode(g['active'])
        rights=[uncode(i['packet']) for i in g['items']]
        union=frozenset().union(*rights)
        def confirm(offers,bg,values):
            q,c=scalar(base|offers)
            check([q,c]==list(bg),'ordinary background')
            for r,v in zip(rights,values,strict=True):
                x,n=scalar(base|offers|r)
                check([x,n,n-(c if q==x else 0)]==v,'ordinary offer')
        for label,offers in [('direct',frozenset()),('source',active)]:
            confirm(offers,g[label],[i[label] for i in g['items']])
        grant_set=frozenset()
        for step in future:
            grant_set|=uncode(step['donor'])
            for k,offers in [('actual',grant_set),('paid',grant_set&union),
                             ('external',active|(grant_set-union))]:
                confirm(offers,step[k]['bg'],step[k]['values'])
    return len(seen)


if __name__=='__main__':
    root,archive=(Path(x).resolve() for x in sys.argv[1:3])
    for panel in sys.argv[3:] or PANELS:
        collect(root,archive,panel,paths(archive,panel)[0])
