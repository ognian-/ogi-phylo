"""Independently replay all native chart jobs and selected physical donors."""
from argparse import ArgumentParser
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import read,digest
from t22_live import CASES


def receipts(tool,folder,work):
    # Rebatch within a case. Job ordinal is the only changed byte field.
    commands=[]
    rows=[]
    head=None
    for p in sorted((folder/"native").glob("*.in")):
        first,text=p.read_bytes().split(b"\n",1)
        commands.append(text)
        header,*body=p.with_suffix(".tsv").read_bytes().splitlines(keepends=True)
        if head is None:
            head=header
        check(head==header and first==f"retain-v1 {len(body)}".encode(),"incomplete batch")
        for i,s in enumerate(body):
            index,fields=s.split(b"\t",1)
            check(int(index)==i,"missing ordinal")
            rows.append(str(len(rows)).encode()+b"\t"+fields)
    request=work/"request.in"
    request.write_bytes(f"retain-v1 {len(rows)}\n".encode()+b"".join(commands))
    record=work/"receipt.tsv"
    run([tool,"retain-splits",request,record],check=True)
    check(record.read_bytes()==head+b"".join(rows),"changed native quote")
    return len(commands),len(rows)


def replay(tool,out,all_calls):
    batches=jobs=donors=0
    for case in CASES:
        folder=out/case
        with TemporaryDirectory()as name:
            temp=Path(name)
            n,j=receipts(tool,folder,temp)
            batches+=n
            jobs+=j
            ledger={r["source"]:r for r in read(folder/"donors.tsv")}
            calls=read(folder/"runs.tsv")
            keys={r["source"]for r in calls if r["done"]=="1" and r["method"] in ("adaptive","recycle")}
            # Also check every first donation immediately after a strict refill.
            keys.update(r["key"]for r in calls if r["method"]=="recycle" and
                        r["wave"]!="0" and int(r["bought"])>0)
            check(keys<=ledger.keys(),"missing endpoint")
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
