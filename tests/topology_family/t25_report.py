"""Audit and tabulate matched physical interventions and live trajectories."""
from argparse import ArgumentParser
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from math import log2
from pathlib import Path
from statistics import median
from a15_founder import Experiment,check,table
from a15_founder_native import read
from t23_report import CAP
from t25_acquire import GROUPS,START
from t25_audit import audit,interventions
from t25_clock import RULES,plan,trial
from t25_live import ARMS
from t25_recombine import FIELDS
from t25_tariff import bill,sensitivity

STAGES=("start","wave8","cap1","cap2","cap3","cap6","stall","end")


def select(path,stage):
    if stage.startswith("cap"):
        n=int(stage[3:])
        return next((r for r in reversed(path)if all(a<=n*b for a,b in
                    zip(bill(r),CAP,strict=True))),None)
    if stage=="stall":
        return next(r for r in path if r["stall"]=="1")
    if stage=="wave8":
        return path[min(8,len(path)-1)]
    return path[0]if stage=="start"else path[-1]


def clock(out,publish,pairs):
    idx=lambda r:(int(r["seed"]),int(r["step"]),r["mode"])
    prices={idx(r):r for r in read(out/"clock.tsv")}
    offers={idx(r):r for g in range(GROUPS)for r in read(out/f"clock-{g}/results.tsv")}
    check(prices.keys()==offers.keys()and len(prices)==12*GROUPS*len(RULES),"unpaired clock")
    for (s,m),(a,b)in pairs.items():
        check(all(b[k]==offers[s,1,m][k]for k in ("physical","donor","profile","tbr","chart",
              "count","pairs")),"unmatched step 1")
    stats=[]
    rows=[]
    for step in (0,1,2,"all"):
        for mode in RULES:
            for ref in ("skip","first","stage"):
                d=Counter()
                for (s,i,m),a in prices.items():
                    if m!=mode or step not in (i,"all"):
                        continue
                    b=offers[s,i,m]
                    ctrl=prices[s,i,ref]
                    other=offers[s,i,ref]
                    gain=int(a["opening"])-int(a["price"])
                    acc=int(a["attempts"])
                    pre=int(ctrl["price"])-int(a["price"])
                    post=int(other["physical"])-int(b["physical"])
                    chart=int(other["chart"])-int(b["chart"])
                    d.update(n=1,zero=int(a["choice"]=="-1"),gain=gain,best=int(a["best"]),
                        hit=int(gain==int(a["best"])),calls=acc,joins=int(a["joins"]),
                        overflow=int(acc!=int(a["accepted"])),screen=int(a["screen"]),net4=4*gain-acc,
                        changed=int(a["key"]!=ctrl["key"]),pre=pre,post=post,chart=chart,
                        post_win=int(post>0),post_loss=int(post<0),chart_win=int(chart>0),
                        chart_loss=int(chart<0),reversed=int(pre>0>post),absorbed=int(pre>0 and post==0),
                        changed_donor=int(b["donor"]!=other["donor"]),profile=int(b["profile"]),
                        tbr=int(b["tbr"]))
                    if ref=="skip"and step!="all":
                        rows.append([s,i,m,*(a[k]for k in ("opening","first","second","same","choice",
                            "attempts","joins","screen","price","best")),b["physical"],b["chart"],
                            b["count"],b["profile"],b["tbr"],pre,post,chart])
                stats.append([step,mode,ref,*d.values()])
    table(publish/"t25-clock.tsv","step mode reference "+" ".join(d.keys()),stats)
    table(publish/"t25-decisions.tsv","seed step mode opening first second same choice calls joins screen "
          "price top5_gain physical chart count profile tbr pre_gain post_gain chart_gain",rows)


def compare(paths,x,y,stage):
    d=Counter(dict(pairs=0,win=0,tie=0,loss=0,gain=0,larger=0,smaller=0,bits=0,
                   saved_tbr=0,saved_profile=0,saved_grammar=0))
    for case in paths.values():
        a,b=(select(case[m],stage)for m in (x,y))
        if not a or not b:
            continue
        v=int(b["price"])-int(a["price"])
        bits=0 if v else log2(int(a["count"])/int(b["count"]))
        t,p,w=(l-r for l,r in zip(bill(b),bill(a),strict=True))
        d.update(pairs=1,win=int(v>0),tie=int(v==0),loss=int(v<0),gain=v,larger=int(bits>0),
            smaller=int(bits<0),bits=bits,saved_tbr=t,saved_profile=p,saved_grammar=w)
    d["bits"]=round(d["bits"],8)
    return [stage,x,y,*d.values()]


