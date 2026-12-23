"""Reconstruct T25 decisions and validate chart requests, receipts and accounts."""
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory
from a15_founder import check,parse,table
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import merged
from t20_menu import encode
from t21_menu import uncode
from t22_audit import physical,native
from t23_forecast import forecast,NONE
from t23_live import SEATS,SIGNAL
from t24_live import POOL
from t24_predict import neutral_four,predict
from t25_acquire import START,GROUPS
from t25_install import ASKS,DECISIONS,MODES,dictionary,select
from t25_live import ARMS,queue,seal
from t25_paths import paths
from t25_recombine import recombine


def same(path,header,rows):
    with TemporaryDirectory()as d:
        repro=Path(d)/path.name
        table(repro,header,rows)
        check(digest(repro)==digest(path),f"changed {path.name}")


def interventions(e,root,out):
    check((out/"live.sha256").read_text()==seal(out),"live protocol mismatch")
    history=read(out/"lineages.tsv")
    check(len({r["key"]for r in history})==12*GROUPS,"duplicate physical keys")
    rank=dictionary(root)
    choices=[]
    asks=[]
    original={}
    for r in history:
        u=e.read(parse(r["clades"]))
        s,i=int(r["seed"]),int(r["step"])
        src=out/"parents"/str(s)/(str(i)if i else "direct")/"witness.pb"
        check(r["sha256"]==digest(src) and e.score(u)==int(r["score"]) and
              u.key.hex()==r["key"],"bad prefix literal")
        if i==1:
            a,b=select(e,r,rank)
            choices+=a
            asks+=b
            original[s]=u
    same(out/"choices.tsv",DECISIONS,choices)
    same(out/"asks.tsv",ASKS,asks)
    decisions={(int(a["seed"]),a["mode"]):a for a in read(out/"choices.tsv")}
    pairs={}
    for g in range(GROUPS):
        folder=out/f"install-{g}"
        donors={d["source"]:d for d in read(folder/"donors.tsv")}
        seen=set()
        for b in read(folder/"offers.tsv"):
            s=int(b["seed"])
            k=s,b["mode"]
            a=decisions[k]
            d=donors[a["key"]]
            seen.add(a["key"])
            t=e.read(parse(a["clades"]))
            v=e.read(parse(d["clades"]))
            check(k not in pairs and START+4*g<=s<START+4*g+4 and
                  t.key.hex()==b["key"]==a["key"] and e.score(t)==int(d["price"]) and
                  v.key.hex()==b["donor"]==d["key"] and e.score(v)==int(d["after"]) and
                  d["after"]==b["physical"] and all(d[c]==b[c]for c in ("profile","tbr")) and
                  price(e,merged([original[s],t,v]))==tuple(int(b[c])for c in ("chart","count","pairs")),
                  "incorrect intervention pairing")
            pairs[k]=a,b
        check(seen==donors.keys(),"extra install")
    check(len(pairs)==4*GROUPS*len(MODES),"missing interventions")
    return pairs


