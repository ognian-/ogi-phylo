"""Price source-conditioned packet shares and alternate overlap measures."""
from collections import Counter
import json
from pathlib import Path
import sys

from a15_founder import check,table
from a15_founder_native import digest
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t25_response_acquire import Physical,writepins,checkpins
from t26_response_core import HERE,conditional,summary,units,bits,history_signals,save
import t26_live

OLD='larch3-A26-B26.aSa3Lwr5'
PRIMARY=49101
EXTRA=50101
SCREEN=('t27_response_frame.py','t26_response_core.py','t26_live.py','t25_response_acquire.py')


def load(p):
    return json.loads(p.read_bytes())


def partitions(e,arcs,source,stable,bill):
    """Integer topology partition functions, also verifying the ordinary count."""
    memo={(m,v.profile):(1,1,1) for m,v in e.tips.items()}
    for m,z,a,x,b,y in reversed(arcs):
        rule=m,(a,b)
        i,j,k=memo[a,x]
        p,q,r=memo[b,y]
        u,v,w=memo.get((m,z),(0,0,0))
        memo[m,z]=(u+i*p,v+((j*q)<<int(rule in source)),w+((k*r)<<int(rule in stable)))
    bill['mask_products']+=3*len(arcs)
    bill['scans']+=2*len(arcs)
    return [sum(t[j] for (m,z),t in memo.items() if m==e.full) for j in range(3)]


def score(a):
    return [a['score'],a['count'],a['extra']]


def features(e,key,history,menu,tree,donor,first,options):
    base=menu-first
    source=literal_tree(tree)
    check(source<=menu and (not options or first==options[0]),'source or first packet')
    check((options or not first) and len(set(options))==len(options) and
          all(len(q)==4 and not q&base for q in options),'opening intrusion')
    direct=Counter()
    main=Counter()
    more=Counter()
    history=[literal_tree(t) for t in history]+[literal_tree(donor)]
    sources=[(u,{m for m,x in u}) for u in history]
    observed=Counter(r for u in history for r in u)
    stable={r for r in source if 2*observed[r]>=len(history)}
    more['scans']+=sum(map(len,history))+len(source)
    main['scans']+=len(source)
    old=conditional(e,base,(),direct)
    free=base|source
    now=conditional(e,free,(),main,True)
    prior=partitions(e,now[3],source,stable,more)
    check(prior[0]==now[1],'baseline count')
    items=[]
    for j,r in enumerate(options):
        a,d,_=summary(e,base,r,old,direct)
        b,v,arcs=summary(e,free,r,now,main)
        if not j:check(a['score']==e.score(tree),'opening source')
        weighted=partitions(e,arcs,source,stable,more)
        check(weighted[0]==b['count'],'packet count')
        shares=[1-p/q if b['score']==now[0] else 1. for p,q in zip(prior,weighted)]
        check(abs(shares[0]-v[3])<1e-12 and min(shares)>=0,'invalid shares')
        terms=history_signals(r,sources,more)+history_signals(r-source,sources,more)
        marks={m for m,x in r}
        support=[sum((m in spans) for m in marks) for u,spans in sources]
        levels=[len(source&r),len(stable&r),len(marks),
                max(support,default=0),min(support,default=0)]
        items.append(dict(packet=encode(r),direct=score(a),source=score(b),
                          d=d+v+[len(source&r)],t=terms+levels+[x-y for x,y in zip(v,d)],
                          tilt=shares[1:]))
    return dict(g=key,tree=tree.key.hex(),base=encode(base),active=encode(source-base) or '-',
                direct=old[:2],source=now[:2],items=items,
                bill=[units(e,b) for b in (direct,main,more)])


def opening(e,folder,g):
    history,menu,t,donor,held,first=t26_live.load(e,folder,g)
    options=t26_live.packets(e,folder,g)[:8]
    return features(e,g,history,menu,t,donor,first,options)


def grant(e,row,donations):
    """Actual background and all counterfactual recipients, unmodified global donations."""
    base=uncode(row['base'])|frozenset.union(*donations)
    bill=Counter()
    bg=conditional(e,base,(),bill)
    values=[score(summary(e,base,uncode(v['packet']),bg,bill)[0]) for v in row['items']]
    return dict(bg=bg[:2],values=values,work=units(e,bill))


def history(root,dest):
    dest.mkdir(exist_ok=True,parents=True)
    old=root/OLD
    e=Physical(root,'d10')
    train=[]
    for name,start in [('temporal',46101),('confirmation',48101)]:
        t26_live.START=start
        folder=old/name
        check(t26_live.seal(folder)==(folder/'opening.sha256').read_text(),'T26 opening drift')
        if start==46101:
            checkpins(old/'response',old/'response/labels.sha256')
            labels=load(old/'response/labels.json')
        else:
            labels=load(old/'response/confirmation/outcomes.json')
        for g in range(10):
            row=opening(e,folder,g)
            series=[]
            for h in range(2):
                r=labels[g][h]
                if start==46101:
                    series.append(dict(bg=[r['score'],r['count']],values=[score(v) for v in r['items']]))
                else:
                    base=uncode(row['base'])|frozenset.union(*(uncode(z['grant']) for z in labels[g][:h+1]))
                    q,c=conditional(e,base,(),Counter())[:2]
                    check(q==r['background'],'old price')
                    series.append(dict(bg=[q,c],values=[[-a,n+(c if -a==q else 0),n]
                                                         for a,n in r['winner']]))
                check(len(series[-1]['values'])==len(row['items']),'training width')
            train.append([row,series])
        print('T27 training',start,len(train),flush=True)
    save(dest/'train.json',train)
    (dest/'training.sha256').write_text(writepins(old,[
        'temporal/opening.sha256','confirmation/opening.sha256','response/labels.json',
        'response/confirmation/outcomes.json']))
    (dest/'frame.sha256').write_text(writepins(HERE,SCREEN))


if __name__=='__main__':
    history(*(Path(x).resolve() for x in sys.argv[1:3]))
