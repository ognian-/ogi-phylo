"""Fresh reference grammars under the two S31 native settings."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from time import perf_counter_ns

from optimal import check, literal
from s31_census import save
from s32_separator_cases import panels


OPTIONS = ("--direct","--work","2000000000","--memory-mib","768","--seconds","600")
PIN = "f09f4f02b93bd470c0e309250648cba0f289c816b793a292040e124c218c6d4e"
TABLE = ("case setting tips complete score trees work chart replay verify "
         "max_table closure source grammar reason")


def source(case):
    return literal(case.rows[0],[(f"t{i:03d}",x) for i,x in enumerate(case.rows[1:])])


def invoke(tool, args):
    p = subprocess.run([tool,*args],text=True,capture_output=True,timeout=650,
                       env={"LC_ALL":"C","PATH":"/nonexistent"})
    check(p.returncode>=0 and (not p.returncode or "work limit" in p.stderr or
                              "exceeds 16 units" in p.stderr),str((args,p.stderr)))
    return json.loads(p.stdout if p.returncode==0 else p.stderr)


def run(tool, root, fresh):
    if fresh:
        check(sha256(tool.read_bytes()).hexdigest()==PIN,"use the frozen S31 build")
        (root/"native").mkdir()
    ledger,clock = [],[]
    for case in panels():
        if not case.native:
            continue
        file = root/"native"/(case.name+".pb")
        raw = source(case)
        digest = sha256(raw).hexdigest()
        if fresh:
            file.write_bytes(raw)
        check(file.read_bytes()==raw,"reference input mismatch")
        for setting in ("direct","decompose"):
            folder = root/"native"/(case.name+"-"+setting)
            record = folder.with_suffix(".json")
            opts = ["--source",file,*OPTIONS]
            if setting=="decompose":
                opts.append("--decompose")
            if fresh:
                t0 = perf_counter_ns()
                result = invoke(tool,["optimal-topologies","--out",folder,*opts])
                t1 = perf_counter_ns()
                if result["complete"]:
                    replay = invoke(tool,["verify-topologies","--result",folder,*opts])
                    check(replay["complete"],"unverified chart")
                else:
                    replay = None
                clock.append((case.name,setting,t1-t0,perf_counter_ns()-t1))
                for receipt in (result,replay):
                    if receipt:
                        receipt.pop("elapsed_ns",None)
                        receipt.pop("peak_bytes",None)
                record.write_text(json.dumps([result,replay],sort_keys=True)+"\n")
            result,replay = json.loads(record.read_text())
            prefix = case.name,setting,len(case.rows)-1
            if result["complete"]:
                r = json.loads((folder/"RESULT.json").read_text())
                check(r["complete"] and r["global_coverage"] and replay["complete"] and
                      r["source_sha256"]==digest and int(r["represented_trees"])>0,
                      "unverified reference")
                grammar = sha256((folder/"grammar.tsv").read_bytes()).hexdigest()
                row = (*prefix,1,r["minimum_changes"],r["represented_trees"],result["work"],
                       r["chart_work"],r["replay_work"],replay["work"],r["max_table_arity"],
                       r["forced_clades"],digest,grammar,"-")
            else:
                check(not folder.exists() and replay is None,"incomplete receipt")
                row = (*prefix,0,"-","-",result["work"],"-","-","-","-","-",digest,"-",result["error"])
            ledger.append(row)
            if fresh:
                print(*row[:10],row[-1],flush=True)
    if fresh:
        save(root/"native-clock.tsv","case setting build_ns verify_ns",clock)
    return ledger


if __name__=="__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("tool",type=Path)
    cli.add_argument("out",type=Path)
    args = cli.parse_args()
    save(args.out/"s32-separator-native.tsv",TABLE,run(args.tool,args.out,True))
