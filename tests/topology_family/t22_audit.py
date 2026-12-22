"""Audit production ownership, physical handoffs, native tariffs and exact counts."""
from collections import Counter,defaultdict
from hashlib import sha256

from a15_founder import check, parse
from a15_founder_native import read
from t18_policy import price
from t19_native import batch,packet,witness
from t20_menu import decode
from t21_menu import uncode
from t22_live import METHODS, SEATS, ZERO


def physical(e,r):
    """Recover a canonical split list directly from the named clades."""
    data=parse(r["clades"])
    check(len(data)==e.n-2,"tip or repeated label")
    frontier={m:m for m in e.tips}
    labels={m:t.key for m,t in e.tips.items()}
    rights=set()
    for m in sorted(data|{e.full}):
        a=frontier.pop(m&-m)
        b=m^a
        check(frontier.pop(b&-b)==b,"nonbinary literal")
        x,y=sorted((a,b))
        rights.add((m,(x,y)))
        labels[m]=sha256(labels[x]+labels[y]).digest()
        frontier[m&-m]=m
    check(labels[e.full].hex()==r["key"],"physical digest")
    return frozenset(rights)


def native(e,folder,kind,wave,jobs):
    if not jobs:
        return {}
    unique=dict.fromkeys(jobs.values())
    path=folder/"native"/f"{kind}-{wave}"
    rows=read(path.with_suffix(".tsv"))
    h=sha256(f"retain-v1 {len(unique)}\n".encode())
    lookup={}
    for task,r in zip(unique,rows,strict=True):
        text,rules=packet(e,*task)
        h.update(text.encode())
        physical_tree,held=witness(e,r,rules,task[0],task[2])
        lookup[task]=(physical_tree,held,int(r["price"]),int(r["work"]))
    check(h.digest()==sha256(path.with_suffix(".in").read_bytes()).digest(),"native input drift")
    return {m:lookup[x]for m,x in jobs.items()}


