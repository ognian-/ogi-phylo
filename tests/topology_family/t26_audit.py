"""Reconstruct T26 receipts, split ownership, exact overlap and packet support."""
from collections import Counter,defaultdict
from hashlib import sha256
from pathlib import Path
from a15_founder import Experiment,check,parse,proper
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import literal_tree,merged
from t20_menu import encode
from t21_menu import uncode
from t22_audit import physical,native
from t24_predict import neutral_four
from t25_audit import same
from t25_install import dictionary
from t25_recombine import present
from t26_acquire import START,ACTIONS,intervention
from t26_live import INITIAL,SEATS,MODES,EMPTY,prefix,timeline,OPTIONS
from t26_packets import offers
from t26_branches import BRANCHES,DEPTH,DRAW,draws
from t26_mix import CELLS,name

COST=("profile","tbr","chart","quotes","screen","probe")
IDENTITY=("group wave q_wave n_wave key donor price count language menu free held remaining_bank "
          "packet footprint weights q_price n_price q_count n_count common q_rules n_rules "
          "q_pending n_pending q_support n_support")
SOURCE=("seed group action joins fee first_q first_native first_same second_q second_native "
        "second_same saved_tbr saved_profile direct q_key n_key")
TRANSFER=("group method probes side price count left_price left_count right_price right_count "
          "common old new rules added stage common_work")
SCREEN="group method packet_count held issued discovery_charged discovery_full packet_bought"
PANEL="group method wave price count used labels"


def hash_rules(menu):
    return sha256(encode(menu).encode()).hexdigest()


def profile(e,menu,ordered):
    """Use one joint subset index for both arms, including absent rights."""
    marks={rule:1<<i for i,rule in enumerate(ordered)}
    dp={m:{v.profile:(0,{0:1})}for m,v in e.tips.items()}
    for rule in sorted(menu):
        m,(a,b)=rule
        if a not in dp or b not in dp:
            continue
        dest=dp.setdefault(m,{})
        mask=marks.get(rule,0)
        for x,(u,X)in dp[a].items():
            for y,(v,Y)in dp[b].items():
                z,d=e.fitch.join(x,y)
                p=u+v+d
                if z not in dest or p<dest[z][0]:
                    dest[z]=(p,Counter())
                if p==dest[z][0]:
                    row=dest[z][1]
                    for i,n in X.items():
                        for j,k in Y.items():
                            row[mask|i|j]+=n*k
    best=None
    winners=Counter()
    for x,(v,T)in dp[e.full].items():
        p=v+e.fitch.join(x,e.fitch.leaves[0])[1]
        if best is None or p<best:
            best=p
            winners.clear()
        if best==p:
            winners.update(T)
    return best,winners


def intersect(e,a,b,target):
    common=a&b
    if not present(e,common):
        return 0,0
    p,n,w=price(e,common)
    check(p>=target,"overlap beat target")
    return n if p==target else 0,w


def check_cost(r,c):
    check(all(int(r[k])==c[k]for k in COST),f"bill drift {r['method']} {r['wave']} {c}")


def receipt(e,job,r,menu,held):
    tree,used,v,fee=job
    p,n,_=price(e,menu)
    check(not used and tree==physical(e,r) and (p,n)==(int(r["price"]),int(r["count"]))
          and p==v and len(menu)==int(r["rules"]) and len(held)==int(r["pending"])
          and len(held)<=SEATS,"chart or witness drift")
    return fee


def raw(e,root,folder,g):
    base=folder/f"prefix-{g}"
    ranking=dictionary(root)
    src=read(base/"native.tsv")
    same(base/"actions.tsv",ACTIONS,[intervention(e,r,ranking)[1]for r in src if r["step"]=="0"])
    records={(r["seed"],int(r["step"])):r for r in src}
    offers={r["source"]:r for r in read(base/"donors.tsv")}
    costs={m:Counter()for m in MODES}
    shortcut=[]
    for a in read(base/"actions.tsv"):
        seed=a["seed"]
        r,u,v=(records[seed,i]for i in range(3))
        for i,k in enumerate((r,u,v)):
            file=base/"parents"/seed/(str(i)if i else "direct")/"witness.pb"
            check(digest(file)==k["sha256"],"changed founder")
        b=offers[a["key"]]
        check(a["score"]==b["price"] and int(b["after"])<=int(a["score"]),"bad intervention")
        ntbr=int(u["tbr"])+int(v["tbr"])
        nprof=int(u["work"])+int(v["work"])
        costs["native"].update(tbr=ntbr,profile=nprof)
        costs["shortcut"].update(tbr=int(b["tbr"]),profile=int(b["profile"]),screen=int(a["fee"]))
        shortcut.append([seed,g,a["id"],a["joins"],a["fee"],a["score"],u["score"],int(a["key"]==u["key"]),
             b["after"],v["score"],int(b["key"]==v["key"]),ntbr-int(b["tbr"]),nprof-int(b["profile"]),
             r["work"],b["key"],v["key"]])
    return costs,shortcut


