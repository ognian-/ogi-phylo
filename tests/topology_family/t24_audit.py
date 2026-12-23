"""Independently recover every T24 native menu, forecast and physical continuation."""
from collections import Counter,defaultdict

from a15_founder import check,parse
from a15_founder_native import read,digest
from t18_policy import price
from t20_menu import encode
from t21_menu import uncode
from t22_audit import physical,native
from t23_forecast import forecast,NONE
from t24_live import ARMS,PACKETS,STAGES,SEATS,frames
from t24_predict import neutral_four,predict


def audit(e,out,name):
    folder=out/name
    base,bank,history=frames(e,out,name)
    views={r["key"]:r for r in read(folder/"witnesses.tsv")}
    visible={k:physical(e,r)for k,r in views.items()}
    donors={r["source"]:r for r in read(folder/"donors.tsv")}
    for d in donors.values():
        k=d["key"]
        check(visible[k]==physical(e,d)and views[k]["price"]==d["after"]and
              views[d["source"]]["price"]==d["price"],"donation mismatch")
    paths=defaultdict(list)
    for r in read(folder/"runs.tsv"):
        paths[r["method"]].append(r)
    check(tuple(paths)==ARMS,"missing policy")
    assets={(r["method"],int(r["wave"])):r for r in read(folder/"events.tsv")}
    signals={(r["method"],int(r["wave"])):r for r in read(folder/"signals.tsv")}
    packages=read(folder/"bundles.tsv")
    free={m:bank if m in ("bank","full")else base for m in paths}
    held={m:NONE for m in paths}
    bills=defaultdict(Counter)
    charts={}
    def solve(label,idx,jobs):
        bids={k:(v,NONE,0)for k,v in jobs.items()if v not in charts}
        for m,(tree,paid,p,w)in native(e,folder,label,idx,bids).items():
            v=jobs[m]
            if v not in charts:
                value,n,_=price(e,v)
                check(not paid and value==p and tree<=v,"bad canonical chart")
                charts[v]=tree,p,n,w
    forks={}
    observations=[]
    plan=None
    for i in range(max(map(len,paths.values()))):
        asks={}
        menus={}
        labels={}
        for m,steps in paths.items():
            if i>=len(steps):
                continue
            r=steps[i]
            event=assets[m,i]
            bill=bills[m]
            released,paid=map(uncode,(event["released"],event["bought"]))
            check(len(paid)==int(r["bought"])and len(released)==int(r["release"])
                  and i==int(r["wave"])and int(r["done"])==(i+1==len(steps)),"bad wave")
            if i:
                d=donors[paths["base"if m=="bank"else m][i-1]["key"]]
                check(d["source"]==r["source"]and d["key"]==r["donor"]and
                      d["after"]==r["physical"]and r["before"]==steps[i-1]["price"],
                      "changed physical source")
                fresh=visible[r["donor"]]-free[m]
                check(fresh&held[m]==released and len(fresh)==int(r["fresh"]),"bad absorption")
                free[m]|=fresh
                held[m]-=released
                stop=(i+1==len(paths["base"])if m=="bank"else
                      not fresh and not paid and r["key"]==r["source"])
                check(stop==bool(int(r["done"]))and
                      int(r["price"])<=min(int(r["before"]),int(d["after"])),"premature exit")
                bill.update(profile=int(d["profile"]),tbr=int(d["tbr"]))
            current=free[m]|held[m]
            room=SEATS-len(held[m])
            check(paid<=bank-current and len(paid)<=room==int(r["slots"]),"overspending")
            signal="-"
            want=NONE
            issue=not i and m not in ("base","bank","full")
            if i and room and bank-current:
                issue=m=="recycle" and bool(released)
                if released and m in ("local","gate"):
                    f=forecast(e,e.read(parse(d["clades"])),history,current,room,"trim")
                    signal=str(f.gain)
                    bill["screen"]+=f.work
                    rec=signals[m,i]
                    check(list(rec.values())[3:]==list(map(str,f.row))+[encode(f.rights)or"-"],
                          "changed adaptive signal")
                    if f.gain>0:
                        if m=="gate":
                            issue=True
                        else:
                            want=f.rights
                if m in PACKETS:
                    if m=="now4"and room>=4 and (not plan or (not plan[1]and i<=3)):
                        section,fee,meta=neutral_four(e,e.read(parse(d["clades"])),history,current)
                        plan=i,section,fee
                        observations.append([name,i,d["key"],*meta,fee,encode(section)or"-"])
                    if plan:
                        start,section,fee=plan
                        if i==start:
                            bill["screen"]+=fee
                        if i==start+int(m!="now4"):
                            rights=section if m!="late3"else frozenset(sorted(section)[:3])
                            want=rights-current
            check(r["signal"]==signal and bool(int(r["quoted"]))==issue,"wrong policy")
            if issue:
                asks[m]=(current,bank-current,room)
            else:
                check(paid==want,"wrong packet")
            labels[m]=paid
            held[m]|=paid
            menus[m]=current|paid
            check(len(held[m])==int(r["pending"])and len(menus[m])==int(r["rules"]),
                  "unbalanced ownership")
        quotes=native(e,folder,"ask",i,asks)
        solve("chart",i,menus)
        once=paths["once"][i]if i<len(paths["once"])else None
        if once:
            stages=([STAGES[i]]if i in STAGES else [])+(["stop"]if int(once["done"])else [])
            for stage in stages:
                menu=menus["once"]
                _,p,n,_=charts[menu]
                k=once["key"]
                t=e.read(parse(views[k]["clades"]))
                recommendations,sample=predict(e,name,stage,menu,t,p,n)
                saved=read(folder/f"draw-{stage}.tsv")
                check([list(r.values())for r in saved]==[list(map(str,r))for r in sample],
                      "changed prospective draws")
                if i:
                    aq=native(e,folder,"ask","fork-"+stage,
                        {"trace":(menu,bank-menu,SEATS-len(held["once"]))})["trace"]
                    raw,additional,_,fee=aq
                    other=visible[k]if additional else raw
                else:
                    other,fee=quotes["once"][0],0
                choices={r["method"]:r for r in read(folder/f"fork-{stage}.tsv")}
                check(tuple(choices)==(*recommendations,"quote"),"unscheduled arm")
                for arm,r in choices.items():
                    target=r["source"]
                    check(r["canonical"]==k and r["clades"]==views[target]["clades"]and
                          int(r["price"])==p and int(r["count"])==n and int(r["wave"])==i,
                          "wrong frozen fork")
                    if arm=="quote":
                        check(visible[target]==other and int(r["quote"])==fee,"wrong quote")
                    else:
                        v,cost=recommendations[arm]
                        check(v.key.hex()==target and int(r["screen"])==cost,"changed alternative")
                forks[stage]=menu,choices,saved
        for m,v in menus.items():
            r=paths[m][i]
            tree,p,n,work=charts[v]
            bill=bills[m]
            bill["chart"]+=work
            if m in quotes:
                q,pay,value,fee=quotes[m]
                check(pay==labels[m]and p==value and q<=v,"unsupported payment")
                bill["quotes"]+=fee
            if not i and m in ("uniform","expose"):
                selected=forks["open"][1][m]
                bill["screen"]+=int(selected["screen"])
                check(selected["source"]==r["key"],"omitted opening")
            else:
                check(tree==visible[r["key"]],"canonical changed")
            check(p==int(r["price"])and n==int(r["count"]) and
                  all(int(r[k])==bill[k]for k in ("tbr","profile","screen","chart","quotes")),
                  "work or price drift")
    check([list(r.values())for r in packages]==[list(map(str,r))for r in observations],
          "packet drift")
    check(all(int(x["price"])<=int(y["price"])for x,y in
              zip(paths["bank"],paths["base"],strict=True)),"bank inclusion")
    tests=defaultdict(list)
    for r in read(folder/"forks.tsv"):
        tests[r["stage"],r["arm"]].append(r)
    for stage,(view,choices,draws)in forks.items():
        starts={m:r["source"]for m,r in choices.items()}
        if stage=="stop":
            starts.update({"draw"+str(j):r["key"]for j,r in enumerate(draws)})
        current={m:view for m in starts}
        for i in range(max(len(tests[stage,m])for m in starts)):
            menus={}
            for m,k in starts.items():
                branch=tests[stage,m]
                if i>=len(branch):
                    continue
                r=branch[i]
                src=branch[i-1]["key"]if i else k
                d=donors[src]
                fresh=visible[d["key"]]-current[m]
                end=stage!="stop"or(not fresh and r["key"]==src)
                check(d["key"]==r["donor"]and r["physical"]==d["after"]and
                      r["source"]==src and i+1==int(r["offset"])and int(r["fresh"])==len(fresh)
                      and r["profile"]==d["profile"]and r["tbr"]==d["tbr"] and
                      end==(i+1==len(branch))==bool(int(r["done"])),"bad alternative proposal")
                current[m]|=fresh
                menus[m]=current[m]
            solve("check-"+stage,i+1,menus)
            for m,v in menus.items():
                r=tests[stage,m][i]
                check(charts[v]==(visible[r["key"]],int(r["price"]),int(r["count"]),
                                  int(r["grammar"])),"fork price disagreement")
    return paths,forks,tests,[name,len(charts),len(donors),sum(map(len,paths.values())),
                              sum(map(len,tests.values())),sum(len(v[2])for v in forks.values())]