def audit_case(e,old,out,name,bank):
    folder=out/name
    base=next(decode(r["rules"])for r in read(old/"opens.tsv")if r["case"]==name)
    check(base<=bank,"incomplete proposal bank")
    proposals={r["source"]:r for r in read(folder/"donors.tsv")}
    donors={r["key"]:physical(e,r)for r in proposals.values()}
    witnesses={r["key"]:physical(e,r)for r in read(folder/"witnesses.tsv")}
    tokens={(r["method"],int(r["wave"])):r for r in read(folder/"events.tsv")}
    paths=defaultdict(list)
    for r in read(folder/"runs.tsv"):
        paths[r["method"]].append(r)
    check(tuple(paths)==METHODS,"missing policies or changed order")
    free={m:base for m in METHODS}
    reservations=defaultdict(dict)
    occupancy=defaultdict(Counter)
    charges=defaultdict(Counter)
    charts={}
    prices={}
    def exact(menu):
        if menu not in prices:
            prices[menu]=price(e,menu)[:2]
        return prices[menu]
    for i in range(max(map(len,paths.values()))):
        asking,solving,menus,labels={},{},{},{}
        for m,path in paths.items():
            if len(path)<=i:
                continue
            r=path[i]
            check(int(r["wave"])==i and int(r["done"])==(i+1==len(path)),"early exit")
            event=tokens[m,i]
            released,new,extra=[uncode(event[k])for k in ("released","bought","neutral")]
            checked=occupancy[m]
            account=charges[m]
            pending=reservations[m]
            if i:
                src="base" if m in ("fixed","fixed-recycle") or (
                    m=="switch" and i<len(paths["base"])) else m
                check(r["source"]==paths[src][i-1]["key"],"changed donor")
                d=proposals[r["source"]]
                check(d["key"]==r["donor"] and d["after"]==r["physical"],"donation mismatch")
                added=donors[r["donor"]]-free[m]
                check(len(added)==int(r["fresh"]) and added&pending.keys()==released,
                      "release is not supported by this physical tree")
                free[m]|=added
                account.update({k:int(d[k])for k in ("profile","tbr")})
                done=not added
                if m in ("fixed","fixed-recycle"):
                    done=i+1==len(paths["base"])
                if m=="switch" and i<len(paths["base"]):
                    done=False
                check(done==bool(int(r["done"])),"incorrect convergence")
            for rule in released:
                born=pending.pop(rule)
                checked["released"]+=1
                checked["age"]+=i-born
                checked["next"]+=int(i==born+1)
            active=free[m]|frozenset(pending)
            room=SEATS-(checked["paid"]if m=="locked" else len(pending))
            trigger=(not i and m!="base") or (i and (
                     (m in ("recycle","fixed-recycle","locked","volume") and released) or
                     (m=="eager" and int(r["fresh"]))))
            check(bool(int(r["quoted"]))==bool(room and trigger and bank-active),"query trigger")
            check(len(released)==int(r["release"]) and room==int(r["slots"]) and
                  len(new)==int(r["bought"]) and len(extra)==int(r["extra"]) and
                  not new&extra and new|extra<=bank-active and len(new|extra)<=room,
                  "missing or repeated tokens")
            if int(r["quoted"]):
                asking[m]=(active,bank-active,room)
            elif new or extra:
                raise RuntimeError("unquoted purchase")
            prior,volume=exact(active)
            check((prior,volume)==(int(r["before"]),int(r["count0"])),"entry mismatch")
            labels[m]=new
            checked["paid"]+=len(new|extra)
            checked["refill"]+=len(new|extra)if i else 0
            checked["neutral"]+=len(extra)
            checked["gains"]+=int(r["strict"])if i else 0
            if extra:
                p,n=exact(active|new)
                check(p==int(r["price"]) and n<=int(r["count"]),"worse tie supplementation")
                checked["productive"]+=int(n<int(r["count"]))
            pending.update({r:i for r in new|extra})
            checked["peak"]=max(checked["peak"],len(pending))
            check(len(pending)==int(r["pending"])<=SEATS,"unpaid occupancy")
            menu=active|new|extra
            menus[m]=menu
            if menu not in charts:
                solving[m]=(menu,ZERO,0)
        claims=native(e,folder,"ask",i,asking)
        rebuilt=native(e,folder,"chart",i,solving)
        for m,k in rebuilt.items():
            charts[menus[m]]=k
        for m,menu in menus.items():
            r=paths[m][i]
            account=charges[m]
            price0=int(r["before"])
            if m in claims:
                offered,rights,p,bill=claims[m]
                check(labels[m]==rights,"different paid trace")
            else:
                p,bill=price0,0
            tree,missing,cost,tariff=charts[menu]
            reuse=m in claims and r["extra"]=="0"
            r["reusable"]=int(reuse)
            r["different"]=int(reuse and offered!=tree)
            r["single"]=int(r["quotes"])+int(r["chart"])-occupancy[m]["saved"]-int(reuse)*tariff
            occupancy[m]["saved"]+=int(reuse)*tariff
            account.update(chart=tariff,quotes=bill)
            check(not missing and tree==witnesses[r["key"]] and int(r["rules"])==len(menu)
                  and bill==int(r["quote_work"]) and p==cost==int(r["price"])
                  and price0-p==int(r["strict"]) and (p,int(r["count"]))==exact(menu)
                  and all(int(r[k])==account[k]for k in ("tbr","profile","chart","quotes")),
                  "chart or work disagreement")
    results=[]
    for m,rows in paths.items():
        remaining=free[m]
        p,n=exact(remaining)
        z=rows[-1]
        totals=occupancy[m]
        check(totals["paid"]-totals["released"]==int(z["pending"]),"unreleased slots")
        results.append([name,m,*(totals[k]for k in
            ("paid","peak","refill","neutral","gains","productive","released","next","age")),
            int(z["pending"]),sum(int(r["quoted"])for r in rows),
            p,n,z["price"],z["count"]])
    # A retrospective comparator gives every split in the original
    # bank away for free. On a fixed donor stream this contains every
    # subbank, even the best clairvoyant sequence of purchases.
    views={m:free[m]|bank for m in ("base","adaptive","recycle","volume")}
    source=list(dict.fromkeys(views.values()))
    native_upper=batch(old.parent/"integration/larch3",folder/"native","unlimited",
                       [(e,v,ZERO,0)for v in source])
    for v,(r,t,missing) in zip(source,native_upper,strict=True):
        check(t and not missing and int(r["price"])==exact(v)[0],"full bank price")
    bank_rows=[]
    v0,n0=exact(bank)
    for m,menu in views.items():
        p,n=exact(menu)
        z=paths[m][-1]
        check(p<=int(z["price"]) and (p<int(z["price"]) or n>=int(z["count"])),
              "inconsistent inclusion")
        bank_rows.append([name,m,v0,n0,len(menu),p,n,z["price"],z["count"]])
    return paths,results,len(proposals),len(charts),len(prices),bank_rows
