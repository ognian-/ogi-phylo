"""Rebatch every reservation and exact chart. Replay native proposal receipts."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
import json
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from a15_founder import check
from a15_founder_native import digest,read
from t22_replay import receipts
from t25_acquire import GROUPS


def donor(tool,source,target,expected):
    check(digest(source)==expected["start_pb"],"donation source changed")
    run([tool,"optimize","--source",source,"--out",target,"--threads","1",
         "--seconds","90","--refine","--tbr-passes","1"],capture_output=True,check=True)
    doc=json.loads((target/"RESULT.json").read_bytes())
    check(doc["status"]=="completed" and doc["terminal_chart_exact"]and
          doc["upper_bound"]==int(expected["after"]) and
          doc["tbr_work"]==int(expected["tbr"]) and doc["profile_work"]==int(expected["profile"])
          and digest(target/"witness.pb")==expected["witness_pb"],"changed native successor")


def replay_case(args):
    tool,out,g,all_calls=args
    live=out/f"live-{g}"
    with TemporaryDirectory()as d:
        temp=Path(d)
        batches,jobs=receipts(tool,live,temp)
        calls=0
        if all_calls:
            for r in read(out/"lineages.tsv"):
                seed,i=int(r["seed"]),int(r["step"])
                if not i or int(r["group"])!=g:
                    continue
                source=out/"parents"/str(seed)/("direct"if i==1 else "1")/"witness.pb"
                donor(tool,source,temp/str(calls),dict(start_pb=digest(source),after=r["score"],
                      tbr=r["tbr"],profile=r["work"],witness_pb=r["sha256"]))
                calls+=1
        for kind in ("install","clock","live"):
            base=out/f"{kind}-{g}"
            ledger={r["source"]:r for r in read(base/"donors.tsv")}
            keys=ledger.keys()
            if kind=="live"and not all_calls:
                keys={r["source"]for r in read(base/"runs.tsv")if r["retry"]!="0"or r["stall"]=="1"
                      or r["done"]=="1"or r["packet"]!="0"or r["local"]!="0"}
                check(keys and keys<=ledger.keys(),"empty sample")
            for key in sorted(keys):
                source=base/"donor"/key/"start.pb"
                donor(tool,source,temp/str(calls),ledger[key])
                calls+=1
    print("replayed",g,batches,jobs,calls,flush=True)
    return batches,jobs,calls


def replay(tool,out,all_calls,workers):
    check(1<=workers<=2,"worker limit")
    with ProcessPoolExecutor(max_workers=workers)as pool:
        stats=list(pool.map(replay_case,((tool,out,g,all_calls)for g in range(GROUPS))))
    print("verified batches, charts and donations",*(sum(s) for s in zip(*stats,strict=True)))


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("tool",type=Path)
    cli.add_argument("out",type=Path)
    cli.add_argument("--all",action="store_true")
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    replay(a.tool.resolve(),a.out.resolve(),a.all,a.workers)
