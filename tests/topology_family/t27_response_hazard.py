"""Prefix-only confirmation. No future donor or T27 label is read."""
from collections import Counter
from math import sqrt
from pathlib import Path
import sys

from a15_founder import check,table,parse
from a15_founder_native import digest,read
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t25_response_acquire import Physical,writepins,checkpins
from t27_response_frame import HERE,OLD,load,save,opening,t26_live,units
from t27_response_prefix import START
from t27_response_influence import counts,amplitudes,extras,dictionary

NAMES=('old_rule','anchored','old_clade','old_size','rare','peak','width','ever','split',
       'state','clade','outside','recent','leverage','exposure','share','displacement',
       'first','reverse','constant')
PINS=('acquire.sha256','historical.sha256','opening.sha256','code.sha256','prefix.json',
      'forecast.tsv','dictionary.tsv')
CODE=('t27_response_hazard.py','t27_response_frame.py','t26_response_core.py',
      't25_response_acquire.py','t19_replan.py','t20_menu.py','t21_menu.py')


def history(e,old):
    histories=[]
    names=[]
    for panel,label,key in [('temporal','response/labels.json','donor'),
                            ('confirmation','response/confirmation/outcomes.json','grant')]:
        names.append(label)
        series=load(old/label)
        for g in range(10):
            file=f'{panel}/open-{g}/runs.tsv'
            names.append(file)
            row,=[r for r in read(old/file) if r['method']=='shortcut' and r['wave']=='1']
            t=e.read(parse(row['clades']))
            check(t.key.hex()==row['key'],'T26 source')
            src=literal_tree(t)
            first,second=[uncode(z[key]) for z in series[g]]
            lost=src-first
            histories.append((src,[lost,lost|(src-second)]))
    return histories,names


def rates(histories):
    predict=dictionary(histories)
    seen=Counter(x for src,lost in histories for x in src)
    missing=[Counter(x for src,lost in histories for x in lost[h]) for h in range(2)]
    def score(coords,h):
        values=predict(coords,h)
        old=missing[h]
        rate=sum(old.values())/sum(seen.values())
        hazard={x:(old[x]+rate)/(seen[x]+1) for x in coords}
        rare=sqrt(sum(v*v/(seen[x]+1) for x,v in coords.items()))
        values.update(rare=rare,peak=max(hazard.values(),default=0.),width=len(coords),
                      ever=int(any(old[x] for x in coords)))
        return values
    return score,[[h+1,sum(seen.values()),sum(old.values()),len(seen),len(old)]
                  for h,old in enumerate(missing)]


def predict(e,folder,g,forecast):
    row=opening(e,folder,g)
    _,_,t,prior,_,_=t26_live.load(e,folder,g)
    source=literal_tree(t)
    base=uncode(row['base'])|source
    bill=Counter()
    root=counts(e,base,bill)
    check(list(root[:2])==list(row['source']),'source misprice')
    for j,item in enumerate(row['items']):
        rights=uncode(item['packet'])
        full=counts(e,base|rights,bill)
        check(list(full[:2])==item['source'][:2],'offer misprice')
        axes=amplitudes(root,full,rights,bill)
        if root[0]==full[0]:
            pre,_,coords=extras(e,base,base|rights,root,full,rights,source,
                                literal_tree(prior),[],bill)
        else:
            pre,coords=dict(anchored=0.,recent=0.,leverage=0.),{}
        item['sensitive']=encode(coords) or '-'
        item['risk']=[]
        a=item['direct']
        b=item['source']
        share=b[2]/b[1]
        for h in range(2):
            values=axes|pre|forecast(coords,h)
            values.update(exposure=item['d'][12],share=share,displacement=abs(share-a[2]/a[1]),
                          first=-j,reverse=j,constant=0)
            check(set(values)==set(NAMES),'risk set')
            item['risk'].append(values)
    row['tree_rules']=encode(source)
    row['marginal_work']=units(e,bill)
    row['verified']=bill['verify']
    return row


def verify(root,archive):
    folder=archive/'temporal'
    checkpins(archive,archive/'forecast.sha256')
    checkpins(HERE,archive/'acquire.sha256')
    checkpins(HERE,archive/'code.sha256')
    checkpins(folder,archive/'opening.sha256')
    checkpins(root/OLD,archive/'historical.sha256')
    check((folder/'opening.sha256').read_text()==t26_live.seal(folder),'live seal drift')


def freeze(root,archive,dest):
    folder=archive/'temporal'
    t26_live.START=START
    check(not (dest/'forecast.sha256').exists(),'closed forecast')
    checkpins(HERE,archive/'acquire.sha256')
    check((folder/'opening.sha256').read_text()==t26_live.seal(folder),'unsealed opening')
    if dest!=archive:(dest/'acquire.sha256').write_bytes((archive/'acquire.sha256').read_bytes())
    (dest/'opening.sha256').write_text(writepins(folder,['opening.sha256']))
    (dest/'code.sha256').write_text(writepins(HERE,CODE))
    e=Physical(root,'d10')
    train,names=history(e,root/OLD)
    (dest/'historical.sha256').write_text(writepins(root/OLD,names))
    forecast,stats=rates(train)
    table(dest/'dictionary.tsv','h seen omitted distinct lost',stats)
    frames=[predict(e,folder,g,forecast) for g in range(10)]
    rows=[]
    for r in frames:
        for j,c in enumerate(r['items']):
            for h,vals in enumerate(c['risk'],1):
                rows.append([r['g'],j,h,*[vals[k] for k in NAMES]])
    save(dest/'prefix.json',frames)
    table(dest/'forecast.tsv','group packet h '+' '.join(NAMES),rows)
    (dest/'forecast.sha256').write_text(writepins(dest,PINS))
    print('T27 derivative lock',len(rows)//2,digest(dest/'forecast.sha256'),flush=True)


if __name__=='__main__':
    root,archive=(Path(x).resolve() for x in sys.argv[1:3])
    freeze(root,archive,archive)
