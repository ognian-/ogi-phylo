"""Reconstruct every price, purchase, canonical trace and shadow treatment."""
from collections import Counter,defaultdict
from hashlib import sha256

from a15_founder import check,parse
from a15_founder_native import read
from t18_policy import price
from t19_native import packet,witness
from t20_menu import encode
from t21_menu import uncode
from t22_audit import physical,native
from t23_forecast import NONE,forecast
from t23_live import METHODS,FIXED,SEATS,TRACE,UNCAPPED,GATES,frames,SIGNAL


def extra_charts(e,folder,views):
    # The shadow evaluation runs once after all policies close.
    if not views:
        return {}
    rows=read(folder/"native/audit.tsv")
    h=sha256(f"retain-v1 {len(views)}\n".encode())
    data={}
    for v,row in zip(views,rows,strict=True):
        text,rules=packet(e,v,NONE,0)
        h.update(text.encode())
        tree,paid=witness(e,row,rules,v,0)
        check(not paid,"payer in shadow")
        data[v]=(tree,paid,int(row["price"]),int(row["work"]))
    check(h.digest()==sha256((folder/"native/audit.in").read_bytes()).digest(),"changed shadows")
    return data


def audit_case(e,root,case):
    folder=root/case
    base,bank,history=frames(e,root,case)
    observations={r["key"]:r for r in read(folder/"witnesses.tsv")}
    visible={k:physical(e,r)for k,r in observations.items()}
    donors={r["source"]:r for r in read(folder/"donors.tsv")}
    for d in donors.values():
        check(visible[d["key"]]==physical(e,d) and d["after"]==observations[d["key"]]["price"]
              and d["price"]==observations[d["source"]]["price"],"physical readback mismatch")
    offers={(r["method"],int(r["wave"])):r for r in read(folder/"events.tsv")}
    signals={(r["method"],int(r["wave"]),r["mode"]):r for r in read(folder/"predictions.tsv")}
    paths=defaultdict(list)
    for r in read(folder/"runs.tsv"):
        paths[r["method"]].append(r)
    check(tuple(paths)==METHODS,"missing policy")
    forecasts={}
    free={m:bank if m in UNCAPPED else base for m in paths}
    pending=defaultdict(dict)
    counters=defaultdict(Counter)
    seen=defaultdict(set)
    bills=defaultdict(Counter)
    charts={}
    prices={}
    shadow={}
    ties={}
    initial=None
    def exact(menu):
        if menu not in prices:
            prices[menu]=price(e,menu)[:2]
        return prices[menu]
    for i in range(max(map(len,paths.values()))):
        asks,solve,menus,labels={},{},{},{}
        for m,path in paths.items():
            if len(path)<=i:
                continue
            r=path[i]
            event=offers[m,i]
            held=pending[m]
            balance=bills[m]
            release,buy=map(uncode,(event["released"],event["bought"]))
            check(i==int(r["wave"])and int(r["done"])==(i+1==len(path)),"early exit")
            if i:
                src=paths["base" if m in FIXED else m][i-1]["key"]
                d=donors[src]
                check(src==r["source"] and d["key"]==r["donor"] and d["after"]==r["physical"],
                      "wrong proposal")
                new=visible[d["key"]]-free[m]
                check(len(new)==int(r["fresh"]) and release==new&held.keys(),"unfunded release")
                free[m]|=new
                for rule in release:
                    age=i-held.pop(rule)
                    counters[m].update(age=age,next=int(age==1),released=1)
                balance.update(profile=int(d["profile"]),tbr=int(d["tbr"]))
                stop=not new and not buy and src==r["key"]
                if m in FIXED:
                    stop=i+1==len(paths["base"])
                check(stop==bool(int(r["done"])),"unexpected termination")
            elif m!="base"and m not in UNCAPPED:
                if initial is None:
                    initial=(buy,r["key"],r["price"])
                check(initial==(buy,r["key"],r["price"]),"different treatment opening")
            current=free[m]|frozenset(held)
            room=SEATS-len(held)
            check(len(buy)==int(r["bought"]) and len(release)==int(r["release"])
                  and room==int(r["slots"]) and len(buy)<=room and buy<=bank-current,
                  "overlap or cap violation")
            act=not i and m!="base" and m not in UNCAPPED
            direct=NONE
            prediction="-"
            if i and room and bank-current:
                act=(m=="eager"and bool(new)) or (bool(release)and (
                    m in ("recycle","trace","trace-pay") or
                    (m=="first"and not balance["prior"])))
                modes=(["trim","whole"]if act and m=="eager" else
                    (["whole"if m=="whole"else "trim"]if release and m in GATES else []))
                for mode in modes:
                    key=mode,r["donor"],current,room
                    if key not in forecasts:
                        incoming=e.read(parse(observations[r["donor"]]["clades"]))
                        forecasts[key]=forecast(e,incoming,history,current,room,mode)
                    f=forecasts[key]
                    saved=signals[m,i,mode]
                    check([saved[x]for x in SIGNAL.split()]==list(map(str,f.row)) and
                          saved["packet"]==(encode(f.rights)or"-"),"prediction drift")
                    if m in GATES:
                        balance["screen"]+=f.work
                        prediction=str(f.gain)
                        if f.gain>=(2 if m=="strong"else 1):
                            if m=="local":
                                direct=f.rights
                            else:
                                act=True
                balance["prior"]+=int(bool(release))
            check(int(r["quoted"])==bool(act) and r["signal"]==prediction,"unsealed recommendation")
            if act:
                asks[m]=(current,bank-current,room)
            else:
                check(buy==direct,"purchase without prescription")
            fast=bool(i and act and m in TRACE and (buy or m!="trace-pay"))
            check(fast==bool(int(r["trace"])),"unbilled chart")
            if i:
                check(int(r["price"])<=min(int(path[i-1]["price"]),int(r["physical"])),
                      "lost incumbent or donor")
            check(exact(current)==(int(r["before"]),int(r["count0"])),"wrong baseline")
            check(not seen[m]&buy,"repeat payment")
            seen[m].update(buy)
            held.update({b:i for b in buy})
            counters[m].update(initial=0 if i else len(buy),extra=len(buy)if i else 0)
            check(len(held)==int(r["pending"])<=SEATS,"reservation overflow")
            menu=current|buy
            menus[m]=menu
            labels[m]=buy
            if fast:
                ties[m,i]=menu
            elif menu not in charts:
                solve[m]=(menu,NONE,0)
        computed=native(e,folder,"ask",i,asks)
        for m,result in native(e,folder,"chart",i,solve).items():
            charts[menus[m]]=result
        for m,menu in menus.items():
            r=paths[m][i]
            balance=bills[m]
            w,p=visible[r["key"]],int(r["price"])
            if m in computed:
                tree,rights,v,tariff=computed[m]
                check(rights==labels[m] and v==p and (p<int(r["before"]))==bool(rights),
                      "quote storage mismatch")
                balance["quotes"]+=tariff
                if m=="eager"and i:
                    shadow[i]=(asks[m][0],menu,tree,tariff)
            if int(r["trace"]):
                check(w==computed[m][0],"wrong tie handoff")
            else:
                tree,paid,value,tariff=charts[menu]
                check(not paid and tree==w and value==p,"wrong canonical tree")
                balance["chart"]+=tariff
            check(exact(menu)==(p,int(r["count"])) and w<=menu and len(menu)==int(r["rules"]) and
                  all(int(r[k])==balance[k]for k in ("tbr","profile","chart","quotes","screen")),
                  "work, rights or price disagreement")
    extra=dict.fromkeys([x for row in shadow.values()for x in row[:2]]+list(ties.values()))
    charts.update(extra_charts(e,folder,[v for v in extra if v not in charts]))
    outcomes=read(folder/"shadow.tsv")
    check([int(r["wave"])for r in outcomes]==list(shadow),"counterfactual waves")
    for row in outcomes:
        i=int(row["wave"])
        before,after,quote,bill=shadow[i]
        step=paths["eager"][i]
        check(row["released"]==step["release"]and row["slots"]==step["slots"]and
              row["start"]==step["physical"]and row["buy"]==step["bought"] and
              int(row["quote"])==bill and exact(before)[0]==int(row["before"]) and
              exact(after)[0]==int(row["after"]),"changed ablation")
        for suffix,expected in zip(("0","1","q"),(charts[before][0],charts[after][0],quote),strict=True):
            src=row["launch"+suffix]
            d=donors[src]
            check(visible[src]==expected and d["key"]==row["donor"+suffix] and
                  d["after"]==row["d"+suffix] and d["profile"]==row["profile"+suffix]
                  and d["tbr"]==row["work"+suffix],"unrealized counterfactual donation")
    checks=read(folder/"ties.tsv")
    check([(r["method"],int(r["wave"]))for r in checks]==list(ties),"changed trace order")
    for row in checks:
        k=row["method"],int(row["wave"])
        v=ties[k]
        check((row["trace"]!=row["canonical"])==bool(int(row["different"])) and
              row["trace"]==paths[k[0]][k[1]]["key"] and visible[row["canonical"]]==charts[v][0],
              "unverified tie")
    for r,s,b in zip(paths["bank"],paths["fixed"],paths["base"],strict=True):
        check(int(r["price"])<=int(s["price"])<=int(b["price"]),"inclusion")
    ownership=[]
    for m in paths:
        v=counters[m]
        check(v["initial"]+v["extra"]==v["released"]+len(pending[m]),"balance mismatch")
        ownership.append([case,m,v["initial"],v["extra"],v["released"],v["age"],v["next"],
                          len(pending[m]),len(free[m])])
    return paths,signals,outcomes,[case,len(donors),len(charts),len(prices),len(forecasts),
                                  sum(map(len,paths.values()))],ownership
