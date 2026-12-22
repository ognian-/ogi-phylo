"""Resource-matched traces and paired exact-count controls for T22."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from math import log2
from pathlib import Path

from a15_founder import Experiment,check,table
from t22_live import OLD,CASES,METHODS,history
from t22_audit import audit_case

BUDGET=(8000000,5000000,10000000)
FACTORS=(1,2,3,6)
STAGES=("start","wave1","wave8",*("cap"+str(n)for n in FACTORS),"final")
LIFE=("case method bought peak refilled extra refill_gain productive released next age pending "
      "queries free_price free_count price count")
COMPARE=(("adaptive","fixed"),("recycle","fixed-recycle"),("recycle","adaptive"),
         ("recycle","locked"),("recycle","base"),("adaptive","base"),("fixed","base"),
         ("fixed-recycle","fixed"),("eager","recycle"),("volume","recycle"),
         ("switch","fixed"),("locked","adaptive"))


def work(r,single=False):
    return int(r["tbr"]),int(r["profile"]),(
        int(r["single"])if single else int(r["chart"])+int(r["quotes"]))


def within(r,factor,single=False):
    return all(v<=limit*factor for v,limit in zip(work(r,single),BUDGET,strict=True))


def point(path,stage,single=False):
    if stage=="start":
        return path[0]
    if stage.startswith("wave"):
        return path[min(len(path)-1,int(stage[4:]))]
    if stage.startswith("cap"):
        return next(r for r in reversed(path)if within(r,int(stage[3:]),single))
    check(stage=="final","unknown checkpoint")
    return path[-1]


def delta(a,b):
    return int(b["price"])-int(a["price"])


def compare(x,a,b,single=False):
    diff=delta(a,b)
    bits=0 if diff else log2(int(a["count"])/int(b["count"]))
    cost=[v-u for u,v in zip(work(a,single),work(b,single),strict=True)]
    x.update(cases=1,gain=diff,wins=int(diff>0),losses=int(diff<0),ties=int(not diff),
             larger=int(bits>0),smaller=int(bits<0),bits=bits,
             earlier=int(min(cost)>=0<max(cost)),later=int(max(cost)<=0>min(cost)),
             tbr=cost[0],profile=cost[1],chart=cost[2])


def timings(paths,receipt,time_sums,visits,case):
    p0=int(paths["base"][0]["price"])
    for m,c in COMPARE:
        a,b=paths[m],paths[c]
        common=[]
        for path in (a,b):
            common.append({int(r["price"]):r for r in reversed(path) if int(r["price"])<p0})
        for v in sorted(common[0].keys() & common[1].keys()):
            compare(visits[m,c],common[0][v],common[1][v])
        for name,value in (("minus4",p0-4),("minus8",p0-8),("minus12",p0-12),
                           ("630",630),("629",629),("628",628)):
            hit,other=[next((r for r in seq if int(r["price"])<=value),None)for seq in (a,b)]
            x=time_sums[m,c,name]
            x.update(total=1,control_hits=int(bool(other)),hits=int(bool(hit)))
            for n in FACTORS:
                x["cap"+str(n)]+=int(bool(hit) and within(hit,n))
            if hit and other:
                compare(x,hit,other)
            if c=="adaptive" and m=="recycle":
                for method,rec in ((m,hit),(c,other)):
                    receipt.append([case,method,name,value,int(bool(rec)),
                                  *( [rec["wave"],*work(rec)]if rec else ["-"]*4 )])


def report(root,out,publish):
    prev=root/OLD/"temporal"
    publish.mkdir(parents=True,exist_ok=True)
    e=Experiment(root)
    def emit(name,header,rows):
        table(publish/("t22-"+name+".tsv"),header,rows)
    def summary(name,header,data,fields):
        keys=fields.split()
        emit(name,header+" "+fields,[[*k,*(format(v[f],".8f")if f=="bits"else v[f]for f in keys)]
                                     for k,v in sorted(data.items())])
    endpoints,age,waves,checks,receipt=[],[],[],[],[]
    decompositions,ceilings=[],[]
    net=defaultdict(Counter)
    cost=defaultdict(Counter)
    matched=defaultdict(Counter)
    timed=defaultdict(Counter)
    occupancy=defaultdict(Counter)
    lifetime=defaultdict(Counter)
    exact=defaultdict(Counter)
    fusion=defaultdict(Counter)
    pooled=defaultdict(Counter)
    for case in CASES:
        _,bank,_,_,_=history(e,prev,case)
        paths,lives,donors,charts,prices,bank_rows=audit_case(e,prev,out,case,bank)
        ceilings.extend(bank_rows)
        age.extend(lives)
        checks.append([case,donors,charts,prices,sum(map(len,paths.values()))])
        timings(paths,receipt,timed,exact,case)
        for data in lives:
            r=dict(zip(LIFE.split(),data,strict=True))
            m=r["method"]
            for col in LIFE.split()[2:-4]:
                lifetime[m,][col]+=int(r[col])
            lifetime[m,]["over16"]+=int(r["bought"]>16)
            lifetime[m,]["excess"]+=max(0,r["bought"]-16)
            lifetime[m,]["price_events"]+=int(r["refill_gain"]>0)
            p0=int(paths["base"][-1]["price"])
            inherited=p0-int(r["free_price"])
            kept=int(r["free_price"])-int(r["price"])
            win=int(paths["adaptive"][-1]["price"])-int(r["price"])
            check(kept>=0 and inherited+kept==p0-int(r["price"]),"omission mismatch")
            decompositions.append([case,m,inherited,kept,win,r["free_price"],r["free_count"],
                                   r["price"],r["count"]])
        for m,path in paths.items():
            first=path[0]
            prev_price=int(first["before"])
            used=0
            for row in path:
                used+=int(row["bought"])+int(row["extra"])
                i=int(row["wave"])
                right=occupancy[m,i]
                gain=int(row["before"])-int(row["price"])
                progress=prev_price-int(row["before"])
                check(progress>=0 and gain>=0,"nonmonotone grammar")
                prev_price=int(row["price"])
                right.update(cases=1,paid=used,active=int(row["pending"]),released=int(row["release"]),
                    strict=int(row["bought"]),extra=int(row["extra"]),benefit=gain,
                    physical=progress,queries=int(row["quoted"]),query_work=int(row["quote_work"]))
                if row["reusable"]:
                    fusion[m,].update(checks=1,different=row["different"])
                if i and (int(row["bought"]) or int(row["extra"]) or int(row["release"])):
                    waves.append([case,m,i,row["release"],row["slots"],row["bought"],
                                  row["extra"],row["pending"],row["before"],row["price"],
                                  row["count0"],row["count"],row["quote_work"]])
            end=path[-1]
            fusion[m,].update(menus=1,double=work(end)[2],single=work(end,True)[2])
            for s in STAGES:
                a=point(path,s)
                b=point(paths["base"],s)
                t,p,g=work(a)
                d=delta(a,b)
                endpoints.append([case,m,s,a["wave"],a["price"],a["count"],d,a["pending"],
                                  t,p,g,a["quotes"],a["rules"],a["key"]])
                z=net[s,m]
                compare(z,a,b)
                cost[s,m].update(waves=int(a["wave"]),price=int(a["price"]),tbr=t,
                    profile=p,chart=g,quotes=int(a["quotes"]),rules=int(a["rules"]),
                    reached=int(int(a["price"])<=629))
                pooled[s,m,case.split("-")[1]].update(windows=1,gain=d,price=int(a["price"]),
                    relative=delta(a,point(paths["adaptive"],s)))
        for m,c in COMPARE:
            for stage in STAGES:
                a,b=(point(paths[k],stage)for k in (m,c))
                compare(matched["charged",stage,m,c],a,b)
                if stage.startswith("cap")and not any(x["different"]for k in (m,c)for x in paths[k]):
                    a,b=(point(paths[k],stage,True)for k in (m,c))
                    compare(matched["trace",stage,m,c],a,b,True)
        print("checked",case,flush=True)
    for k,data in net.items():
        for field,value in cost[k].items():
            data[field]=value
    emit("audit","case calls charts prices checkpoints",checks)
    emit("endpoints","case method stage wave price count gain pending tbr profile chart quotes rules key",endpoints)
    emit("lifetime",LIFE,age)
    emit("replacements","case method wave released slots bought neutral pending before price count0 count quote",waves)
    emit("omissions","case method stream residual relative free_price free_count price count",decompositions)
    emit("unlimited","case stream initial opening_count rules unlimited count actual actual_count",ceilings)
    emit("hits","case method target price hit wave tbr profile chart",receipt)
    summary("effects","stage method",net,"cases wins ties losses gain larger smaller bits reached "
            "waves price tbr profile chart quotes rules")
    summary("groups","stage method group",pooled,"windows gain price relative")
    summary("timeline","method wave",occupancy,"cases paid active released strict extra benefit "
            "physical queries query_work")
    summary("slots","method",lifetime,"bought peak refilled extra refill_gain productive released "
            "next age pending queries over16 excess price_events")
    comp="cases gain wins ties losses larger smaller bits earlier later tbr profile chart"
    summary("contrasts","meter stage method control",matched,comp)
    summary("equal-price","method control",exact,comp)
    summary("targets","method control target",timed,"total hits control_hits cap1 cap2 cap3 cap6 "
            "cases earlier later tbr profile chart")
    summary("trace","method",fusion,"menus checks different double single")


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","out","publish"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    report(a.root,a.out,a.publish)
