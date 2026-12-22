"""Rebatch every native chart and replay physical endpoint and intervention donors."""
from argparse import ArgumentParser
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import read,digest
from t22_replay import receipts
from t23_replication import ROOTS,cohort_path


def sample(folder):
    keys={r["source"]for r in read(folder/"runs.tsv") if r["done"]=="1"
          and r["method"] in ("gate","recycle")}
    shadow=read(folder/"shadow.tsv")
    # Include the first actual replacement, and the first quote that
    # changes a tied handoff without admitting a single new right.
    for event in (lambda r:int(r["buy"])>0,
                  lambda r:r["buy"]=="0" and r["launchq"]!=r["launch1"]):
        row=next((r for r in shadow if event(r)),None)
        if row:
            keys.update(row["launch"+i]for i in "01q")
    return keys


def replay(tool,out,all_calls):
    batches=jobs=donors=0
    for name,cases in ROOTS:
        for case in cases:
            folder=cohort_path(out,name)/case
            with TemporaryDirectory()as d:
                temp=Path(d)
                n,j=receipts(tool,folder,temp)
                batches+=n
                jobs+=j
                ledger={r["source"]:r for r in read(folder/"donors.tsv")}
                keys=sample(folder)
                check(keys and keys<=ledger.keys(),"missing endpoint")
                for key in sorted(ledger if all_calls else keys):
                    expected=ledger[key]
                    source=folder/"donor"/key/"start.pb"
                    check(digest(source)==expected["start_pb"],"changed donor")
                    target=temp/str(donors)
                    run([tool,"optimize","--source",source,"--out",target,"--threads","1",
                         "--seconds","90","--refine","--tbr-passes","1"],capture_output=True,check=True)
                    doc=json.loads((target/"RESULT.json").read_bytes())
                    check(doc["status"]=="completed" and doc["terminal_chart_exact"]and
                        doc["upper_bound"]==int(expected["after"]) and
                        doc["tbr_work"]==int(expected["tbr"]) and doc["profile_work"]==int(expected["profile"])
                        and digest(target/"witness.pb")==expected["witness_pb"],"changed physical donor")
                    donors+=1
    print("verified native batches, queries, physical donations",batches,jobs,donors)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("tool",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--all",action="store_true")
    args=cli.parse_args()
    replay(args.tool.resolve(),args.out.resolve(),args.all)
