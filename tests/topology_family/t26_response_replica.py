"""Fresh tied NNI bundles near disjoint uphill rotations on d2/d5/d6."""
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory
import json
import sys

from a15_founder import check,proper,parse,tags,nni,table
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import literal_tree
from t21_acquire import donor
from t24_predict import triples,distribution
from t25_response_acquire import Physical,writepins,checkpins
from t26_acquire import BINARY,TOOL
from t26_response_core import frame,order,save,outcomes,HERE
from t26_response_fit import lock,check_lock

PANELS=('d2','d5','d6')
GROUPS=16
SOURCE=('group seed trial damage retained fallback quote_count chart_pairs probes joins roots '
        'sample_work opening key clades')
PHYSICAL='group step source donor price profile tbr witness clades'


def make(e,panel,g,seen):
    """Choose tied alternatives without using any downstream physical labels.

    Only neutral neighbors and higher-cost fallback trees are disclosed
    to the forecast. Never supply the clean ancestor or its damaging path.
    """
    seed=47101+g
    start=e.work.copy()
    tries=charts=scans=0
    def quote(menu):
        nonlocal tries,charts
        tries+=1
        q,c,w=price(e,menu)
        charts+=w
        return q
    for attempt in range(12):
        key=f'T26-response/{panel}/{seed}/{attempt}'
        rng=Random(key)
        t=e.resolve(key)
        # Keep disjoint neighborhoods with two equally costly bad
        # resolutions. One becomes current, one becomes a neutral peer.
        moves=list(triples(t))
        rng.shuffle(moves)
        locations=[]
        touched=0
        for p,c,s in moves:
            if len(locations)==4+2*(g%4): break
            scans+=1
            if p.mask&touched or p.mask.bit_count()>20:continue
            u=e.move(t,(c.left.mask,s.mask))
            v=e.move(t,(c.right.mask,s.mask))
            if e.score(u)>e.score(t) and e.score(u)==e.score(v):
                t=u
                touched|=p.mask
                locations.append((p.mask,(s.mask,c.right.mask)))
        if len(locations)<4:continue
        score=e.score(t)
        active=literal_tree(t)
        raw=list(nni(t))
        rng.shuffle(raw)
        history=[]
        # Supply worse alternatives above some affected edges. A richer
        # receiver can convert impossibility into a finite avoidance cost.
        for region,_ in locations[::2]:
            for act,old,_ in raw:
                scans+=1
                if old!=region:continue
                u=e.move(t,act)
                if e.score(u)<=score: continue
                view=active|literal_tree(u)
                if quote(view)==score:
                    history.append(u)
                    active=view
                    break
        fallback=len(history)
        pool=[]
        for region,act in locations:
            u=e.move(t,act)
            check(e.score(u)==score,'non-neutral partner')
            r=literal_tree(u)-active
            if len(r)==2: pool.append((region,r,u,True))
        for act,old,region in raw:
            if len(pool)>=len(locations)+8:break
            scans+=1
            if region&touched or region.bit_count()>20:continue
            u=e.move(t,act)
            if e.score(u)!=score:continue
            r=literal_tree(u)-active
            if len(r)==2:pool.append((region,r,u,False))
        # Deliberately include close/close, close/far and far/far.
        buckets={0:[],1:[],2:[]}
        for (m,x,_,a),(q,y,_,b) in combinations(pool,2):
            scans+=1
            if m&q or len(x|y)!=4:continue
            buckets[a+b].append(x|y)
        offers=[]
        for values in buckets.values():values.sort(key=order,reverse=True)
        for k in (2,1,0,1,0,2,1,0):
            while buckets[k]:
                rights=buckets[k].pop()
                if rights not in offers and quote(active|rights)==score:
                    offers.append(rights)
                    break
        if len(offers)<6:continue
        # The source of both downstream calls is a selector-independent
        # deterministic rank-zero winner of the first bundle's receiver.
        q,count,pick,work=distribution(e,active|offers[0])
        source=pick(0)
        if source.key in seen:continue
        check(e.score(source)==q==score and count>1,'source drift')
        seen.add(source.key)
        history.extend(u for m,r,u,a in pool)
        w=e.work-start
        charge=((w['join']+w['reference']+charts)*len(e.active)
                +scans*((e.n+63)//64)+work)
        row=[g,seed,attempt,len(locations),len(offers),fallback,tries,charts,w['probe'],
             w['join'],w['reference'],charge,score,source.key.hex(),tags(proper(source))]
        return frame(e,g,history,active,t,offers),row
    raise RuntimeError(f'insufficient prefix variety for {panel} {g}')


def build(root,out,panel):
    out.mkdir(parents=True,exist_ok=True)
    check(not (out/'forecast.sha256').exists(),'closed replica')
    e=Physical(root,panel)
    frames=[]
    sources=[]
    seen=set()
    for g in range(GROUPS):
        group,row=make(e,panel,g,seen)
        frames.append(group)
        sources.append(row)
        print('replica',panel,g,*row[3:6],flush=True)
    save(out/'prefix.json',frames)
    table(out/'sources.tsv',SOURCE,sources)
    (out/'replica.sha256').write_text(writepins(HERE,['t26_response_replica.py']))
    (out/'inputs.sha256').write_text(writepins(out,['sources.tsv','replica.sha256']))


def prefix(root,archive):
    check_lock(archive)
    for panel in PANELS:
        out=archive/panel
        build(root,out,panel)
        lock(out,archive)


def call(task):
    root,folder,panel,r=task
    e=Physical(root,panel)
    t=e.read(parse(r['clades']))
    check(t.key.hex()==r['key'] and e.score(t)==int(r['opening']),'wrong physical source')
    records=[]
    with TemporaryDirectory(dir=folder) as name:
        work=Path(name)
        src=work/'opening.pb'
        e.export(t,src)
        for h in (1,2):
            dst=work/str(h)
            u,p,w=donor(e,root/BINARY,src,dst)
            src=dst/'witness.pb'
            records.append([r['group'],h,t.key.hex(),u.key.hex(),e.score(u),p,w,digest(src),
                            tags(proper(u))])
            t=u
    return records


def verify_locks(archive):
    for panel in PANELS:
        out=archive/panel
        check_lock(out)
        checkpins(out,out/'inputs.sha256')
        checkpins(HERE,out/'replica.sha256')


def acquire(root,archive,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,'workers or binary')
    verify_locks(archive)
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for panel in PANELS:
            folder=archive/panel
            tasks=[(root,folder,panel,r) for r in read(folder/'sources.tsv')]
            data=[]
            for rows in pool.map(call,tasks):
                data+=rows
                print('acquired',panel,rows[0][0],flush=True)
            table(folder/'donors.tsv',PHYSICAL,data)


if __name__=='__main__':
    phase=sys.argv[1]
    root,archive=(Path(p).resolve() for p in sys.argv[2:4])
    if phase=='prefix':prefix(root,archive)
    else:
        check(phase=='acquire','unexpected phase')
        acquire(root,archive,int(sys.argv[4]))