def audit(e,out,g):
    views,results=paths(e,out,g)
    base=out/f"live-{g}"
    records={r["key"]:r for r in read(base/"witnesses.tsv")}
    owners={k:physical(e,r)for k,r in records.items()}
    cache={}
    draws={}
    def named_tree(key):
        if key not in cache:
            cache[key]=e.read(parse(records[key]["clades"]))
        return cache[key]
    donors={d["source"]:d for d in read(base/"donors.tsv")}
    for d in donors.values():
        check(owners[d["key"]]==physical(e,d),"donor literal")
    signals={(r["method"],int(r["wave"])):r for r in read(base/"signals.tsv")}
    bundles={(r["method"],int(r["wave"])):r for r in read(base/"bundles.tsv")}
    asks={}
    for m,policy in ARMS.items():
        free,bank,*_=views[policy.mode]
        if policy.reserve:
            asks[m]=free,bank-free,SEATS
    opened=native(e,base,"ask","open",asks)
    charts={}
    for i in range(max(map(len,results.values()))):
        jobs={m:(p[i].menu,NONE,0)for m,p in results.items()if i<len(p)and p[i].menu not in charts}
        for m,(tree,hold,value,work)in native(e,base,"chart",i,jobs).items():
            v,n,_=price(e,jobs[m][0])
            check(not hold and value==v,"native min")
            charts[jobs[m][0]]=tree,v,n,work
    seen=set()
    locks=[]
    for m,path in results.items():
        policy=ARMS[m]
        _,bank,history,p,d,w=views[policy.mode]
        balance=Counter(profile=p,tbr=d,screen=w)
        stopped=False
        due=None
        trials=None
        for i,x in enumerate(path):
            r,ev=x.row,x.event
            t,v,n,work=charts[x.menu]
            check(t==owners[r["key"]] and (v,n)==(int(r["price"]),int(r["count"])),
                  "price or count")
            balance["chart"]+=work
            signal="-"
            local=packet=planned=NONE
            missing=retry=0
            stall=done=False
            if not i:
                if policy.reserve:
                    _,purchase,best,fee=opened[m]
                    check(purchase==x.bought and best==v,"opening")
                    balance["quotes"]+=fee
                else:
                    check(not x.bought,"unexpected rights")
            else:
                prev=path[i-1]
                prior=int(prev.row["price"])
                src=prev.row["key"]
                if trials:
                    retry,u,fee=trials.popleft()
                    src=u.key.hex()
                    balance["probe"]+=fee
                    if v<prior:
                        trials.clear()
                seen.add(src)
                a=donors[src]
                check(a["price"]==prev.row["price"]==r["before"] and a["after"]==r["physical"]
                      and src==r["source"] and a["key"]==r["donor"] and
                      v<=min(prior,int(a["after"])),"wrong physical handoff")
                balance.update(profile=int(a["profile"]),tbr=int(a["tbr"]))
                room=SEATS-len(x.held)
                if not stopped:
                    if policy.local and int(r["release"]) and room and bank-x.before:
                        f=forecast(e,named_tree(a["key"]),history,x.before,room,"trim")
                        recorded=signals.pop((m,i))
                        check(list(map(str,f.row))==[recorded[c]for c in SIGNAL.split()] and
                              uncode(recorded["packet"])==f.rights,"local screen drift")
                        signal=str(f.gain)
                        if f.gain>0:
                            local=f.rights
                        balance["screen"]+=f.work
                    view=x.before|local
                    if (policy.packet is not None and due is None and i<=3 and
                            room-len(local)>=4 and bank-view):
                        planned,fee,meta=neutral_four(e,named_tree(a["key"]),history,view)
                        packet_row=bundles.pop((m,i))
                        check([packet_row[c]for c in ("donor","eligible","combinations",
                              "origin","graft","fee","rights")]==list(map(str,
                              [a["key"],*meta,fee,encode(planned)or"-"])),"packet screen drift")
                        balance["screen"]+=fee
                        if planned:
                            due=i+policy.packet,planned
                    if due and due[0]==i:
                        remain=due[1]-view
                        missing=len(remain)
                        if missing+len(local)<=room:
                            packet=remain
                check(x.bought==local|packet,"wrong payment")
                stable=(not retry and not x.bought and x.free==prev.free and
                        (not due or due[0]<=i) and r["key"]==src)
                stall=stable and not stopped
                if stall:
                    stopped=True
                    if policy.probe!="off":
                        label=x.menu,r["key"]
                        if label not in draws:
                            draws[label]=predict(e,f"live-{g}","stop",x.menu,named_tree(r["key"]),v,n)
                        choices,pool=draws[label]
                        lock=base/f"draw-{m}.tsv"
                        same(lock,POOL,pool)
                        locks.append(digest(lock)+"  "+lock.name)
                        trials=queue(e,policy.probe,choices,pool)
                        if not trials:
                            balance["probe"]+=choices["uniform"][1]
                done=stable and not trials
            check((r["signal"],int(r["retry"]),int(r["stall"]),int(r["done"]))==
                  (signal,retry,int(stall),int(done)) and done==(i+1==len(path)),
                  "restart drift")
            check((int(r["local"]),int(r["packet"]),int(ev["due"]))==
                  (len(local),len(packet),missing) and
                  (local,packet,planned)==tuple(uncode(ev[k])for k in ("local","packet","planned")),
                  "purchase drift")
            check(all(balance[k]==int(r[k])for k in "profile tbr screen quotes chart probe".split()),
                  "tariff drift")
        check(stopped and not trials,"unfinished trial")
    check(not signals and not bundles and seen==donors.keys() and
          sorted((base/"locks.sha256").read_text().splitlines())==sorted(locks),"orphan records")
    same_stop=[results[m] for m in ("combined","no-retry","single","expose")]
    endpoint=len(results["no-retry"])
    check(all([z.menu for z in p[:endpoint]]==[z.menu for z in same_stop[0][:endpoint]]
              for p in same_stop),"unmatched retry controls")
    print("audited",g,len(charts),len(owners),len(seen),flush=True)
    return {m:[x.row for x in path]for m,path in results.items()},recombine(e,g,results)