def check_donor(e,r,last,d):
    check(r["source"]==d["source"]==last["key"] and r["donor"]==d["key"] and
          r["physical"]==d["after"] and d["price"]==last["price"]and
          int(d["after"])<=int(d["price"]),"source or successor")
    return physical(e,d)


def main(e,folder,g,costs):
    base=folder/f"open-{g}"
    later=folder/f"main-{g}"
    frames={m:prefix(e,folder,g,m)for m in MODES}
    banks={m:merged(h)for m,(_,h)in frames.items()}
    paths={m:timeline(e,folder,g,m,True,True)for m in MODES}
    asks={m:(s.free,banks[m]-s.free,INITIAL)for m,(s,_)in frames.items()}
    bids=native(e,base,"ask","open",asks)
    screens={r["method"]:r for r in read(base/"screens.tsv")}
    measured=[]
    candidates=[]
    offers_by_source={}
    for path in (base,later):
        offers_by_source[path]={r["source"]:r for r in read(path/"donors.tsv")}
    for i in range(max(map(len,paths.values()))):
        phase=base if i<=1 else later
        active={m:p[i]for m,p in paths.items()if i<len(p)}
        checks=native(e,phase,"chart",i,{m:(x["menu"],EMPTY,0)for m,x in active.items()})
        for m,x in active.items():
            r=x["row"]
            c=costs[m]
            check(int(r["wave"])==i and int(r["group"])==g and
                  int(r["stall"])==int(i+1==len(paths[m])),"premature stall")
            if i:
                prev=paths[m][i-1]
                d=offers_by_source[phase][r["source"]]
                incoming=check_donor(e,r,prev["row"],d)
                check(x["free"]==prev["free"]|incoming and
                      x["held"]==(prev["held"]-incoming)|x["bought"],"grants")
                c.update(tbr=int(d["tbr"]),profile=int(d["profile"]))
                check(x["price"]<=min(prev["price"],int(d["after"])),"lost source")
                stable=(not x["bought"] and prev["free"]==x["free"] and r["key"]==r["source"])
                check(stable==bool(int(r["stall"])),"noncanonical stop")
                if i==1:
                    view=prev["menu"]|incoming
                    ops,full=offers(e,x["donor"],frames[m][1],view)
                    selected,fee,_=neutral_four(e,x["donor"],frames[m][1],view)
                    c.update(screen=fee)
                    check(x["bought"]==selected and view|selected==x["menu"] and
                          len(selected)<=4 and (not ops or selected==ops[0][0]),"packet")
                    for j,(extra,origin,k,w)in enumerate(ops):
                        candidates.append([m,j,origin,k,w,encode(extra)])
                    measured.append([g,m,len(ops),len(x["held"]),len(prev["held"]),fee,full,len(selected)])
                    check((int(screens[m]["charged"]),int(screens[m]["full"]))==(fee,full),"discovery charge")
                else:
                    check(not x["bought"],"late purchase")
            else:
                tree,paid,v,fee=bids[m]
                check(paid==x["bought"]==x["held"]and x["price"]==v and
                      len(paid)<=INITIAL and x["free"]==frames[m][0].free,"initial reservation")
                c.update(quotes=fee)
            c.update(chart=receipt(e,checks[m],r,x["menu"],x["held"]))
            check_cost(r,c)
    same(base/"candidates.tsv",OPTIONS,candidates)
    return paths,banks,measured,frames["shortcut"][1]


