"""A20.1 receipt mutations, input rejection and stopped plans."""
from argparse import ArgumentParser
from pathlib import Path
import shutil
from a19_chai import check,table,read
from a20_chai import SCOPE,invoke


def run(tool, data, out, guards):
    guards.mkdir()
    tests = []
    src = data/SCOPE/"chai/p4/founder.pb"
    target = guards/"bad"
    for label,lines in [
        ("width","tight\t14\ntight\t1,2"),
        ("out-of-order","tight\t2,1\ntight\t3"),
        ("duplicate","tight\t1,2\ntight\t1,2"),
        ("missing","tight\t1,2"),
        ("unknown","offer\t1,2\ntight\t3"),
        ("polarity","require\t3\nforbid\t3\ntight\t1,2\ntight\t3"),
        ("cross","require\t3\nrequire\t6\ntight\t1,2\ntight\t3"),
        ("foreign","require\t80001\ntight\t1,2\ntight\t3")]:
        f=guards/f"{label}.tsv"
        f.write_text("kind\tvalue\n"+lines+"\n")
        tests.append((label,invoke(tool,"plan-topologies",src,f,target,expect=False)))
    for label,flag,limit in [("early","--work","1"),("late","--work",str(next(int(r["work"])-1 for r in read(out/"chai-runtime.tsv") if r["case"]=="p4"))),("memory","--memory-mib","1")]:
        if label == "memory":
            source = data/"larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d8/solution/witness.pb"
            spec = out/"d8-free.tsv"
        else:
            source,spec = src,out/"p4.tsv"
        tests.append((label,invoke(tool,"plan-topologies",source,spec,target,flag,limit,expect=False)))
    for filename in ["RESULT.json","pivot-scan.tsv","pivot-options.tsv","pivot-cuts.tsv"]:
        proof=guards/filename.split(".")[0]
        shutil.copytree(out/"p4",proof)
        obj = proof/filename
        obj.write_bytes(obj.read_bytes()[:-1])
        tests.append((filename,invoke(tool,"verify-plan",src,out/"p4.tsv",proof,expect=False)))
    extra = guards/"stale.tsv"
    extra.write_text((out/"p4.tsv").read_text()+"require\t3\n")
    tests.append(("stale",invoke(tool,"verify-plan",src,extra,out/"p4",expect=False)))
    check(all(reason for _,reason in tests),"empty failure reason")
    table(guards/"chai-controls.tsv","case reason",tests)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for key in ["tool","data","out","guards"]:
        cli.add_argument(key,type=Path)
    args=cli.parse_args()
    run(args.tool,args.data,args.out,args.guards)
