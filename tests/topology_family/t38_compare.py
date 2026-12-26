"""Replay all charges and classify every missed reversal or omitted file."""
from collections import Counter,defaultdict
from pathlib import Path
import sys
import t37_compare
import t38_forecast as model
from t38_forecast import read,save,check,EXTRA,value,CONSTANT,audit_read
from c38_sources import A36,A37


def classify(src):
    rows=read(src/'forecast/quotes.tsv')
    decisions=read(src/'forecast/decisions.tsv')
    issued={(r['trial'],r['access'],r['mode']):r for r in decisions}
    logs={(r['trial'],r['access'],r['mode']):r for r in read(src/'forecast/sensitivity.tsv')}
    for j in range(0,len(rows),4):
        group=rows[j:j+4]
        trial=group[0]['trial']
        for access in ('full','remove'):
            frame=[r for r in group if access=='full' or r['entry']!=CONSTANT]
            best=min(frame,key=lambda r:value(r,True))
            first=min(frame,key=value)
            for mode in EXTRA:
                tag=trial,access,mode
                q=issued[tag]
                r=logs.pop(tag)
                log=[]
                choice=model.choose(group,access,mode,log)
                check({k:str(v)for k,v in log[0].items()}==r and
                      choice==tuple(int(q[k])for k in ('ordinal','bill','quoted')),'trigger lock')
                audit_read(group,access,mode,r,choice)
                x,y=[group[int(r[k])-1] for k in ('first','second')]
                true=value(y,True)<value(x,True)
                ask=bool(int(r['trigger']))
                ok=q['ordinal']==best['ordinal']
                missed=best['ordinal']not in (x['ordinal'],y['ordinal'])
                check(ok==(not missed and (ask or not true)),'unexplained ordering miss')
                yield dict(panel=trial.split('-')[0],trial=trial,access=access,mode=mode,
                  initial=int(r['initial']),refill=int(r['cost']),read=int(r['read']),quoted=int(q['quoted']),
                  global_change=int(first!=best),local_change=int(true),trigger=int(ask),recover=int(ask and true),
                  missed_change=int(not ask and true),outside=int(missed),correct=int(ok))
    check(not logs,'unused sensitivity records')


def train_report(root,dest):
    totals=defaultdict(Counter)
    for label,study in (('36',A36),('37',A37)):
        src=root/study/'temporal'
        quotes=read(src/'forecast/quotes.tsv')
        model.screen(root,src,quotes)
        for j in range(0,len(quotes),4):
            group=quotes[j:j+4]
            for access in ('full','remove'):
                pick=model.choose(group,access,'refill')[0]
                for mode in EXTRA:
                    log=[]
                    choice=model.choose(group,access,mode,log)
                    audit_read(group,access,mode,log[0],choice)
                    totals[label,access,mode].update(n=1,same=int(choice[0]==pick),cost=choice[1],
                                                      quotes=choice[2])
    save(dest/'t38-training.tsv',[dict(history=k,access=a,mode=m,**v)for (k,a,m),v in totals.items()])


def run(root,src,dest):
    t37_compare.run(root,src,dest,38,model)
    train_report(root,dest)
    rows=list(classify(src))
    totals=defaultdict(Counter)
    for r in rows:
        check(r['panel'] in ('fresh','reserve'),'unknown held group')
        for label in ('all',r['panel']):
            q=totals[label,r['access'],r['mode']]
            q['cases']+=1
            q.update({k:v for k,v in r.items()if isinstance(v,int)})
    save(dest/'t38-sensitivity.tsv',[dict(panel=p,access=a,mode=m,**q)for (p,a,m),q in totals.items()])
    save(dest/'t38-trigger.tsv',rows)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
