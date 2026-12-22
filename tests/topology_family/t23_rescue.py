"""Exploratory terminal tie intervention after the early-11 donor fork."""
from argparse import ArgumentParser
from collections import defaultdict
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from a15_founder import Experiment,check,parse,proper,table
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import literal_tree
from t20_live import argmax
from t21_live import get_donor
from t21_menu import uncode
from t22_audit import physical
from t22_replay import receipts
from t23_acquire import TOOL,BINARY
from t23_live import SEATS,frames,quotes
from t23_report import bill,select
from t23_replication import ROOTS,cohort_path,configure

ARMS=("once","gate","eager")


def reprice(folder,case):
    """Exact post hoc replay of checking the trim signal on every change.

    Only valid when every skipped query bought nothing and the handoff
    was a separate canonical solve. Refuse extrapolation on other data.
    """
    rows=read(folder/case/"runs.tsv")
    forecast={r["wave"]:r for r in read(folder/case/"predictions.tsv")
              if r["method"]=="eager"and r["mode"]=="trim"}
    once=[r for r in rows if r["method"]=="once"]
    gate=[r for r in rows if r["method"]=="gate"]
    profile=[]
    prev=work=calls=saved=0
    for r in rows:
        if r["method"]!="eager":
            continue
        wave=r["wave"]
        check(r["trace"]=="0","uncanonicalized handoff")
        increment=int(r["quotes"])-prev
        prev=int(r["quotes"])
        if wave!="0" and r["quoted"]=="1":
            signal=forecast[wave]
            work+=int(signal["work"])
            if int(signal["gain"])>0:
                calls+=1
            else:
                check(r["bought"]=="0","unobserved alternative path")
                saved+=increment
        profile.append(dict(r,screen=work,quotes=prev-saved))
    for stage in ("cap1","cap2","cap3","end"):
        x,y,z=[select(p,stage)for p in (profile,once,gate)]
        yield [case,stage,x["wave"],x["price"],y["price"],z["price"],x["count"],*bill(x),
               x["quotes"],x["screen"],len(forecast),calls,saved]


def study(e,root,folder,case,out):
    base,bank,_=frames(e,folder,case)
    data=folder/case
    dest=out/"rescue"/case
    dest.mkdir(exist_ok=True,parents=True)
    visible={r["key"]:r for r in read(data/"witnesses.tsv")}
    events={(r["method"],r["wave"]):r for r in read(data/"events.tsv")}
    paths=defaultdict(list)
    for r in read(data/"runs.tsv"):
        paths[r["method"]].append(r)
    bids={}
    start={}
    for m in ARMS:
        menu=base
        for r in paths[m]:
            if r["wave"]!="0":
                menu|=physical(e,visible[r["donor"]])
            menu|=uncode(events[m,r["wave"]]["bought"])
        z=paths[m][-1]
        k=SEATS-int(z["pending"])
        k0=z["key"]
        u=e.read(parse(visible[k0]["clades"]))
        check(k0==z["source"]==u.key.hex() and z["done"]=="1"and z["fresh"]=="0"
              and literal_tree(u)<=menu and len(menu)==int(z["rules"]) and
              price(e,menu)[:2]==(int(z["price"]),int(z["count"])),"wrong stop")
        bids[m]=menu,bank-menu,k
        start[m]=u
    tool=root/BINARY
    replies=quotes(e,tool,dest,"rescue",bids)
    stats=[]
    waves=[]
    donors=[]
    cache={}
    observed=defaultdict(set)
    charts={}
    def seen(t):
        observed[e.score(t)].add(proper(t))
        return t.key.hex()
    def continue_from(m,policy,t,menu):
        tbr=profiles=chart=0
        for i in range(1,101):
            d,p,w=get_donor(e,tool,t,dest,cache,donors)
            inc=literal_tree(d)-menu
            menu|=inc
            if menu not in charts:
                charts[menu]=argmax(tool,dest,"resume-"+str(len(charts)),e,{0:menu})[0]
            nxt,v,n,_,budget,_=charts[menu]
            profiles+=p
            tbr+=w
            chart+=budget
            check(v<=e.score(d)<=e.score(t)and literal_tree(nxt)<=menu,"invalid continuation")
            waves.append([case,m,policy,i,seen(t),seen(d),e.score(d),len(inc),seen(nxt),
                          v,n,p,w,budget])
            if not inc and nxt.key==t.key:
                return i,v,n,tbr,profiles,chart
            t=nxt
        raise RuntimeError("unclosed rescue")
    for m in ARMS:
        z=paths[m][-1]
        q,rights,work=replies[m]
        u=start[m]
        menu=bids[m][0]
        v,n=int(z["price"]),int(z["count"])
        check(bool(rights)==(e.score(q)<v),"bad quote")
        active=not rights and u.key!=q.key
        prior=sum(int(z[k])for k in ("chart","quotes","screen"))
        if active:
            # At equal price and zero rights, both trees are already
            # feasible. Re-run the canonical control, too.
            check(literal_tree(q)<=menu and v==e.score(q),"paid tie launch")
            c=continue_from(m,"retry",u,menu)
            check(c[:3]==(1,v,n)and waves[-1][5]==z["donor"],"canonical drift")
            x=continue_from(m,"rescue",q,menu)
        else:
            c=x=(0,v,n,0,0,0)
        stats.append([case,m,v,n,seen(u),e.score(q),len(rights),seen(q),int(active),work,
                      *c[3:],*x,v-x[1],int(z["tbr"])+x[3],int(z["profile"])+x[4],
                      prior+work+x[5],paths["bank"][-1]["price"],paths["full"][-1]["price"]])
    e.verify(observed)
    table(dest/"donors.tsv","source price key after profile tbr start_pb witness_pb clades",donors)
    return stats,waves


