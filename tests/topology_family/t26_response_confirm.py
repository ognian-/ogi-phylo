"""Reproduce the separate source-only confirmation using standard Python."""
from collections import Counter
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from a15_founder import check,table
from a15_founder_native import digest
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t25_response_acquire import Physical,checkpins
from t26_response_predict import MODELS,SEED,freeze,lock,quote,value
from t26_response_core import HERE,save
from t26_response_report import concordance
import t26_live

OUTPUTS=['t26-response-confirm-'+v+'.tsv' for v in ('cases','rank','work')]


def observe(root,folder,frames,out):
    t26_live.START=SEED
    e=Physical(root,'d10')
    records=[]
    for group in frames:
        g=group['group']
        path=t26_live.timeline(e,folder,g)
        check([z['wave'] for z in path[:3]]==[1,2,3],'short path')
        check(group['tree']==path[0]['tree'].key.hex(),'source key')
        base=uncode(group['base'])
        rights=[uncode(x) for x in group['options']]
        selected=rights[0] if rights else frozenset()
        rows=[]
        totals=0
        for z in path[1:3]:
            rules=literal_tree(z['donor'])
            check(z['row']['donor']==z['donor'].key.hex() and
                  e.score(z['donor'])==int(z['row']['physical']),'bad physical witness')
            base|=rules
            check(z['menu']==base|selected,'admitted grant path')
            bg,offers,fees=quote(e,base,rights)
            paid=(offers[0]['score'],offers[0]['count']) if offers else bg[:2]
            check(paid==(z['price'],z['count']),'native winner price/count')
            totals+=fees
            rows.append(dict(grant=encode(rules),winner=[value(r) for r in offers],
                             background=bg[0],evaluation=totals,**{v:int(z['row'][v])-
                             int(path[0]['row'][v]) for v in ('profile','tbr')}))
        records.append(rows)
    save(out/'outcomes.json',records)
    return records


def choose(menu,name):
    peak=max(v[name] for y,v in menu)
    return [i for i,(y,v) in enumerate(menu) if v[name]==peak]


def report(frames,records,dest):
    dest.mkdir(exist_ok=True,parents=True)
    cases=[]
    ranks=[]
    volume=[]
    for h in (1,2):
        menus=[]
        work=Counter()
        trees=set()
        donors=set()
        for row,series in zip(frames,records,strict=True):
            future=series[h-1]
            rights=[uncode(x) for x in row['options']]
            offered=frozenset().union(*rights)
            claimed=uncode(row['claimed'])
            actual=frozenset.union(*(uncode(x['grant']) for x in series[:h]))
            trees.add(row['tree'])
            donors.add(future['grant'])
            for k in ('direct','source'):work[k]+=row[k]
            for k in ('profile','tbr','evaluation'):work[k]+=future[k]
            work['strict']+=sum(-q[0]<future['background'] for q in future['winner'])
            menu=list(zip(future['winner'],row['scores'],strict=True))
            if menu:
                menus.append(menu)
                best=max(y for y,v in menu)
                picks=[choose(menu,n)[0] for n in ('direct','source')]
                outcomes=picks+[int(menu[j][0]==best) for j in picks]
                work['picked']+=picks[0]!=picks[1]
            else:outcomes=['-']*4
            cases.append([row['group'],h,len(rights),len(offered),len(claimed),
                          len(claimed&actual),len((offered-claimed)&actual),*outcomes])
        for name in MODELS:
            ties=hits=wins=draws=losses=price=regret=0
            chance=0.
            for menu in menus:
                best=max(y for y,v in menu)
                top=choose(menu,name)
                chosen=menu[top[0]][0]
                baseline=menu[choose(menu,'direct')[0]][0]
                price+=chosen[0]==best[0]
                regret+=best[0]-chosen[0]
                ties+=len(top)>1
                hits+=chosen==best
                wins+=chosen>baseline
                draws+=chosen==baseline
                losses+=chosen<baseline
                chance+=sum(menu[j][0]==best for j in top)/len(top)
            ranks.append([h,name,len(menus),price,regret,ties,hits,f'{chance:.6f}',wins,
                          draws,losses,*concordance(menus,name)])
        volume.append([h,len(frames),len(trees),len(donors),sum(map(len,menus)),
                     *[work[k] for k in ('strict','picked','direct','source',
                                        'profile','tbr','evaluation')]])
    table(dest/OUTPUTS[0],'group h options offered source_rights retained extra direct_choice '
                          'source_choice hit_direct hit_source',cases)
    table(dest/OUTPUTS[1],'h model groups price_hits regret tied_top hits uniform_tie_hits wins '
                          'ties losses informative pairs concordance macro',ranks)
    table(dest/OUTPUTS[2],'h groups sources donors offers strict switched direct source profile '
                          'tbr evaluation',volume)


def receipt(folder,archive,tables):
    return ''.join(f'{digest(path/file)}  {kind}/{file}\n'
                   for kind,path,files in [('archive',archive,['forecast.sha256','outcomes.json']),
                        ('source',HERE,['t26_response_confirm.py','t26_response_report.py']),
                        ('acquisition',folder,['t26-confirmation.sha256']),
                        ('tables',tables,OUTPUTS)] for file in files)


def main(phase,root,campaign,tables):
    folder=campaign/'confirmation'
    archive=campaign/'response/confirmation'
    if phase=='freeze':
        freeze(root,folder,archive)
        return
    lock(archive,folder)
    checkpins(folder,folder/'t26-confirmation.sha256')
    checkpins(folder,folder/'archive.sha256')
    check((folder/'forecast.sha256').read_bytes()==(archive/'forecast.sha256').read_bytes(),
          'acquisition used a different forecast')
    check((folder/'opening.sha256').read_text()==t26_live.seal(folder),'unsealed opening')
    frames=json.loads((archive/'forecast.json').read_text())
    target=archive/'results.sha256'
    if phase=='run':
        labels=observe(root,folder,frames,archive)
        report(frames,labels,tables)
        target.write_text(receipt(folder,archive,tables))
    else:
        check(phase in ('check','audit'),'unknown stage')
        check(target.read_text()==receipt(folder,archive,tables),'confirmation drift')
        with TemporaryDirectory(dir=archive) as temp:
            path=Path(temp)
            if phase=='audit':
                freeze(root,folder,path)
                check((path/'forecast.sha256').read_bytes()==(archive/'forecast.sha256').read_bytes(),
                      'forecast drift')
                observe(root,folder,frames,path)
                check(digest(path/'outcomes.json')==digest(archive/'outcomes.json'),'label drift')
            report(frames,json.loads((archive/'outcomes.json').read_text()),path)
            for name in OUTPUTS:check(digest(path/name)==digest(tables/name),'table drift')
    print('T26 source confirmation verified')


if __name__=='__main__':
    main(sys.argv[1],*(Path(x).resolve() for x in sys.argv[2:5]))
