"""Incremental, fresh restricted and ordinary pricing under seeded menu edits."""
from collections import defaultdict
import csv
import json
from pathlib import Path
import random
import subprocess
import sys
from count import message, varint


def star(n, width, rng):
    labels = [bytes((97 + i,)) for i in range(n)]
    data = message(3, b"r") + message(4, b"A" * max(1, width))
    data += message(2, b"\x08\x01") + message(2, b"\x08\x02")
    data += message(1, b"\x08\x01\x10\x01\x20\x02")
    for i, label in enumerate(labels):
        data += message(2, b"\x08" + varint(i + 3) + message(2, label))
        edge = b"\x08" + varint(i + 2) + b"\x10\x02\x18" + varint(i) + b"\x20" + varint(i + 3)
        for k in range(width):
            state = rng.randrange(4)
            if state:
                edge += message(5, b"\x08" + varint(k + 1) + b"\x18" + varint(state))
        data += message(1, edge)
    return data


def menu(n, rng):
    items = list(1 << i for i in range(n))
    pairs = {}
    while len(items)>1:
        x = items.pop(rng.randrange(len(items)))
        y = items.pop(rng.randrange(len(items)))
        items.append(x|y)
        pairs[x|y] = min(x,y), max(x,y)
    return pairs


def main(binary, work):
    work.mkdir(parents=True)
    rng = random.Random(20261222)
    totals = defaultdict(int)
    for rep in range(24):
        d = work / str(rep)
        d.mkdir()
        n = rng.randint(4,10)
        width = rng.choice((0,1,2,7,17,31))
        (d/"tree.pb").write_bytes(star(n,width,rng))
        stem = menu(n,rng)
        states = {m:i for i,m in enumerate(sorted(set(stem)|{1<<j for j in range(n)}))}
        with (d/"stem.tsv").open("w") as stream:
            print("state\tmask\tnamed_count\tchildren",file=stream)
            for m,i in states.items():
                child = "/".join(str(states[j]) for j in stem[m]) if m in stem else "-"
                print(f"{i}\t{m:x}\t1\t{child}",file=stream)
        paths = ["stem.tsv"]
        last = None
        for step in range(4):
            path = f"{step}.tsv"
            lines = []
            for _ in range(rng.randint(1,4)):
                lines += [f"{m:x}\t{a:x}\t{b:x}\n" for m,(a,b) in menu(n,rng).items()]
            rng.shuffle(lines)
            (d/path).write_text("parent\tleft\tright\n"+"".join(lines))
            paths.append(path)
            if step == 2:
                paths.append(path)
            (d/"menus").write_text("\n".join(paths)+"\n")
            common = ["--source","tree.pb","--menus","menus"]
            def invoke(folder, flags, verify=False):
                cmd = "verify-symbolic" if verify else "symbolic-topologies"
                report = json.loads(subprocess.check_output([binary,cmd,*common,*flags,
                                       "--result" if verify else "--out",folder],cwd=d))
                assert report["complete"]
                return json.loads((d/folder/"RESULT.json").read_bytes())
            args = ["--compact","--update-menu"]
            update, fresh = f"update-{step}", f"cold-{step}"
            u = invoke(update,args)
            c = invoke(fresh,["--compact"])
            r = invoke(f"raw-{step}",[])
            for k in ("score","named_count"):
                assert u[k]==c[k]==r[k]
            for f in ("restricted.tsv","restricted.pb"):
                assert (d/update/f).read_bytes()==(d/fresh/f).read_bytes()
            if last:
                totals["strict"] += u["score"] < last["score"]
                totals["neutral_growth"] += (u["score"]==last["score"] and
                                            int(u["named_count"])>int(last["named_count"]))
            last = u
            totals["prefixes"] += 1
        invoke(update,args,True)
        with (d/update/"menu-updates.tsv").open() as stream:
            for row in csv.DictReader(stream,delimiter="\t"):
                for key in ("exterior_only","stable","reused"):
                    totals[key]+=int(row[key])
                if int(row["added"])==0:
                    assert int(row["joins"])==0 and int(row["repriced"])==0
    assert totals["strict"] and totals["neutral_growth"] and totals["exterior_only"]
    print(json.dumps(totals,sort_keys=True))


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(*map(lambda v: Path(v).resolve(),sys.argv[1:]))