def convergence(e,g,paths,banks):
    arms=tuple(paths[m]for m in MODES)
    labels=tuple(sorted(arms[0][1]["bought"]|arms[1][1]["bought"]))
    footprint={}
    records=[]
    names=[]
    for m in MODES:
        for x in paths[m]:
            p,h=profile(e,x["menu"],labels)
            check(p==x["price"] and sum(h.values())==x["count"],"profile mismatch")
            footprint[m,x["wave"]]=h
            names.append([g,m,x["wave"],p,x["count"],",".join(f"{i}/{n}"for i,n in sorted(h.items())),
                          hash_rules(labels)])
    for i in range(max(map(len,arms))):
        x,y=(p[min(i,len(p)-1)]for p in arms)
        a,b=x["row"],y["row"]
        u,v=(footprint[m,z["wave"]]for m,z in zip(MODES,(x,y),strict=True))
        common=0
        if x["price"]==y["price"]:
            common,_=intersect(e,x["menu"],y["menu"],x["price"])
        tests=(a["key"]==b["key"],a["donor"]==b["donor"],x["price"]==y["price"],
               x["count"]==y["count"],x["count"]==y["count"]==common,x["menu"]==y["menu"],
               x["free"]==y["free"],x["held"]==y["held"],
               banks["shortcut"]-x["menu"]==banks["native"]-y["menu"],
               arms[0][1]["bought"]==arms[1][1]["bought"],u.keys()==v.keys(),
               all(u[m]*y["count"]==v[m]*x["count"]for m in u.keys()|v.keys()))
        records.append([g,i,x["wave"],y["wave"],*map(int,tests),x["price"],y["price"],
                        x["count"],y["count"],common,len(x["menu"]),len(y["menu"]),
                        len(x["held"]),len(y["held"]),len(u),len(v)])
    return records,names


def growth(e,g,m,r,s,job,a,b,menu,left,right):
    p,n=int(job["price"]),int(job["count"])
    x,X=int(a["price"]),int(a["count"])
    y,Y=int(b["price"]),int(b["count"])
    check(menu==left|right and p<=min(x,y),"not a union")
    common=w=0
    if p==x==y:
        common,w=intersect(e,left,right,p)
    old=(X if p==x else 0)+(Y if p==y else 0)-common
    check(0<=old<=n,"impossible language union")
    return [g,m,r,s,p,n,x,X,y,Y,common,old,n-old,len(menu),len(menu-left),job["wave"],w]


