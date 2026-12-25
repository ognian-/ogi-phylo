"""Quote refills with an optimistic whole-bank bound. Seal before issuing."""
from pathlib import Path
import sys
from a15_founder import Experiment,check
from a15_founder_native import read
from t20_menu import decode
from t28_founders import HERE,manifest,seal
from t28_live_open import words
from t29_live_open import save
from t33_audit import scope
from t34_sets import Queries
from t35_signal import inventory
from t36_forecast import CONSTANT,score
import t36_forecast as prior

METHODS=prior.METHODS+('product','product2','short3','bound')


def value(r,after=False):
    return (*score(r,after),int(r['ordinal']))


def limit(r):
    # Every affordable refill is contained in the relaxed grammar. Only
    # at equal price is its count a ceiling. Purchases cannot create room.
    return int(r['lo']),-int(r['hi']),-int(r['room']),int(r['ordinal'])


def product(r):
    p,n,k,i=value(r)
    return p,n*(1-k),k,i


def choose(group,access,mode,log=None):
    if mode in prior.METHODS:
        return prior.choose(group,access,mode)
    frame=[r for r in group if access=='full' or r['entry']!=CONSTANT]
    check(mode in METHODS and len(frame)==(4 if access=='full' else 3),'bad policy')
    cost=4+sum(int(r['fee']) for r in frame)
    using=mode.startswith('product')
    if using:
        cost+=2*len(frame)
    count={'product':1,'short3':3}.get(mode,2)
    order=sorted(frame,key=product if using else value)
    cost+=3*sum(len(frame)-i-1 for i in range(count))
    if mode=='product':
        return int(order[0]['ordinal']),cost,0
    heard=order[:count]
    cost+=sum(int(r['tariff']) for r in heard)+3*(count-1)
    best=min(heard,key=lambda r:value(r,True))
    if mode=='bound':
        # Visit remaining files in native order. No free comparison of
        # their refill values, no filtering using a later receipt.
        for r in frame:
            if r in order[:2]:
                continue
            cost+=int(r['bound_bill'])+3
            ask=limit(r)<value(best,True)
            if log is not None:
                log.append(dict(trial=r['trial'],access=access,ordinal=r['ordinal'],best=best['ordinal'],
                                bill=r['bound_bill'],quote=int(ask),tariff=r['tariff']))
            if ask:
                heard.append(r)
                cost+=int(r['tariff'])+3
                if value(r,True)<value(best,True):
                    best=r
    return int(best['ordinal']),cost,len(heard)


def relax(root,source,quotes):
    path=source/'live'
    menus={(scope(z),z['grammar']):decode(z['names']) for z in read(path/'menus.tsv')}
    banks={scope(z):decode(z['productions']) for z in read(path/'banks.tsv')}
    parents={z['state']:z for z in read(path/'states.tsv') if z['stage']=='repair'}
    items=inventory(root)
    e=Experiment(root)
    solve=Queries(root)
    for r in quotes:
        old=parents[r['parent']]
        k=scope(old)
        menu=menus[k,old['grammar']]|items[r['entry']].grant
        enlarged=menu|banks[k]
        lo,hi,joins=solve(enlarged)
        r.update(lo=lo,hi=hi,relaxed_joins=joins,
                 bound_bill=3*words(e)*(len(menu)+len(banks[k]))+len(e.columns)*joins+3)
        check(limit(r)<=value(r,True),'inadmissible refill ceiling')


def forecast(root,source,dest):
    prior.forecast(root,source,dest)
    quotes=read(dest/'quotes.tsv')
    relax(root,source,quotes)
    decisions=[]
    log=[]
    for j in range(0,len(quotes),4):
        group=quotes[j:j+4]
        check([int(r['ordinal'])for r in group]==[1,2,3,4],'unstable native order')
        for access in ('full','remove'):
            for method in METHODS:
                ordinal,bill,n=choose(group,access,method,log)
                if method=='bound':
                    check(ordinal==choose(group,access,'refill')[0],'changed full optimum')
                decisions.append(dict(trial=group[0]['trial'],access=access,mode=method,ordinal=ordinal,
                                      bill=bill,quoted=n))
    save(dest/'quotes.tsv',quotes)
    save(dest/'decisions.tsv',decisions)
    save(dest/'checks.tsv',log)


def receipt(folder,source):
    return (manifest(HERE,['t36_forecast.py','t37_forecast.py','t37_protocol.txt','t37_fitted.json'])+
            manifest(source,['live/raw.sha256'])+manifest(folder,['quotes.tsv','decisions.tsv','checks.tsv']))


def freeze(root,source):
    check(not (source/'extension').exists(),'quotes must precede all archive visits')
    folder=source/'forecast'
    folder.mkdir()
    forecast(root,source,folder)
    seal(folder/'frozen.sha256',receipt(folder,source))
    print('frozen 320 complete returns, bounds and refill prices',flush=True)


if __name__=='__main__':
    freeze(*map(Path,sys.argv[1:]))
