"""New UPGMA d10 groups and single-step physical donor acquisition."""
import json
from argparse import ArgumentParser
from pathlib import Path
from subprocess import run

from a15_founder import Experiment, check, measurements, proper, table, tags
from a15_founder_native import digest, inspect, optimize
from t16_founder_starts import average_linkage

TOOL="f6002221b0a45f60630abf55f876b9db8b4db5fe8cf0fe77aa7faae9cd7f1fdf"


def literal(e,path):
    score,_,present,_=measurements(path,e.ranks,e.identity,e.columns)
    t=e.read(frozenset(present-e.tips.keys()-{e.full}))
    check(e.score(t)==score,"literal readback")
    return t


def donor(e,tool,source,path):
    if not (path/"RESULT.json").exists():
        r=run([tool,"optimize","--source",source,"--out",path,"--threads","1",
               "--seconds","90","--refine","--tbr-passes","1"],capture_output=True)
        check(r.returncode==0,r.stderr.decode())
    doc=json.loads((path/"RESULT.json").read_bytes())
    check(doc["status"]=="completed" and doc["terminal_chart_exact"]
          and doc["settings"]["tbr_passes"]==1 and doc["settings"]["threads"]==1
          and digest(path/"source.pb")==digest(source),"incomplete donation")
    t=literal(e,path/"witness.pb")
    check(doc["upper_bound"]==e.score(t)<=doc["opening_total"],"donation price")
    return t,doc["profile_work"],doc["tbr_work"]


def acquire(root,tool,out):
    check(digest(tool)==TOOL,"different native executable")
    out.mkdir(parents=True,exist_ok=True)
    spec=Path(__file__).with_name("t21_protocol.txt")
    check(not (out/"protocol.txt").exists() or digest(out/"protocol.txt")==digest(spec),"protocol drift")
    (out/"protocol.txt").write_bytes(spec.read_bytes())
    e=Experiment(root)
    e.memo={}
    rows=[]
    for i in range(24):
        seed=38101+i
        folder=out/"parents"/str(seed)
        folder.mkdir(parents=True,exist_ok=True)
        first=folder/"initial.pb"
        start=average_linkage(e,seed)
        e.export(start,first)
        direct=folder/"direct"
        report=optimize(e,tool,first,direct)
        stats,_=inspect(e,report,str(seed),direct)
        src=direct/"witness.pb"
        cur=literal(e,src)
        for step in range(9):
            if step:
                path=folder/str(step)
                cur,work,tbr=donor(e,tool,src,path)
                src=path/"witness.pb"
            else:
                work,tbr=stats[-4]+stats[-3],0
            rows.append([seed,i//4,i%4,step,e.score(start),e.score(cur),work,tbr,
                         cur.key.hex(),digest(src),tags(proper(cur))])
        print("acquired",seed,flush=True)
    table(out/"lineages.tsv","seed group donor step entry score work tbr key sha256 clades",rows)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","tool","out"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    acquire(a.root,a.tool,a.out)