def branch_audit(e,folder,g,x,history):
    base=folder/f"branches-{g}"
    ledger=read(base/"runs.tsv")
    records={(r["method"],int(r["wave"])):r for r in ledger}
    check(len(records)==len(ledger),"duplicate branch")
    charges={r["source"]:r for r in read(base/"donors.tsv")}
    called=set()
    frozen=x["menu"]
    old=x["row"]
    starting=Counter({k:int(old[k])for k in COST})
    loans=x["held"]
    transfers=[]
    seen=set()
    def chart(kind,i,menu):
        return native(e,base,kind,i,{"job":(menu,EMPTY,0)})["job"]
    def collect(m,i):
        check((m,i)not in seen,"double entry")
        seen.add((m,i))
        return records[m,i]
    # The four fixed prefixes are required for the exploratory mixed panel.
    pool,_=draws(e,g,x)
    same(base/"draw.tsv",DRAW,pool)
    check(len(pool)==DEPTH,"incomplete fixed draw")
    costs=starting.copy()
    left=[frozen]
    held=[loans]
    traces=[old]
    for i,item in enumerate(read(base/"draw.tsv"),1):
        a=collect("retry",i)
        prev=traces[-1]
        k=item["key"]
        check(item["score"]==old["price"] and physical(e,item)<=frozen,"changed baseline draw")
        d=charges[k]
        called.add(k)
        rules=check_donor(e,a,dict(key=k,price=item["score"]),d)
        menu=left[-1]|rules
        held.append(held[-1]-rules)
        spent=receipt(e,chart("retry",i,menu),a,menu,held[-1])
        costs.update(chart=spent,tbr=int(d["tbr"]),profile=int(d["profile"]))
        costs["probe"]=int(item["work"])
        check_cost(a,costs)
        transfers.append(growth(e,g,"retry",i,0,a,prev,dict(price=d["after"],count=1),
                                menu,left[-1],rules))
        if i==1:
            same_draw=collect("single",1)
            check(all(same_draw[k]==a[k]for k in a if k!="method"),"first retry changed")
        traces.append(a)
        left.append(menu)

    archive=list(history[-2:])
    right=[]
    side=[]
    cumulative=0
    side_cost=Counter()
    for i in range(DEPTH+1):
        r=collect("side",i)
        if i:
            d=charges[r["source"]]
            called.add(r["source"])
            rights=check_donor(e,r,side[-1],d)
            view=right[-1]|rights
            side_cost.update(tbr=int(d["tbr"]),profile=int(d["profile"]))
            archive.append(e.read(parse(d["clades"])))
        else:
            view=merged(archive)
        right.append(view)
        side.append(r)
        archive.append(e.read(parse(r["clades"])))
        side_cost["chart"]+=receipt(e,chart("side",i,view),r,view,EMPTY)
        check_cost(r,side_cost)
        check(not int(r["stall"])or i==DEPTH,"stalled branch overrun")
        menu=view|frozen
        job=chart("merge",i,menu)
        result=collect("full",i)
        cost=receipt(e,job,result,menu,loans-view)
        if i==0:
            instant=collect("immediate",i)
            check_cost(instant,starting+Counter(chart=receipt(e,job,instant,menu,loans-view)))
        if i==DEPTH:
            end=collect("defer",i)
            check_cost(end,starting+side_cost+Counter(chart=receipt(e,job,end,menu,loans-view)))
        cumulative+=cost
        check_cost(result,starting+side_cost+Counter(chart=cumulative))
        transfers.append(growth(e,g,"full",0,i,result,old,r,menu,frozen,view))

    room=min(4,SEATS-len(loans))
    bid=native(e,base,"ask","final",{"test":(frozen,right[-1]-frozen,room)})["test"]
    _,best,v,cost=bid
    purchases={r["method"]:r for r in read(base/"purchases.tsv")}
    for m in ("limited","neutral"):
        selected=best
        fee=0
        if not best and room==4 and m=="neutral":
            selected,fee,_=neutral_four(e,x["tree"],archive,frozen)
        item=purchases[m]
        check(selected<=right[-1]-frozen and len(selected)<=room and uncode(item["bought"])==selected
              and (int(item["room"]),int(item["quote"]),int(item["screening"]))==(room,cost,fee),
              "limited transfer changed")
        final=collect(m,DEPTH)
        menu=frozen|selected
        spent=receipt(e,chart(m,"final",menu),final,menu,loans|selected)
        check(int(final["price"])<=v,"lost finite quote")
        check_cost(final,starting+side_cost+Counter(chart=spent,quotes=cost,screen=fee))
    check(called==charges.keys()and seen==records.keys(),"unused branch")
    paths={m:[r for r in ledger if r["method"]==m]for m in BRANCHES}
    extra=folder/f"mix-{g}"
    mix={r["method"]:r for r in read(extra/"runs.tsv")}
    jobs={name(r,s):(left[r]|right[s],EMPTY,0)for r,s in CELLS}
    receipts=native(e,extra,"mix",0,jobs)
    check(jobs.keys()==mix.keys(),"wrong allocation set")
    for r,s in CELLS:
        m=name(r,s)
        a,b=traces[r],side[s]
        menu=jobs[m][0]
        u=mix[m]
        fee=receipt(e,receipts[m],u,menu,held[r]-right[s])
        cost=Counter({k:int(a[k])+(int(b[k])if s else 0)for k in COST})
        cost["chart"]+=fee
        check_cost(u,cost)
        transfers.append(growth(e,g,m,r,s,u,a,b,menu,left[r],right[s]))
        paths[m]=traces[1:r+1]+[u]
        if (r,s)in ((0,0),(0,DEPTH)):
            other=paths["defer"if s else "immediate"][0]
            check(all(u[k]==other[k]for k in (*COST,"price","count","key")),"end controls differ")
    return paths,transfers


def audit(args):
    root,folder,g=args
    e=Experiment(root)
    costs,parents=raw(e,root,folder,g)
    active,banks,screens,history=main(e,folder,g,costs)
    identities,histograms=convergence(e,g,active,banks)
    paths={m:[x["row"]for x in active[m]]for m in MODES}
    branches,transfers=branch_audit(e,folder,g,active["shortcut"][-1],history)
    for m,tail in branches.items():
        paths[m]=paths["shortcut"]+tail
    for p in paths.values():
        for a,b in zip(p,p[1:]):
            check(all(int(a[k])<=int(b[k])for k in COST)and int(a["price"])>=int(b["price"]),
                  "nonmonotone policy prefix")
    print("audited",g,len(identities),len(transfers),len(paths),flush=True)
    return paths,parents,identities,histograms,transfers,screens
