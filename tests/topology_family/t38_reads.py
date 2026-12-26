"""Separate missing names, lossy codes and paid initialization."""
from collections import defaultdict,Counter
from functools import reduce
from hashlib import sha256
from operator import xor
from pathlib import Path
import sys
import t37_reads as old
from a15_founder_native import read
from t29_live_open import save
from c38_sources import A35,A36,A37,HERE
from optimal import check

STUDIES=(A35,A36,A37)


def code(key,bits):
    return 1+int.from_bytes(sha256('/'.join(key).encode()).digest()[:8])%((1<<bits)-1)


def vocab(root):
    return sorted({(r['kind'],r['production'])for tag in STUDIES for r in
                   read(root/tag/'temporal/live/rights.tsv')})


def run(root,src,dest):
    keys=vocab(root)
    masks=[sum(1<<j for j,q in enumerate(keys)if code(q,2)>>b&1)for b in range(2)]
    pool={k:(keys,masks)for k in ('count','room','all')}
    old.run(root,src,dest,38,STUDIES,(('vocabulary',pool),))
    desk=src/'live'
    scope=lambda r:(r['group'],r['lane'])
    names=defaultdict(dict)
    for r in read(desk/'rights.tsv'):
        kind=r['kind']
        bit=int(r['bit'],16)
        check(bit.bit_count()==1 and (kind,bit)not in names[scope(r)],'duplicate payment address')
        names[scope(r)][kind,bit]=kind,r['production']
    steps={}
    which={}
    for r in read(desk/'states.tsv'):
        tag=r['state']
        current=set()
        for kind,name in (('optional','held'),('inherited','inherited')):
            rest=int(r[name],16)
            while rest:
                bit=rest&-rest
                current.add(names[scope(r)][kind,bit])
                rest-=bit
        check(len(current)==int(r['pending']) and tag not in steps,'payment multiplicity')
        steps[tag]=r,current
        which[r['trial'],r['stage'],r['ordinal']]=tag
    frames=old.history(root,STUDIES)
    panels={k:frozenset(v['all'][0])for k,v in (
            ('fit',old.load(HERE/'t38_fitted.json')),('broad',old.broad(frames)),('vocabulary',pool))}
    costs=defaultdict(Counter)
    contrasts=[]
    hist=defaultdict(Counter)
    reference={(r['model'],r['trial'],r['left'],r['right']):r for r in read(dest/'t38-contrasts.tsv')
               if r['cohort']=='current' and r['target']=='all'}
    for policy in (*panels,'local'):
        for bits in (2,4,8):
            values={}
            for tag,(r,actual)in steps.items():
                key=scope(r)
                index=names[key]
                domain=panels[policy] if policy!='local' else frozenset(index.values())
                panel=r['panel']
                start=r['stage']=='trigger'
                fees=Counter()
                if start:
                    prior=set()
                    live=set()
                    value=0
                    # The slots are the existing paid integer bitmaps.
                    # Include empty words in each nonempty bank.
                    words=sum((max((i.bit_length()for k,i in index if k==s),default=0)+63)//64
                              for s in ('optional','inherited'))
                    fees.update(inits=1,words=words,visits=len(actual),probes=len(actual),
                                dense=len(domain),sparse=words+2*len(actual))
                else:
                    parent=r['parent']
                    check(scope(steps[parent][0])==key,'scope change')
                    prior=steps[parent][1]
                    previous,value=values[parent]
                    live=set(previous)
                    fees.update(edges=1,changes=len(prior^actual))
                for q in sorted(prior^actual):
                    if q not in domain:continue
                    live.symmetric_difference_update([q])
                    v=code(q,bits)
                    value^=v
                    fees['init_flips' if start else 'update_flips']+=v.bit_count()
                check(live==actual&domain and value==reduce(xor,(code(q,bits)for q in live),0),
                      'sparse versus dense')
                values[tag]=live,value
                for p in (panel,'all'):costs[p,policy,bits].update(fees)
            for r in read(dest/'u38-refill.tsv'):
                t=r['trial']
                a,b=(which[t,'purchase',r[z]]for z in ('left','right'))
                panel=steps[a][0]['panel']
                x,u=values[a]
                y,v=values[b]
                need=steps[a][1]^steps[b][1]
                raw=x^y
                check(raw<=need and need and (raw or u==v),'wrong physical difference')
                if policy=='local':check(raw==need,'absent physical right')
                if bits==2 and policy in ('broad','vocabulary'):
                    row=reference[policy,t,r['left'],r['right']]
                    check(bool(raw)==bool(int(row['mask'])) and u^v==int(row['parity']),'coded control')
                count=r['left_count']!=r['right_count']
                room=r['lower']!=r['higher']
                state='omitted' if not raw else 'collision' if u==v else 'retained'
                contrasts.append(dict(trial=t,panel=panel,left=r['left'],right=r['right'],model=policy,
                   bits=bits,count=int(count),room=int(room),distinct=len(need),observed=len(raw),
                   xor=u^v,status=state))
                for p in (panel,'all'):
                    for k,keep in [('all',True),('count',count),('room',room)]:
                        if keep:hist[p,policy,bits,k].update([state])
    save(dest/'t38-aliases.tsv',contrasts)
    save(dest/'t38-distinct.tsv',[dict(panel=p,model=m,bits=b,target=t,pairs=sum(q.values()),
                    retained=q['retained'],collision=q['collision'],omitted=q['omitted'])
            for (p,m,b,t),q in hist.items()])
    save(dest/'t38-starts.tsv',[dict(panel=p,model=m,bits=b,**{k:q[k]for k in
            'inits dense words visits probes sparse init_flips edges changes update_flips'.split()})
            for (p,m,b),q in costs.items()])
    setup=Counter()
    for group in names.values():setup.update(group.values())
    save(dest/'t38-dictionaries.tsv',[dict(model=m,dictionaries=20 if m=='local' else 1,
          definitions=sum(setup.values())if m=='local' else len(panels[m]),
          present=len(setup)if m=='local' else len(panels[m]&setup.keys()))
          for m in (*panels,'local')])


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
