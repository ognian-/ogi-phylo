"""A20.1 rerun the previous price certificate under the new 628 signed premises."""
from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
import subprocess

from a19_chai import check, digest, read, result, table
from a19_chai_audit import decode
from a20_chai import COLD, groups, invoke


def reprice(tool,data,out,leaves):
    out.mkdir(exist_ok=False)
    signed = read(leaves)
    check(len(signed)==1165, "unexpected wave-eight size")
    table(out/"address.tsv","id box piece path",[(i+1, r["box"], r["piece"], r["path"]) for i,r in enumerate(signed)])
    table(out/"mapped.tsv","box piece required forbidden mass max_cells",
          [(i+1,1,r["required"],r["forbidden"],r["mass"],r["max_cells"]) for i,r in enumerate(signed)])
    base = data/COLD/"public/cold/d10/solution"
    path = out/"prices"
    metrics = []
    for op,flag in (("plan-topologies","--out"),("verify-plan","--result")):
        args=[tool,op,"--source",base/"witness.pb","--certificate",base/"certificate","--pressure",out/"mapped.tsv",
              "--pressure-arm","fixed","--work","8000000000000","--seconds","600",flag,path]
        stats=json.loads(subprocess.check_output(args))
        metrics.append(("pressure",op,*[stats[k] for k in ("work","peak_bytes","elapsed_ns")]))
        print("pressure",op,stats,flush=True)
    table(out/"chai-wave-runtime.tsv","case operation work peak_bytes elapsed_ns",metrics)
    v = result(path)
    check(v["domains_sha256"]==digest(out/"mapped.tsv"), "changed domain")
    table(out/"chai-wave-input.tsv","rows leaves mapping proof",
          [(len(signed),digest(leaves),digest(out/"mapped.tsv"),digest(path/"RESULT.json"))])


def signed_panels(data,out):
    base = data/COLD/"public/cold/d10/solution"
    path = out/"prices"
    supports = groups(path/"pressure-families.tsv")
    last = {int(r["box"]):r["forced_blocks"] for r in read(path/"pressure-steps.tsv")}
    signed = read(out/"mapped.tsv")
    fields = Counter()
    for i,r in enumerate(read(path/"pressure.tsv"),1):
        check(int(r["box"]) == i and int(r["piece"]) == 1, "wrong address")
        if r["outcome"] not in ("same","narrow"):
            continue
        active = [] if last[i]=="-" else list(map(int,last[i].split(",")))
        fields[len(active)] += 1
        if len(active) >= 2:
            q = signed[i-1]
            yield (f"w{i}",base/"witness.pb",[supports[k] for k in active],
                   decode(q["required"])|decode(r["additions"]),decode(q["forbidden"]))
    table(out/"chai-wave-counts.tsv","active domains",sorted(fields.items()))


def scan(tool,data,out):
    metrics = []
    for name,src,blocks,req,ban in signed_panels(data,out):
        spec = out/f"{name}.tsv"
        rows = [("require",format(x,"x")) for x in sorted(req)] + [("forbid",format(x,"x")) for x in sorted(ban)]
        rows += [("tight",",".join(map(str,b))) for b in blocks]
        table(spec,"kind value",rows)
        for op in ("plan-topologies","verify-plan"):
            metrics.append([name,op,*invoke(tool,op,src,spec,out/name)])
        rows = read(out/name/"pivot-scan.tsv")
        print(name,len(blocks),len(rows),sum(int(r["added"]) for r in rows),
              sum(int(r["contradiction"])!=0 for r in rows),flush=True)
        table(out/"chai-wave-scan-runtime.tsv","case operation work peak_bytes elapsed_ns",metrics)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for key in ["tool","data","out","leaves"]:
        cli.add_argument(key,type=Path)
    cli.add_argument("--stage",choices=["reprice","scan","audit","all"],default="all")
    args=cli.parse_args()
    if args.stage in ("reprice","all"):
        reprice(args.tool,args.data,args.out,args.leaves)
    if args.stage in ("scan","all"):
        scan(args.tool,args.data,args.out)
    if args.stage in ("audit","all"):
        from a20_chai_audit import run
        run(args.data,args.out,signed_panels(args.data,args.out))
        (args.out/"chai-results.tsv").rename(args.out/"chai-wave-results.tsv")
