"""Audit T24 and tabulate paired forecasts, opportunity controls and effort."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from pathlib import Path

from a15_founder import Experiment,check,table
from a15_founder_native import read
from t18_policy import price
from t21_menu import uncode
from t22_audit import physical
from t23_report import bill,within,paired
from t24_live import ARMS,CASES,frames,PACKETS
from t24_audit import audit

STAGES=("start","wave1","wave3","wave8","cap1","cap2","cap3","cap6","end")
MATCH=[(m,"once")for m in ARMS if m!="once"]+[
    ("gate","recycle"),("local","gate"),("local","recycle"),("late4","now4"),
    ("late4","late3"),("expose","uniform"),("full","bank"),("once","bank"),
    ("expose","bank"),("expose","full"),("expose","local")]
RESTART=(4000000,3000000,8000000)


def choice(paths,m,stage,scale=1):
    rows=paths[m]
    if stage.startswith("wave"):
        return rows[min(len(rows)-1,int(stage[4:]))]
    if stage.startswith("cap"):
        r=next((x for x in reversed(rows)if within(x,int(stage[3:]),scale)),None)
        return r or paths["base"][0]
    return rows[0 if stage=="start"else -1]


def comparisons(name,paths,endpoints,effects,contrasts,common,sequences,sensitivity):
    for m in ARMS:
        for stage in STAGES:
            r=choice(paths,m,stage)
            b=choice(paths,"base",stage)
            g=int(b["price"])-int(r["price"])
            a=effects[stage,m]
            w=bill(r)
            a.update(groups=1,wins=int(g>0),ties=int(not g),losses=int(g<0),
                gain=g,waves=int(r["wave"]),score=int(r["price"]),at629=int(int(r["price"])<=629),
                fallback=int(r["method"]!=m),tbr=w[0],profile=w[1],grammar=w[2],
                quotes=int(r["quotes"]),screens=int(r["screen"]))
            if stage!="start":
                endpoints.append([name,m,stage,r["method"],r["wave"],r["price"],r["count"],
                                  r["key"],*w,r["quotes"],r["screen"]])
        first=paths[m][0]
        allrows=paths[m][1:]
        offers=sum(int(r["bought"])for r in allrows)
        cost=sum(int(r["quoted"])for r in allrows)
        gaps=[]
        for i,r in enumerate(allrows,1):
            z=paths["once"][min(len(paths["once"])-1,i)]
            gaps.append((r["donor"]!=z["donor"],int(z["physical"])-int(r["physical"]),
                         int(z["price"])-int(r["price"])))
        def when(f):
            return next((i for i,x in enumerate(gaps,1)if f(x)),0)
        sequences.append([name,m,first["bought"],offers,cost,sum(int(r["release"])for r in allrows),
                          when(lambda x:x[0]),when(lambda x:x[1]>0),when(lambda x:x[1]<0),
                          when(lambda x:x[2]>0),when(lambda x:x[2]<0)])
    for m,n in MATCH:
        for stage in STAGES:
            paired(contrasts[stage,m,n],choice(paths,m,stage),choice(paths,n,stage))
        for stage in ("cap1","cap2"):
            for scale in (0,1,2):
                paired(sensitivity[stage,m,n,scale],choice(paths,m,stage,scale),
                       choice(paths,n,stage,scale),scale)
        x,y=[{int(r["price"]):r for r in reversed(paths[a])if int(r["wave"])}for a in (m,n)]
        for p in x.keys()&y.keys():
            paired(common[m,n],x[p],y[p])


def test_forks(name,forks,tests,points,performance,draws):
    for stage,(_,nominees,pool)in forks.items():
        ref=tests[stage,"canonical"][0]
        for m,r in nominees.items():
            seq=tests[stage,m]
            d=seq[0]
            z=seq[-1]
            price0=int(r["price"])
            g=int(ref["physical"])-int(d["physical"])
            h=int(ref["price"])-int(d["price"])
            a=int(ref["price"])-int(z["price"])
            changed=d["donor"]!=ref["donor"]
            alternative=r["canonical"]!=r["source"]
            work=[0,0,int(r["quote"])+int(r["screen"])]
            within_price=price0
            taken=0
            for i,v in enumerate(seq,1):
                for j,k in enumerate(("tbr","profile","grammar")):
                    work[j]+=int(v[k])
                if all(x<=y for x,y in zip(work,RESTART,strict=True)):
                    within_price=int(v["price"])
                    taken=i
            first=next((i for i,v in enumerate(seq,1)if int(v["physical"])<price0),0)
            more=int(z["count"])>int(ref["count"])
            less=int(z["count"])<int(ref["count"])
            points.append([name,stage,m,r["wave"],price0,r["count"],int(alternative),int(changed),
                ref["physical"],d["physical"],g,h,d["fresh"],len(seq),first,z["price"],z["count"],
                a,r["screen"],r["quote"],*work,taken,within_price,r["source"],d["donor"]])
            c=performance[stage,m]
            c.update(groups=1,alternate=int(alternative),change=int(changed),lower=int(g>0),
                     higher=int(g<0),gain=g,chart_gain=h,terminal_gain=a,
                     larger=int(not a and more),smaller=int(not a and less),
                     screen=int(r["screen"]),quote=int(r["quote"]),tbr=work[0],profile=work[1],
                     grammar=work[2],capped_wave=taken,capped_gain=price0-within_price)
        if stage=="stop":
            for j,row in enumerate(pool):
                seq=tests[stage,"draw"+str(j)]
                z=seq[-1]
                draws.append([name,j,row["key"],row["distance"],row["gain"],row["strict"],
                    row["neutral"],row["tested"],row["uniform"],row["far"],row["expose"],
                    price0-int(seq[0]["physical"]),price0-int(z["price"]),len(seq),z["count"]])


def packets(e,out,name,paths,supplements,subsets):
    folder=out/name
    masks={r["key"]:physical(e,r)for r in read(folder/"witnesses.tsv")}
    tokens={(r["method"],int(r["wave"])):uncode(r["bought"])for r in read(folder/"events.tsv")}
    for row in read(folder/"bundles.tsv"):
        k=int(row["wave"])
        packet=sorted(uncode(row["rights"]))
        if not packet:
            continue
        check(len(packet)==4,"short packet")
        menu=frames(e,out,name)[0]
        for i,r in enumerate(paths["once"][:k+2]):
            if i:
                menu|=masks[r["donor"]]
            menu|=tokens["once",i]
            if i<k:
                continue
            for j in range(16):
                extra={v for a,v in enumerate(packet) if j>>a&1}
                p,n,w=price(e,menu|extra)
                subsets.append([name,i,i-k,j,len(extra-menu),p,n,w])
        for m in ("once",*PACKETS):
            seq=paths[m]
            f=seq[k]
            q=seq[min(k+1,len(seq)-1)]
            z=seq[-1]
            supplements.append([name,k,m,row["origin"],row["fee"],f["bought"],f["price"],
                f["count"],q["bought"],q["price"],q["count"],z["price"],z["count"]])


def report(root,out,publish):
    publish.mkdir(parents=True,exist_ok=True)
    stats,contrasts,common,sensitivity,performance=[defaultdict(Counter)for _ in range(5)]
    endpoints,points,draws,supplements,subsets,sequences,checks=[[]for _ in range(7)]
    e=Experiment(root)
    for name in CASES:
        paths,forks,tests,summary=audit(e,out,name)
        checks.append(summary)
        comparisons(name,paths,endpoints,stats,contrasts,common,sequences,sensitivity)
        test_forks(name,forks,tests,points,performance,draws)
        packets(e,out,name,paths,supplements,subsets)
        print("audited",name,flush=True)
    def emit(tag,head,rows):
        table(publish/("t24-"+tag+".tsv"),head,rows)
    def summary(tag,head,source,fields):
        fmt=lambda x:format(x,".8f")if isinstance(x,float)else x
        emit(tag,head+" "+fields,[[*k,*(fmt(v[f])for f in fields.split())]
                                   for k,v in sorted(source.items())])
    emit("audit","case charts donors states probes draws",checks)
    emit("forks","case stage arm wave opening volume alternate changed control physical gain "
         "chart_gain fresh waves strict price count end_gain screen quote tbr profile grammar "
         "taken within source donor",points)
    emit("draws","case index key distance contact strict neutral tested uniform far expose "
         "gain terminal waves count",draws)
    emit("endpoints","case method stage used wave price count key tbr profile grammar quotes screen",endpoints)
    emit("bundles","case wave method origin screen bought1 price1 count1 bought2 price2 count2 end count",
         supplements)
    emit("subsets","case wave delay mask missing price count pairs",subsets)
    emit("sequences","case method initial extra quotes releases first_change first_gain first_loss "
         "chart_gain chart_loss",sequences)
    summary("forecast","stage method",performance,"groups alternate change lower higher gain "
            "chart_gain terminal_gain larger smaller screen quote tbr profile grammar capped_wave capped_gain")
    summary("effects","stage method",stats,"groups wins ties losses gain waves score at629 fallback "
            "tbr profile grammar quotes screens")
    field="pairs win tie loss gain changed larger smaller bits earlier later tbr profiles chart"
    summary("comparisons","stage method control",contrasts,field)
    summary("sensitivity","stage method control scale",sensitivity,field)
    summary("equal-price","method control",common,field)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","out","publish"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    report(a.root,a.out,a.publish)