def execute(root,out,publish):
    configure()
    check(digest(root/BINARY)==TOOL,"wrong binary")
    e=Experiment(root)
    rows=[]
    calls=[]
    hindsight=[]
    for group,cases in ROOTS:
        for case in cases:
            result,waves=study(e,root,cohort_path(out,group),case,out)
            rows.extend(result)
            calls.extend(waves)
            hindsight.extend(reprice(cohort_path(out,group),case))
    table(publish/"t23-eager-screen.tsv","case stage wave price once gate count tbr profile grammar "
          "quotes screen tested_end calls_end saved_end",hindsight)
    table(publish/"t23-rescue.tsv","case method before count0 source quote bought offer active query "
          "retry_tbr retry_profile retry_chart waves after count tbr profile chart gain "
          "total_tbr total_profile total_grammar bank full",rows)
    table(publish/"t23-rescue-waves.tsv","case method arm wave source donor physical fresh key price "
          "count profile tbr chart",calls)
    print("rescues audited",len(rows),len(calls),flush=True)


def native(tool,out):
    batches=jobs=donors=0
    for _,cases in ROOTS:
        for case in cases:
            folder=out/"rescue"/case
            with TemporaryDirectory()as name:
                temp=Path(name)
                b,q=receipts(tool,folder,temp)
                batches+=b
                jobs+=q
                for expected in read(folder/"donors.tsv"):
                    source=folder/"donor"/expected["source"]/"start.pb"
                    check(digest(source)==expected["start_pb"],"changed retry")
                    target=temp/str(donors)
                    run([tool,"optimize","--source",source,"--out",target,"--threads","1",
                         "--seconds","90","--refine","--tbr-passes","1"],capture_output=True,check=True)
                    r=json.loads((target/"RESULT.json").read_bytes())
                    check(r["status"]=="completed" and r["terminal_chart_exact"]and
                        r["upper_bound"]==int(expected["after"]) and
                        r["tbr_work"]==int(expected["tbr"]) and r["profile_work"]==int(expected["profile"])
                        and digest(target/"witness.pb")==expected["witness_pb"],"changed retry result")
                    donors+=1
    print("verified rescue batches, queries, donations",batches,jobs,donors)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("--native",action="store_true")
    cli.add_argument("source",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path,nargs="?")
    args=cli.parse_args()
    if args.native:
        native(args.source.resolve(),args.out.resolve())
    else:
        execute(args.source.resolve(),args.out.resolve(),args.publish)
