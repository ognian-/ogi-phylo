"""Matched physical check of the two training-stable cherry preferences."""
from argparse import ArgumentParser
from collections import defaultdict
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from a15_founder import Experiment,check,named,parse,proper,table
from a15_founder_native import digest,read
from t19_replan import literal_tree
from t20_live import argmax
from t21_live import get_donor
from t21_menu import uncode
from t22_audit import physical
from t22_replay import receipts
from t24_live import BINARY,CASES,TOOL,frames


def acquire(root,out,publish):
    tool=root/BINARY
    check(digest(tool)==TOOL,"wrong binary")
    coeff={int(r["clade"],16):int(r["stable"])for r in read(out/"transfer-weights.tsv")
           if int(r["stable"])}
    m,n=sorted(coeff,key=coeff.get)
    triangle=m|n
    check(coeff[m]==-1 and coeff[n]==1 and m.bit_count()==n.bit_count()==2 and
          triangle.bit_count()==3,"different training signature")
    cls={m:"minus",m^n:"other",n:"plus"}
    e=Experiment(root)
    results=[]
    for case in CASES:
        folder=out/case
        target=out/"marker"/case
        target.mkdir(parents=True,exist_ok=True)
        views={r["key"]:r for r in read(folder/"witnesses.tsv")}
        steps=[r for r in read(folder/"runs.tsv")if r["method"]=="once"]
        events={r["wave"]:uncode(r["bought"])for r in read(folder/"events.tsv")
                if r["method"]=="once"}
        view=frames(e,out,case)[0]
        for r in steps:
            view|=events[r["wave"]]
            if r["wave"]!="0":
                view|=physical(e,views[r["donor"]])
        stop=steps[-1]
        z=stop["key"]
        original=parse(views[z]["clades"])
        if triangle not in original:
            results.append([case,"absent",*(["-"]*14)])
            continue
        old,=cls.keys()&original
        exterior=original-{old}
        canonical=e.read(original)
        before=e.score(canonical)
        anchor=named(canonical,triangle)
        accepted={}
        offers=[]
        for k,tag in cls.items():
            tmp=e.read(exterior|{k})
            q=named(tmp,triangle)
            same=int((q.profile,q.cost)==(anchor.profile,anchor.cost))
            absent=len(literal_tree(tmp)-view)
            value=e.score(tmp)
            legal=not absent and value==before
            offers.append([case,tag,cls[old],before,absent,value,same,int(legal),tmp.key.hex()])
            if legal:
                accepted[tag]=tmp
        check(cls[old] in accepted and accepted[cls[old]].key.hex()==z,"lost stop")
        table(target/"choices.tsv","case tag original price absent score same legal source",offers)
        launches={}
        donors=[]
        memo={}
        audit=defaultdict(set)
        for tag,u in accepted.items():
            if u.key.hex()==z:
                d=e.read(parse(views[stop["donor"]]["clades"]))
                cost=next(r for r in read(folder/"donors.tsv")if r["source"]==z)
                p,b=int(cost["profile"]),int(cost["tbr"])
            else:
                d,p,b=get_donor(e,tool,u,target,memo,donors)
            audit[before].add(proper(u))
            audit[e.score(d)].add(proper(d))
            launches[tag]=d,p,b
        chart=argmax(tool,target,"trial",e,{k:view|literal_tree(x[0])for k,x in launches.items()})
        for row in offers:
            tag=row[1]
            if tag not in launches:
                results.append(row+["-"]*7)
                continue
            d,p,b=launches[tag]
            t,value,count,_,w,_=chart[tag]
            audit[value].add(proper(t))
            check(value<=e.score(d)<=before,"bad cherry price")
            results.append(row+[d.key.hex(),e.score(d),value,count,b,p,w])
        e.verify(audit)
        table(target/"donors.tsv","source price key after profile tbr start_pb witness_pb clades",donors)
    table(publish/"t24-marker.tsv","case tag original price absent score same legal source donor "
          "physical after count tbr profile grammar",results)


def replay(tool,out):
    jobs=donors=0
    for case in CASES:
        folder=out/"marker"/case
        if not (folder/"choices.tsv").exists():
            continue
        with TemporaryDirectory()as name:
            temp=Path(name)
            jobs+=receipts(tool,folder,temp)[1]
            for d in read(folder/"donors.tsv"):
                src=folder/"donor"/d["source"]/"start.pb"
                check(digest(src)==d["start_pb"],"cherry source")
                target=temp/str(donors)
                run([tool,"optimize","--source",src,"--out",target,"--threads","1",
                     "--seconds","90","--refine","--tbr-passes","1"],capture_output=True,check=True)
                r=json.loads((target/"RESULT.json").read_bytes())
                check(r["status"]=="completed" and r["terminal_chart_exact"]and
                    r["upper_bound"]==int(d["after"]) and r["tbr_work"]==int(d["tbr"]) and
                    r["profile_work"]==int(d["profile"]) and
                    digest(target/"witness.pb")==d["witness_pb"],"changed matched pair")
                donors+=1
    print("verified matched cherry jobs and donations",jobs,donors)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("--native",action="store_true")
    cli.add_argument("input",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("publish",type=Path,nargs="?")
    args=cli.parse_args()
    if args.native:
        replay(args.input.resolve(),args.out.resolve())
    else:
        acquire(args.input.resolve(),args.out.resolve(),args.publish)
