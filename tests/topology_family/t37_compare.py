"""Replay locked forecasters under every matched grammar ceiling."""
from pathlib import Path
from unittest.mock import patch
from collections import Counter,defaultdict
import sys
from optimal import check
from a15_founder_native import read
from t29_live_open import save
from t37_depth import rename
import t36_compare
import t37_forecast


def run(root,src,dest,number=37,model=t37_forecast):
    with patch.multiple(t36_compare,METHODS=model.METHODS,forecast=model.forecast,
                        choose=model.choose,receipt=model.receipt,save=rename(number)):
        t36_compare.campaign(root,src,dest,redo=True)
    ref={(r['trial'],r['access'],r['mode']):r for r in read(dest/'paths.tsv')
         if r['cap']=='unlimited' and r['access']!='local'}
    receipt=src/'forecast'
    groups=defaultdict(Counter)
    charges=defaultdict(Counter)
    for r in read(receipt/'checks.tsv'):
        tag=r['trial'],r['access']
        charges[tag].update(tests=1,fees=int(r['bill']),saved=1-int(r['quote']),
                            avoided=(1-int(r['quote']))*int(r['tariff']))
    for r in read(receipt/'decisions.tsv'):
        k=r['trial'],r['access']
        base=ref[*k,'refill']
        actual=ref[*k,r['mode']]
        if r['mode']=='bound':
            check(actual['winner']==base['winner'] and
                  int(r['quoted'])==4-int(k[1]=='remove')-charges[k]['saved'],'unsafe bound')
        for panel in ('all',base['panel']):
            z=groups[panel,k[1],r['mode']]
            z.update(trials=1,quoted=int(r['quoted']),bill=int(r['bill']),
                     same=int(actual['ordinal']==base['ordinal']),
                     winner=int(actual['winner']==base['winner']))
            if r['mode']=='bound':
                z.update(charges[k])
    save(dest/f't{number}-orders.tsv',[dict(panel=p,access=a,mode=m,
         **{h:z[h] for h in 'trials quoted bill same winner tests fees saved avoided'.split()})
         for (p,a,m),z in groups.items()])


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
