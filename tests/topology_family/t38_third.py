"""Post hoc trigger for a third candidate. The original tickets remain frozen."""
from collections import Counter,defaultdict
from pathlib import Path
import sys
from c38_sources import A36,A37
from t38_forecast import CONSTANT,read,value,save,check,choose

POLICIES=('two','three','tie','room','either')


def decision(rows,access,rule):
    # Reuse the positive-room two-quote baseline including its bill.
    winner,fees,quoted=choose(rows,access,'positive')
    offered=[r for r in rows if access=='full' or r['entry']!=CONSTANT]
    a=min(offered,key=value)
    b=min((r for r in offered if r!=a),key=value)
    eligible=[a,b]
    tied=wide=False
    if rule in ('tie','either'):
        fees+=2
        tied=value(a)[:2]==value(b)[:2]
    # The tie trigger can stop before ranking number three.
    if rule not in ('two','tie') or tied:
        fees+=3*(len(offered)-3)
        c=min((r for r in offered if r not in (a,b)),key=value)
        if not tied and rule in ('room','either'):
            fees+=2
            wide=int(c['room'])>max(int(a['room']),int(b['room']))
        if tied or wide or rule=='three':
            fees+=1+3
            if int(c['room']):
                fees+=int(c['tariff'])
                quoted+=1
            best=next(r for r in eligible if int(r['ordinal'])==winner)
            if value(c,bool(int(c['room'])))<value(best,bool(int(best['room']))):
                winner=int(c['ordinal'])
            eligible.append(c)
    paid=tuple(int(r['ordinal'])for r in eligible if int(r['room']))
    check(len(paid)==quoted,'unbilled refill')
    return winner,fees,paid,len(eligible)==3


def run(root,src,dest):
    ledger=[]
    exceptions=[]
    for year,path in ((36,root/A36/'temporal'),(37,root/A37/'temporal'),(38,src)):
        quotes=read(path/'forecast/quotes.tsv')
        check(len(quotes)==320,'wrong pool')
        total=defaultdict(Counter)
        for pos in range(0,len(quotes),4):
            rows=quotes[pos:pos+4]
            trial=rows[0]['trial']
            panel=trial.split('-')[0]
            check(panel in ('fresh','reserve')and all(r['trial']==trial for r in rows),'bad trial')
            for access in ('full','remove'):
                menu=sorted((r for r in rows if access=='full' or r['entry']!=CONSTANT),key=value)
                first,second,third=menu[:3]
                best=min(menu,key=lambda r:value(r,True))
                if menu.index(best)>=2:
                    exceptions.append(dict(history=year,trial=trial,access=access,rank=1+menu.index(best),
                        first=first['entry'],second=second['entry'],winner=best['entry'],
                        count1=first['count'],count2=second['count'],count3=third['count'],
                        room1=first['room'],room2=second['room'],room3=third['room'],
                        paid1=first['new_count'],paid2=second['new_count'],paid3=third['new_count']))
                for policy in POLICIES:
                    result=decision(rows,access,policy)
                    answer,fees,paid,third_read=result
                    # Re-evaluate without any unbought outcomes, even
                    # when the policy has the correct winner.
                    pruned=[]
                    for r in rows:
                        keep={'ordinal','entry'}
                        if r in menu:keep.update(('price','count','room','fee'))
                        if int(r['ordinal'])in paid:keep.update(('new_price','new_count','new_room','tariff'))
                        pruned.append({k:r[k]for k in keep})
                    check(decision(pruned,access,policy)==result,'read unpaid quote')
                    right=answer==int(best['ordinal'])
                    for group in ('all',panel):
                        total[group,access,policy].update(cases=1,third=int(third_read),quotes=len(paid),
                                                          bill=fees,missed=int(not right))
        for (group,access,rule),c in total.items():
            ledger.append(dict(history=year,panel=group,access=access,rule=rule,**c))
    base={(s['panel'],s['access']):s for s in read(dest/'t38-orders.tsv')if s['mode']=='positive'}
    for r in ledger:
        if r['history']==38 and r['rule']=='two':
            old=base[r['panel'],r['access']]
            check((r['cases']-r['missed'],r['bill'],r['quotes'])==tuple(int(old[k])
                  for k in ('winner','bill','quoted')),'changed two-quote control')
    save(dest/'t38-third.tsv',ledger)
    save(dest/'t38-outside.tsv',exceptions)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:4]))
