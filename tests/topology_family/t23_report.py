"""Audit held labels and compare trajectories by charged work and price."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from math import log2
from pathlib import Path

from a15_founder import Experiment,check,table
from a15_founder_native import read
from t23_audit import audit_case
from t23_live import METHODS
from t23_replication import ROOTS,cohort_path,configure

CAP=(8000000,5000000,10000000)
UNIT=40000000
STAGES=("start","wave1","wave8","cap1","cap2","cap3","cap6","end")
COMPARE=(("gate","recycle"),("gate","once"),("gate","first"),("gate","whole"),
         ("strong","gate"),("local","gate"),("trace","recycle"),("trace-gate","gate"),
         ("trace-gate","trace"),("trace","trace-pay"),("eager","recycle"),
         ("recycle","once"),("once","fixed"),("once","base"),("bank","base"),
         ("full","bank"),("recycle","bank"),("gate","bank"),("gate","full"),
         ("trace-gate","once"),("trace-gate","recycle"),("gate","base"),
         ("local","once"),("local","trace"),("local","recycle"),("local","bank"),
         ("trace","once"),("trace","bank"),("trace","gate"),("trace-gate","local"))


def bill(r,scale=1):
    return int(r["tbr"]),int(r["profile"]),int(r["chart"])+int(r["quotes"])+scale*int(r["screen"])


def within(r,n=1,scale=1):
    return all(x<=n*y for x,y in zip(bill(r,scale),CAP,strict=True))


def select(path,stage,scale=1):
    if stage.startswith("cap"):
        return next(x for x in reversed(path)if within(x,int(stage[3:]),scale))
    if stage.startswith("wave"):
        return path[min(len(path)-1,int(stage[4:]))]
    return path[0 if stage=="start"else -1]


def paired(d,x,y,scale=1):
    diff=int(y["price"])-int(x["price"])
    bits=0 if diff else log2(int(x["count"])/int(y["count"]))
    work=[b-a for a,b in zip(bill(x,scale),bill(y,scale),strict=True)]
    d.update(pairs=1,win=int(diff>0),loss=int(diff<0),gain=diff,tie=int(not diff),
             larger=int(bits>0),smaller=int(bits<0),bits=bits,
             earlier=int(min(work)>=0<max(work)),later=int(max(work)<=0>min(work)),
             changed=int(x["key"]!=y["key"]),tbr=work[0],profiles=work[1],chart=work[2])


def frontier(d,x,y,k):
    """Post hoc robustness. Integrate exactly from k to k+1 times the tight cap."""
    def response(path):
        return {max(v*(UNIT//limit)for v,limit in zip(bill(r),CAP,strict=True)):
                int(r["price"]) for r in path}
    first,second=response(x),response(y)
    lo,hi=k*UNIT,(k+1)*UNIT
    edges=[lo,*sorted(t for t in first.keys()|second.keys() if lo<t<hi),hi]
    d["pairs"]+=1
    for t,u in zip(edges,edges[1:]):
        difference=min(v for j,v in second.items()if j<=t)-min(v for j,v in first.items()if j<=t)
        d["gain_ticks"]+=(u-t)*difference
        d["win_ticks" if difference>0 else "loss_ticks" if difference<0 else "tie_ticks"]+=u-t


def counterfactual(cohort,case,signals,truth,events,classification):
    rows=[]
    for r in truth:
        i=int(r["wave"])
        trim,whole=(signals["eager",i,k]for k in ("trim","whole"))
        data=dict(wave=i,release=int(r["released"]),slots=int(r["slots"]),
            trim=int(trim["gain"]),whole=int(whole["gain"]),paid=int(r["buy"]),
            price=int(r["before"])-int(r["after"]),
            launch=int(r["launch0"]!=r["launch1"]),change=int(r["donor0"]!=r["donor1"]),
            gain=int(r["d0"])-int(r["d1"]),quote_change=int(r["donorq"]!=r["donor1"]),
            quote_gain=int(r["d1"])-int(r["dq"]))
        check(bool(data["price"])==bool(data["paid"]),"different empty quote")
        rows.append(data)
        events.append([cohort,case,*data.values(),trim["origin"],trim["span"],whole["origin"],
            whole["span"],trim["size"],trim["work"],whole["work"],r["quote"],r["start"],
            r["before"],r["after"],r["d0"],r["d1"],r["dq"],data["price"] and
            int(r["launch1"]==trim["tree"])])
    for scope in ("all","release"):
        candidates=[r for r in rows if r["release"] or scope=="all"]
        if not candidates:
            continue
        masks={"always":candidates,"first":candidates[:1],
               "release11":[r for r in candidates if r["release"]>=11],
               "first11":[r for r in candidates[:1]if r["release"]>=11],
               "trim":[r for r in candidates if r["trim"]>0],
               "whole":[r for r in candidates if r["whole"]>0],
               "strong":[r for r in candidates if r["trim"]>=2]}
        k=len(masks["trim"])
        # These are descriptive controls. k itself is available only
        # after seeing the entire set of forecasts for that case.
        masks["early-k"]=candidates[:k]
        masks["release-k"]=sorted(candidates,key=lambda r:-r["release"])[:k]
        for label,selected in masks.items():
            for fold in (cohort,"all"):
                count=classification[fold,scope,label]
                count.update(cases=1,events=len(candidates),called=len(selected),
                    priced=sum(r["price"]>0 for r in candidates),
                    bought=sum(r["price"]>0 for r in selected),
                    changed=sum(r["change"]for r in candidates),hit=sum(r["change"]for r in selected),
                    strict=sum(r["gain"]>0 for r in candidates),found=sum(r["gain"]>0 for r in selected),
                    hurt=sum(r["gain"]<0 for r in selected),gain=sum(r["gain"]for r in selected),
                    random_hit=sum(r["change"]for r in candidates)*len(selected)/len(candidates),
                    random_strict=sum(r["gain"]>0 for r in candidates)*len(selected)/len(candidates))


def aggregate(fold,paths,stats,comparisons,targets,common,spend,sensitivity,areas):
    v=int(paths["base"][0]["price"])
    for m in METHODS:
        receipts=paths[m]
        for stage in STAGES:
            r=select(receipts,stage)
            x=select(paths["base"],stage)
            g=int(x["price"])-int(r["price"])
            s=stats[fold,stage,m]
            s.update(cases=1,win=int(g>0),loss=int(g<0),gain=g,
                ties=int(g==0),bigger=int(g==0 and int(r["count"])>int(x["count"])),
                smaller=int(g==0 and int(r["count"])<int(x["count"])),
                waves=int(r["wave"]),score=int(r["price"]),at629=int(int(r["price"])<=629),
                tbr=int(r["tbr"]),profile=int(r["profile"]),chart=int(r["chart"]),
                quotes=int(r["quotes"]),forecast=int(r["screen"]),grammar=bill(r)[2])
        tail=spend[fold,m]
        for r in receipts[1:]:
            tail.update(waves=1,released=int(r["release"]),
                calls=int(r["quoted"]),productive=int(int(r["bought"])>0),
                acquired=int(r["bought"]),paid=int(r["before"])-int(r["price"]),
                direct=int(r["trace"]),tested=int(r["signal"]!="-"),
                checked=int(r["signal"]!="-" and int(r["signal"])>0))
        end=receipts[-1]
        tail.update(live=int(end["pending"]),size=int(end["rules"]))
    for a,b in COMPARE:
        for k in (1,2):
            frontier(areas[fold,k,a,b],paths[a],paths[b],k)
        for stage in STAGES:
            x,y=[select(paths[m],stage)for m in (a,b)]
            paired(comparisons[fold,stage,a,b],x,y)
        for scale in (0,1,2):
            for stage in ("cap1","cap2"):
                x,y=[select(paths[m],stage,scale)for m in (a,b)]
                paired(sensitivity[fold,stage,a,b,scale],x,y,scale)
        left,right=[{int(r["price"]):r for r in reversed(paths[m])if int(r["price"])<v}
                    for m in (a,b)]
        for p in sorted(left.keys()&right.keys()):
            paired(common[fold,a,b],left[p],right[p])
    for m in METHODS:
        for tag,value in (("minus4",v-4),("minus8",v-8),("minus12",v-12),
                          ("630",630),("629",629),("628",628)):
            counter=targets[fold,m,tag]
            x=next((x for x in paths[m]if int(x["price"])<=value),None)
            counter.update(cases=1,hit=int(bool(x)))
            if x:
                counter.update(cap1=int(within(x)),cap2=int(within(x,2)),cap3=int(within(x,3)),
                       waves=int(x["wave"]),tbr=bill(x)[0],profile=bill(x)[1],grammar=bill(x)[2])


def report(root,out,publish):
    configure()
    e=Experiment(root)
    publish.mkdir(exist_ok=True,parents=True)
    stats,comparisons,targets,common,spend,sensitivity,classification,ties=[defaultdict(Counter)for _ in range(8)]
    areas=defaultdict(Counter)
    endpoints,events,audit,ownership=[],[],[],[]
    for name,groups in ROOTS:
        folder=cohort_path(out,name)
        for case in groups:
            paths,signals,truth,checks,uses=audit_case(e,folder,case)
            audit.append([name,*checks])
            ownership.extend([[name,*x]for x in uses])
            counterfactual(name,case,signals,truth,events,classification)
            for fold in (name,"all"):
                aggregate(fold,paths,stats,comparisons,targets,common,spend,sensitivity,areas)
                for r in read(folder/case/"ties.tsv"):
                    step=paths[r["method"]][int(r["wave"])]
                    check(int(step["trace"])==1,"wrong trace record")
                    group="paid" if int(step["bought"])else "empty"
                    ties[fold,r["method"],group].update(calls=1,different=int(r["different"]))
            for stage in ("wave8","cap1","cap2","cap3","end"):
                for m,path in paths.items():
                    r=select(path,stage)
                    endpoints.append([name,case,stage,m,r["wave"],r["price"],r["count"],
                                      *bill(r),r["quotes"],r["screen"],r["key"]])
            print("audited",case,flush=True)
    def emit(tag,head,rows):
        table(publish/("t23-"+tag+".tsv"),head,rows)
    def summary(tag,head,source,fields):
        fmt=lambda x:format(x,".8f")if isinstance(x,float)else x
        emit(tag,head+" "+fields,[[*k,*(fmt(v[f])for f in fields.split())]
                                   for k,v in sorted(source.items())])
    emit("events","cohort case wave released slots trim whole paid price launch change gain "
         "quote_change quote_gain trim_origin trim_span whole_origin whole_span trim_size "
         "trim_work whole_work query_work incoming before after d0 d1 dq paid_match",events)
    emit("ownership","cohort case method initial extra released age next pending free",ownership)
    emit("audit","cohort case calls charts prices forecasts states",audit)
    emit("endpoints","cohort case stage method wave price count tbr profile grammar quotes screen key",
         endpoints)
    summary("forecast","cohort scope model",classification,
            "cases events called priced bought changed hit strict found hurt gain random_hit random_strict")
    summary("effects","cohort stage method",stats,
            "cases win ties loss gain bigger smaller waves score at629 tbr profile chart quotes forecast grammar")
    summary("spend","cohort method",spend,
            "waves released calls productive acquired paid direct tested checked live size")
    summary("ties","cohort method group",ties,"calls different")
    field="pairs win tie loss gain changed larger smaller bits earlier later tbr profiles chart"
    summary("comparisons","cohort stage method control",comparisons,field)
    summary("equal-price","cohort method control",common,field)
    summary("sensitivity","cohort stage method control scale",sensitivity,field)
    for v in areas.values():
        check(v["win_ticks"]+v["tie_ticks"]+v["loss_ticks"]==v["pairs"]*UNIT,"budget partition")
    summary("frontier","cohort from method control",areas,"pairs win_ticks tie_ticks loss_ticks gain_ticks")
    summary("targets","cohort method target",targets,"cases hit cap1 cap2 cap3 waves tbr profile grammar")


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","out","publish"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    report(a.root,a.out,a.publish)
