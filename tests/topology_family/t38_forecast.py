"""Frozen choices, with explicit fees for first reads and refill probes."""
from collections import Counter
from pathlib import Path
import sys
import t37_forecast as prior
from t37_forecast import (check,read,save,HERE,manifest,seal,CONSTANT,value,Experiment,
                          words,scope,inventory,decode)
from c38_sources import A36,A37

EXTRA=('gate3','gate2','positive','prior2','prior-gate','novel')
METHODS=prior.METHODS+EXTRA
PICKS={'full':('7ecc0f','687a24'),'remove':('687a24','0669e4')}


def train(root):
    for access in PICKS:
        counts=Counter()
        for cohort in (A36,A37):
            group=read(root/cohort/'temporal/forecast/quotes.tsv')
            for j in range(0,len(group),4):
                files=[r for r in group[j:j+4] if access=='full' or r['entry']!=CONSTANT]
                counts[min(files,key=lambda r:value(r,True))['entry']]+=1
        check(sum(counts.values())==160 and
              tuple(k[:6]for k in sorted(counts,key=lambda k:(-counts[k],k))[:2])==PICKS[access],
              'wrong training winners')


def choose(group,access,mode,log=None):
    if mode in prior.METHODS:return prior.choose(group,access,mode)
    frame=[r for r in group if access=='full' or r['entry']!=CONSTANT]
    check(mode in EXTRA and len(frame)==4-int(access!='full'),'bad frame')
    fees=4
    if mode.startswith('prior'):
        fees+=2*len(frame)
        files=[r for r in frame if r['entry'][:6] in PICKS[access]]
        check(len(files)==2,'ambiguous entry')
    elif mode=='novel':
        fees+=sum(int(r['scan'])for r in frame)+3*(2*len(frame)-3)
        files=sorted(frame,key=lambda r:(-int(r['novel']),-int(r['room']),int(r['ordinal'])))[:2]
    else:
        files=frame
    fees+=sum(int(r['fee'])for r in files)+3*(2*len(files)-3)
    # Two stable minimum searches suffice. No sort of the other files.
    x=min(files,key=value)
    y=min((r for r in files if r is not x),key=value)
    ask=True
    if mode in ('gate3','gate2','prior-gate'):
        fees+=4
        tight=mode=='gate2'
        ask=int(x['price'])!=int(y['price']) or (
            int(x['count'])<=(2 if tight else 3)*int(y['count'])
            and int(y['room'])>=int(x['room'])+int(tight))
    accepted=[]
    pick=x
    before=fees
    if ask:
        fees+=2+3
        for r in (x,y):
            if int(r['room']):
                accepted.append(int(r['ordinal']))
                fees+=int(r['tariff'])
        def paid(r):
            return value(r,int(r['ordinal'])in accepted)
        if paid(y)<paid(x):pick=y
    if log is not None:
        log.append(dict(trial=x['trial'],access=access,mode=mode,read=len(files),initial=before,
                     pool=','.join(str(r['ordinal'])for r in files),first=x['ordinal'],second=y['ordinal'],
                     trigger=int(ask),quoted=len(accepted),heard=','.join(map(str,accepted))or '-',
                     cost=fees-before,ordinal=pick['ordinal']))
    return int(pick['ordinal']),fees,len(accepted)


def screen(root,source,quotes):
    path=source/'live'
    menus={(scope(z),z['grammar']):decode(z['names']) for z in read(path/'menus.tsv')}
    parents={z['state']:z for z in read(path/'states.tsv') if z['stage']=='repair'}
    items=inventory(root)
    width=3*words(Experiment(root))
    for r in quotes:
        old=parents[r['parent']]
        menu=menus[scope(old),old['grammar']]
        grant=items[r['entry']].grant
        scan=int(r['gate'])+width*(len(grant)+len(menu)+int(old['pending']))+4
        r.update(scan=scan,novel=len(grant-menu))
        if not int(r['room']):
            check(value(r)==value(r,True) and r['grammar']==r['new_grammar'] and
                  r['payment']==r['new_payment'] and not int(r['buy'],16),'zero room changed')


def audit_read(group,access,mode,record,choice):
    allowed=set(map(int,record['pool'].split(',')))
    refills=set() if record['heard']=='-' else set(map(int,record['heard'].split(',')))
    # Erase every unread field. Even a different comparison or charge
    # depending on one of these fields now fails the replay.
    basic={'entry','ordinal'}
    limited=[]
    for r in group:
        keys=basic.copy()
        if mode=='novel' and (access=='full' or r['entry']!=CONSTANT):keys.update(('room','scan','novel'))
        if int(r['ordinal'])in allowed:keys.update(('price','room','count','fee'))
        if int(r['ordinal'])in refills:keys.update(('new_price','new_room','new_count','tariff'))
        limited.append({k:r[k]for k in keys})
    check(choose(limited,access,mode)==choice,'unpaid field')


def forecast(root,source,dest):
    train(root)
    prior.forecast(root,source,dest)
    quotes=read(dest/'quotes.tsv')
    screen(root,source,quotes)
    log=[]
    decisions=read(dest/'decisions.tsv')
    for j in range(0,len(quotes),4):
        group=quotes[j:j+4]
        for access in PICKS:
            for mode in EXTRA:
                result=choose(group,access,mode,log)
                audit_read(group,access,mode,log[-1],result)
                pick,fee,n=result
                decisions.append(dict(trial=group[0]['trial'],access=access,mode=mode,
                                      ordinal=pick,bill=fee,quoted=n))
    save(dest/'quotes.tsv',quotes)
    save(dest/'decisions.tsv',decisions)
    save(dest/'sensitivity.tsv',log)


def receipt(folder,source):
    return (manifest(HERE,['t36_forecast.py','t37_forecast.py','t38_forecast.py','t38_protocol.txt',
                          't38_fitted.json','t38_depth.json'])+manifest(source,['live/raw.sha256'])+
            manifest(folder,['quotes.tsv','decisions.tsv','checks.tsv','sensitivity.tsv']))


if __name__=='__main__':
    root,source=map(Path,sys.argv[1:3])
    check(not (source/'extension').exists(),'quotes must precede all archive visits')
    folder=source/'forecast'
    folder.mkdir()
    forecast(root,source,folder)
    seal(folder/'frozen.sha256',receipt(folder,source))
    print('frozen 320 complete returns and cheaper alternatives',flush=True)