def summarize(cases,publish):
    endpoints=[]
    stats=[]
    comparisons=[]
    for stage in STAGES:
        for m in ARMS:
            records=[]
            for g,paths in cases.items():
                r=select(paths[m],stage)
                if r:
                    endpoints.append([g,m,stage,r["wave"],r["price"],r["count"],*bill(r),
                        r["quotes"],r["screen"],r["probe"],r["pending"],r["key"]])
                    records.append(r)
            scores=[int(r["price"])for r in records]
            costs=[sum(bill(r)[i]for r in records)for i in range(3)]
            stats.append([stage,m,len(records),sum(scores),min(scores,default="-"),
                       median(scores)if scores else "-",max(scores,default="-"),*costs])
            if m!="combined":
                comparisons.append(compare(cases,"combined",m,stage))
        for x,y in (("timed","once"),("once","base"),("single","no-retry"),
                    ("expose","single"),("expose","no-retry"),("no-retry","timed")):
            comparisons.append(compare(cases,x,y,stage))
    table(publish/"t25-endpoints.tsv","group method stage wave price count tbr profile grammar quotes "
          "screen probe pending key",endpoints)
    table(publish/"t25-summary.tsv","stage method observed sum min median max tbr profile grammar",stats)
    table(publish/"t25-matched.tsv","stage method control pairs win tie loss gain larger smaller bits "
          "saved_tbr saved_profile saved_grammar",comparisons)


def restart(cases,publish):
    rows=[]
    retry=[]
    for g,paths in cases.items():
        for m,path in paths.items():
            first=path[0]
            stop=select(path,"stall")
            last=path[-1]
            probes=[r for r in path if int(r["retry"])]
            for r in probes:
                prev=path[int(r["wave"])-1]
                extra=[v-w for v,w in zip(bill(r),bill(prev),strict=True)]
                retry.append([g,m,r["retry"],r["before"],r["physical"],r["price"],
                             r["fresh"],r["count"],*extra,r["source"]])
            initial=int(stop["price"])
            early=int(probes[-1]["price"])if probes else initial
            delta=initial-int(last["price"])
            work=[v-w for v,w in zip(bill(last),bill(stop),strict=True)]
            rows.append([g,m,first["price"],sum(int(r["local"])>0 for r in path),
                sum(int(r["packet"])for r in path),stop["wave"],initial,stop["count"],len(probes),
                initial-early,delta,last["wave"],last["price"],last["count"],*work])
    table(publish/"t25-stops.tsv","group method opening local_buys packet_rights stall price count "
          "probes direct_gain total_gain final_wave final_price final_count tbr profile grammar",rows)
    table(publish/"t25-retries.tsv","group method rank before physical price fresh count tbr profile "
          "grammar source",retry)


def group(args):
    trial(args)
    root,out,g,_=args
    return audit(Experiment(root),out,g)


def report(root,out,publish,workers):
    check(1<=workers<=2,"worker limit")
    publish.mkdir(exist_ok=True,parents=True)
    plan(root,out,verify=True)
    e=Experiment(root)
    pairs=interventions(e,root,out)
    with ProcessPoolExecutor(max_workers=workers)as pool:
        data=list(pool.map(group,((root,out,g,True)for g in range(GROUPS))))
    cases={g:entry[0]for g,entry in enumerate(data)}
    table(publish/"t25-recombine.tsv",FIELDS,[r for _,(rows,_)in data for r in rows])
    table(out/"pooled.tsv","group key price clades",[r for _,(_,rows)in data for r in rows])
    history=read(out/"lineages.tsv")
    common=[]
    for g in range(GROUPS):
        part=[r for r in history if int(r["group"])==g]
        work=[sum(int(r["work"])for r in part if int(r["step"])==i)for i in range(3)]
        tbr=[sum(int(r["tbr"])for r in part if int(r["step"])==i)for i in (1,2)]
        control=[pairs[int(r["seed"]),"skip"][1]["donor"]==r["key"]for r in part if r["step"]=="2"]
        common.append([g,*work,*tbr,sum(control)])
    table(publish/"t25-prefix.tsv","group direct profile_1 profile_2 tbr_1 tbr_2 same_key",common)
    clock(out,publish,pairs)
    summarize(cases,publish)
    restart(cases,publish)
    sensitivity(publish,cases)
    print("matched groups",len(cases),"from",START)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("root",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path)
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    report(a.root.resolve(),a.out.resolve(),a.publish.resolve(),a.workers)
