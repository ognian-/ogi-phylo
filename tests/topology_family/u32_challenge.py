"""Second, prospective comparison of direction and centroid charts."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from random import Random

from campaign import table
from optimal import check
from u29_region import encode
from u30_run import rows
from u31_windows import Local, shuffle
from u32_center import run
from u32_inputs import HEAD as INPUT, synthetic
from u32_walk import HEAD, KEY, STAGE, TIMER, TRIAL, attempt

LOCK = "d09b269b10d07c3556e22763bdae032e74d023a0857c692a7eede062edb00ba0"


def inputs():
    for n in (10,11):
        for width,k in ((8,2),(12,3),(16,4),(20,4)):
            for j in range(3):
                name = f"hold-{n}-{width}-{j}"
                rng = Random("U32/"+name)
                a,*tips = ["".join(rng.choice("ACGT"[:k]) for _ in range(width)) for _ in range(n+1)]
                yield synthetic(name,"challenge",a,tips,encode(shuffle(n,"U32/"+name+"/start")))


def acquire(folder):
    pins = (folder/"protocol.sha256").read_bytes()
    check(sha256(pins).hexdigest()==LOCK,"changed challenge")
    for line in pins.decode().splitlines():
        digest,name = line.split()
        check(sha256(Path(__file__).with_name(name).read_bytes()).hexdigest()==digest,"changed engine")
    table(folder/"inputs.tsv",INPUT,inputs())
    report,ledger,timers,scans,graph = [],[],[],[],[]
    for raw in rows(folder/"inputs.tsv"):
        r = Local(raw)
        entry,states,clocks,moves,dag = attempt(r,"PR")
        report.append(entry)
        ledger.extend(states)
        timers.extend(clocks)
        scans.extend(moves)
        graph.extend(dag)
        print(r.name,entry[-4],entry[-6],flush=True)
    for name,fields,data in (("runs",HEAD,report),("ledger",STAGE,ledger),("clocks",TIMER,timers),
                             ("scans",TRIAL,scans),("dag",KEY+" node mask count edges",graph)):
        table(folder/(name+".tsv"),fields,data)
    run(folder,216,"center")


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    acquire(p.parse_args().folder)
