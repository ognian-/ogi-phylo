"""Supplementary within-menu clade contrast. Test path sees frozen draws only."""
from argparse import ArgumentParser
from collections import Counter
import csv
from hashlib import sha256
from pathlib import Path
from time import sleep

TRAIN=range(3)
HELD=range(5,10)
ARMS=("transfer","stable","rotated")
HERE=Path(__file__).parent


def read(path):
    with path.open()as f:
        return list(csv.DictReader(f,delimiter="\t"))


def tags(r):
    return set(r["clades"].split(","))


def weights(out):
    learned=[]
    for g in TRAIN:
        case=out/f"fresh-{g}"
        panel=read(case/"draw-stop.tsv")
        scores={r["source"]:int(r["physical"])for r in read(case/"forks.tsv")if
                r["stage"]=="stop"and r["arm"].startswith("draw")and r["offset"]=="1"}
        good=[scores[r["key"]]<int(r["price"])for r in panel]
        pos=sum(good)
        if pos in (0,len(good)):
            continue
        row=[]
        for shift in (0,1):
            values=Counter()
            for r,hit in zip(panel,good[shift:]+good[:shift],strict=True):
                value=60//pos if hit else -(60//(len(good)-pos))
                for k in tags(r):
                    values[k]+=value
            row.append(values)
        learned.append(row)
    keys=sorted({k for a,b in learned for k in a})
    result={}
    for k in keys:
        v=[a[k]for a,b in learned]
        stable=int(min(v)>0)-int(max(v)<0)
        z=sum(v),stable,sum(b[k]for a,b in learned)
        if any(z):
            result[k]=z
    return result


def emit(path,text):
    if path.exists()and path.read_text()!=text:
        raise RuntimeError("changed transfer forecast")
    path.write_text(text)


def run(out,watch):
    data=weights(out)
    bank="clade\t"+"\t".join(ARMS)+"\n"
    for k,v in data.items():
        bank+=k+"\t"+"\t".join(map(str,v))+"\n"
    emit(out/"transfer-weights.tsv",bank)
    stamp="".join(sha256(p.read_bytes()).hexdigest()+"  "+p.name+"\n"for p in
                  (HERE/"t24_transfer.txt",HERE/"t24_transfer.py"))
    if watch and any((out/f"fresh-{i}"/"draw-stop.tsv").exists()for i in HELD):
        raise RuntimeError("held stop menu already present")
    emit(out/"transfer-spec.sha256",stamp.splitlines(keepends=True)[0])
    emit(out/"transfer-script.sha256",stamp)
    digest=sha256(bank.encode()).hexdigest()+"  transfer-weights.tsv\n"
    emit(out/"transfer-lock.sha256",digest)
    print("sealed",len(data),"clades before held terminal menus",flush=True)
    pending=set(HELD)
    while pending:
        for i in sorted(pending):
            folder=out/f"fresh-{i}"
            lock=folder/"locks.sha256"
            if watch and (not lock.exists()or "fork-stop.tsv"not in lock.read_text()):
                continue
            panel=read(folder/"draw-stop.tsv")
            lines=["case\tdraw\tkey\t"+"\t".join(ARMS)+"\n"]
            for j,r in enumerate(panel):
                v=[sum(data[k][l]for k in tags(r)if k in data)for l in range(3)]
                lines.append(f"fresh-{i}\t{j}\t"+r["key"]+"\t"+"\t".join(map(str,v))+"\n")
            emit(out/f"transfer-{i}.tsv","".join(lines))
            pending.remove(i)
            print("scored",i,"prior to published fork labels",not(folder/"forks.tsv").exists(),flush=True)
        if pending:
            sleep(1)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("--watch",action="store_true")
    args=cli.parse_args()
    run(args.out,args.watch)
