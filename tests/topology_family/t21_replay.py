"""Direct byte and work replay of the first adaptive AB and uphill scout donors."""
from argparse import ArgumentParser
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import digest, read


def replay(tool,work,all_calls):
    total=0
    with TemporaryDirectory() as td:
        for folder in (work,work/"transfer"):
            picked={r["source"]for r in read(folder/"runs.tsv")if r["step"]=="1"
                    and r["arm"]=="both" and (r["mode"]=="scout" or
                    (r["mode"]=="adaptive" and r["method"] in ("uphill","direct")))}
            todo={r["source"]:r for r in read(folder/"donors.tsv")}
            check(picked and picked<=todo.keys(),"missing first scout")
            for key in sorted(todo if all_calls else picked):
                claim=todo[key]
                first=folder/"donor"/key/"start.pb"
                check(digest(first)==claim["start_pb"],"changed donor input")
                out=Path(td)/str(total)
                run([tool,"optimize","--source",first,"--out",out,"--threads","1",
                     "--seconds","90","--refine","--tbr-passes","1"],capture_output=True,check=True)
                doc=json.loads((out/"RESULT.json").read_bytes())
                check(doc["status"]=="completed" and doc["terminal_chart_exact"] and
                      doc["upper_bound"]==int(claim["after"]) and
                      doc["tbr_work"]==int(claim["tbr"]) and doc["profile_work"]==int(claim["profile"]) and
                      digest(out/"witness.pb")==claim["witness_pb"],"physical replay mismatch")
                total+=1
    print("verified physical donor calls",total)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("tool",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--all",action="store_true")
    args=cli.parse_args()
    replay(args.tool,args.out,args.all)
