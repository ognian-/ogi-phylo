"""Audit adaptive and fixed causal contrasts under the frozen resource vector."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from math import log2
from pathlib import Path

from a15_founder import check,parse,table
from a15_founder_native import digest,read
from t17_founder_starts import assignments
from t20_live import ALL
from t21_live import WAVES
from t21_menu import PINS,uncode

LIMITS={"tbr":7000000,"profile":4000000,"work":5000000}
STAGES=("start","budget","wave8")
METERS=("profile","tbr","work")
ARM=("case","mode","method","arm")


def trajectory(cases,h,stage):
    if stage=="budget":
        return [r for r in cases[h] if all(int(r[k])<=n for k,n in LIMITS.items())]
    return cases[h][:1 if stage=="start" else None]


def quarter(cases,key,stage):
    return [trajectory(cases,(*key,arm),stage)[-1] for arm in ALL]


def audit(out,cohort):
    check(assignments(out,PINS)==(out/"lock.sha256").read_text(),"menu drift")
    check(digest(out/"lock.sha256")== (out/"execution.txt").read_text().splitlines()[1],
          "predecision mismatch")
    observations={r["key"]:int(r["price"]) for r in read(out/"witnesses.tsv")}
    sources={r["source"]:r for r in read(out/"donors.tsv")}
    seeds={(r["case"],r["arm"]):r["key"] for r in read(out/"pair.tsv")}
    instances=defaultdict(list)
    for r in read(out/"runs.tsv"):
        instances[tuple(r[k]for k in ARM)].append(r)
    check(len(instances)==4*(11*12 if cohort=="fresh" else 3*8),"missing controls")
    for (name,mode,m,arm),data in instances.items():
        check(list(range(WAVES+1))==[int(x["step"])for x in data],"missing donor")
        fixed=instances[name,"adaptive",m,"base"]
        for i,r in enumerate(data):
            check(observations[r["key"]]==int(r["price"]) and int(r["count"])>0,
                  "bad endpoint key")
            if not i:
                check(r["profile"]==r["tbr"]=="0","free induction")
                continue
            prev=data[i-1]
            expect=(fixed if mode=="fixed" else data)[i-1]["key"]
            if mode=="scout" and i==1:
                expect=seeds[name,arm]
            check(expect==r["source"],"feedback mismatch")
            if int(r["idle"]):
                check(prev["key"]==r["key"] and prev["count"]==r["count"]
                      and all(prev[k]==r[k]for k in METERS),"charging fixed point")
                continue
            rec=sources[expect]
            check(r["donor"]==rec["key"] and r["physical"]==rec["after"] and
                  r["source_price"]==rec["price"] and int(r["work"])>int(prev["work"]) and
                  all(int(r[k])-int(prev[k])==int(rec[k])for k in ("tbr","profile")),
                  "donor bill")
    return instances


def compare(first,second,counters):
    price=int(second["price"])-int(first["price"])
    log=log2(int(first["count"])/int(second["count"])) if not price else 0
    counters.update(cases=1,gain=price,win=int(price>0),loss=int(price<0),
        tie=int(price==0),larger=int(log>0),smaller=int(log<0),bits=log,
        changed=int(first["key"]!=second["key"]))


def opportunity(out):
    stats=defaultdict(Counter)
    nodes={(r["case"],r["id"]):int(r["price"])for r in read(out/"nodes.tsv")}
    for r in read(out/"pairs.tsv"):
        v,p=int(r["base"]),int(r["price"])
        x,y=(nodes[r["case"],r[k]] for k in ("a","b"))
        stats["history"].update(pairs=1,joint=int(int(r["shared"])>0),
            strict=int(p<v),paired=int(p<min(x,y)),pure=int(p<min(x,y) and x==y==v))
    for r in read(out/"physical.tsv"):
        a,b,v,p,ab=map(int,(r["left"],r["right"],r["old"],r["price"],r["ab"]))
        check(int(r["a"])==v==int(r["b"])-1 and int(r["reach"])==15,
              "unmatched physical test")
        q=int(r["joint"])>0
        stats[r["kind"]].update(pairs=1,joint=int(q),strict=int(p<v),paired=int(p<min(a,b)),
            pure=int(p<min(a,b)and a==b==v),flat=int(ab==v),gain=int(ab<v),hidden=int(q and ab>v))
    return [[k,*(r[j]for j in ("pairs","joint","strict","paired","pure","flat","gain","hidden"))]
            for k,r in stats.items()]


def inherited_path(folder,cohort,cases,labels,allocation,release):
    """A binary donor contains (m,a,b) iff it contains the three clades.

    A disjoint union of two children equal to the parent leaves no room
    for an intermediate clade. Singleton tips and the full root are implicit.
    """
    rights={(r["case"],r["method"]):uncode(r["a"])|uncode(r["b"])
            for r in read(folder/"offers.tsv")}
    widths={r["case"]:max(m.bit_count() for m,_ in uncode(r["rules"]))
            for r in read(folder/"opens.tsv")}
    trees={r["key"]:parse(r["clades"]) for r in read(folder/"donors.tsv")}
    for label in labels:
        name,mode,m=[label[k]for k in ("case","mode","method")]
        paid=rights[name,m]
        path=cases[name,mode,m,"both"]
        ctrl=cases[name,mode,m,"base"]
        old=len(paid)
        for i,r in enumerate(path):
            if i and not int(r["idle"]):
                clades=trees[r["donor"]]
                paid=frozenset((v,ab) for v,ab in paid if any(
                    q.bit_count() not in (1,widths[name]) and q not in clades for q in (v,*ab)))
            allocation[cohort,mode,m,i].update(cases=1,used=old,remain=len(paid),
                free=int(old>0 and not paid),gain=int(ctrl[i]["price"])-int(r["price"]))
        check(len(paid)==sum(int(label[k])for k in ("slotsA","slotsB")),
              "absorbed split count mismatch")
        # Compare the first exact visit to each common price below
        # the starting point. Collapse plateaux to one observation.
        n=int(path[0]["start"])
        def prices(seq):
            return {int(t["price"]):t for t in reversed(seq) if int(t["price"])<n}
        x,y=prices(path),prices(ctrl)
        for p in sorted(x.keys()&y.keys()):
            a,b=x[p],y[p]
            row=release[cohort,mode,m]
            compare(a,b,row)
            delta=[int(b[k])-int(a[k]) for k in METERS]
            row.update(earlier=int(min(delta)>=0 and max(delta)>0),
                       later=int(max(delta)<=0 and min(delta)<0),
                       **dict(zip(METERS,delta,strict=True)))


def report(out,publish):
    pair_rows=[]
    outcomes=defaultdict(Counter)
    differences=defaultdict(Counter)
    times=defaultdict(Counter)
    hits=[]
    edits=[]
    decisions=[]
    ablated=[]
    nno=[]
    inherited=defaultdict(Counter)
    allocation=defaultdict(Counter)
    same=defaultdict(Counter)
    pooled=defaultdict(Counter)
    for cohort,folder in (("fresh",out),("transfer",out/"transfer")):
        cases=audit(folder,cohort)
        choices={(r["case"],r["method"]):r for r in read(folder/"choices.tsv")}
        labels=read(folder/"ablation.tsv")
        inherited_path(folder,cohort,cases,labels,allocation,same)
        for r in labels:
            ablated.append(list(r.values()))
            case,mode,m=(r[k]for k in ("case","mode","method"))
            b,x,y,z=quarter(cases,(case,mode,m),"wave8")
            check((z["price"],z["count"])==(r["price"],r["count"]),"wrong AB tape")
            if mode=="fixed":
                for actual,(f,c) in zip((b,x,y),(("base","count0"),("left","countA"),
                                                ("right","countB")),strict=True):
                    check((actual["price"],actual["count"])==(r[f],r[c]),
                          "unequal external proposals")
            tape=int(r["base"])
            v,p=int(b["price"]),int(z["price"])
            check(p<=tape,"AB lost on its own tape")
            paid=sum(int(choices[case,m][k])for k in ("slotsA","slotsB"))
            live=sum(int(r[k])for k in ("slotsA","slotsB"))
            check(0<=live<=paid,"unpaid split")
            shift=v-tape
            inherited[cohort,mode,m].update(cases=1,paid=paid,
                restored=paid-live,all=int(live==0 and paid>0),
                wins=int(shift>0),losses=int(shift<0),gain=v-p,stream=shift,
                residual=tape-p,joint=int(int(r["joint"])>0),
                strict=int(p<min(int(r["left"]),int(r["right"]))))
        for r in choices.values():
            decisions.append(list(r.values()))
        for r in read(folder/"pair.tsv"):
            nno.append([r[x]for x in ("case","arm","price","key")])
        for h in sorted({k[:3]for k in cases}):
            name,mode,m=h
            start=int(cases[*h,"base"][0]["price"])
            for stage in STAGES:
                quad=quarter(cases,h,stage)
                v,a,b,p=[int(r["price"])for r in quad]
                old,new=quad[0],quad[3]
                rr=outcomes[cohort,stage,mode,m]
                compare(new,old,rr)
                paired=int(p<min(a,b,v))
                used=int(choices[name,m]["slotsA"])+int(choices[name,m]["slotsB"])
                rr.update(slots=used,paired=paired,waves=int(new["step"]),
                          **{k:int(new[k])for k in METERS})
                pair_rows.append([name,mode,m,stage,used,*[int(r["step"])for r in quad],
                    v,a,b,p,v-p,min(a,b)-p,old["count"],new["count"],
                    *(old[k]for k in METERS),*(new[k]for k in METERS)])
                contrasts=[]
                if mode=="adaptive":
                    contrasts.append(("feedback",("fixed",m)))
                    if m in ("matched","reserve","joint","uphill") and cohort=="fresh":
                        contrasts.append(("direct",("adaptive","direct")))
                if mode=="scout":
                    contrasts.append(("minimum",("adaptive",m)))
                for ref,other in contrasts:
                    rhs=quarter(cases,(name,*other),stage)[3]
                    compare(new,rhs,differences[cohort,stage,mode,m,ref])
                    if cohort=="fresh" and ref=="feedback":
                        group=name.split("-")[1]
                        pooled[stage,m,group].update(menus=1,
                          baseline=v,adaptive=p,fixed=int(rhs["price"]),
                          saved=v-p,feedback=int(rhs["price"])-p)
            source=[x["source"]for x in cases[*h,"both"][1:]]
            common=[x["source"]for x in cases[*h,"base"][1:]]
            point=next((i+1 for i,(l,r) in enumerate(zip(source,common,strict=True)) if l!=r),-1)
            edits.append([name,mode,m,point,sum(x!=y for x,y in zip(source,common,strict=True)),
                          cases[*h,"base"][-1]["key"],cases[*h,"both"][-1]["key"]])
            for which,target in [(f"minus{n}",start-n)for n in (1,4,8,12)]+[("629",629),("628",628)]:
                both={}
                for arm in ALL:
                    path=cases[*h,arm]
                    success=next((r for r in path if int(r["price"])<=target),None)
                    capped=next((r for r in trajectory(cases,(*h,arm),"budget")
                                 if int(r["price"])<=target),None)
                    both[arm]=success,capped
                    row=success or path[-1]
                    hits.append([name,mode,m,arm,which,target,int(success is not None),
                                 int(capped is not None),row["step"],*(row[k]for k in METERS)])
                (v,v0),(z,z0)=both["base"],both["both"]
                r=times[cohort,mode,m,which]
                r.update(cases=1,base=int(bool(v)),bought=int(bool(z)),capped_base=int(bool(v0)),
                         capped=int(bool(z0)),only=int(bool(z0) and not v0),miss=int(bool(v0)and not z0))
                if v and z:
                    delta=[int(v[k])-int(z[k])for k in METERS]
                    r.update(shared=1,earlier=int(min(delta)>=0 and max(delta)>0),
                             later=int(max(delta)<=0 and min(delta)<0),
                             **dict(zip(METERS,delta,strict=True)))
    def stats(store,names):
        return [[*key,*(format(r[k],".8f")if k=="bits" else r[k] for k in names.split())]
                for key,r in sorted(store.items())]
    short="cases win tie loss gain larger smaller bits changed"
    more=short+" slots paired waves profile tbr work"
    rate="cases base bought capped_base capped only miss shared earlier later profile tbr work"
    def emit(tag,head,rows):
        table(publish/("t21-"+tag+".tsv"),head,rows)
    emit("opportunity","menu pairs joint strict required pure physical_equal physical_strict off_tree",
         opportunity(out))
    emit("effects","cohort stage mode method "+more,stats(outcomes,more))
    emit("comparisons","cohort stage mode method control "+short,stats(differences,short))
    emit("timing","cohort mode method target "+rate,stats(times,rate))
    recovery="cases paid restored all gain stream residual wins losses joint strict"
    emit("inherited","cohort mode method "+recovery,stats(inherited,recovery))
    life="cases used remain free gain"
    emit("lifetime","cohort mode method wave "+life,stats(allocation,life))
    access="cases earlier later larger smaller bits changed profile tbr work"
    emit("equal-price","cohort mode method "+access,stats(same,access))
    check(len(pooled)==90 and all(x["menus"]==2 for x in pooled.values()),"missing repeated group")
    combined="menus baseline adaptive fixed saved feedback"
    emit("groups","stage method group "+combined,stats(pooled,combined))
    emit("paired","case mode method stage slots wave0 waveA waveB waveAB base left right price gain "
         "paired count0 count profile0 tbr0 work0 profile tbr work",pair_rows)
    emit("divergence","case mode method first waves control bought",edits)
    emit("scout","case arm price key",nno)
    for name,rows in (("choices",decisions),("ablation",ablated)):
        emit(name,(out/(name+".tsv")).read_text().splitlines()[0],rows)
    table(out/"hits.tsv","case mode method arm target price hit capped step profile tbr work",hits)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path)
    a=cli.parse_args()
    report(a.out,a.publish)
