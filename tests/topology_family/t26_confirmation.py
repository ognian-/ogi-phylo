"""Fresh d10 source-grant confirmation, two physical steps after a forecast freeze.

Use the original T26.1 opening with seeds 48101..48140. Both canonical paths
advance exactly twice, with no new purchases and with repeated self-loops
retained. Nothing else from the primary study is rerun. For a reader, set
t26_live.START = 48101 before loading the archived groups.

python3 -B t26_confirmation.py open RESULTS_ROOT NEW_WORK_DIR
python3 -B t26_confirmation.py continue RESULTS_ROOT WORK_DIR FORECAST_SHA256_FILE
python3 -B t26_confirmation.py check RESULTS_ROOT WORK_DIR FORECAST_SHA256_FILE
"""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import os

from a15_founder import Experiment,check,proper,table
from a15_founder_native import digest
from t20_live import argmax
from t25_install import DONORS
import t26_acquire as acquire
from t26_continue import donor,from_frame
import t26_live as live
from t26_response_predict import lock as validate_forecast

START=48101
PINS="t26-confirmation.sha256"
HERE=Path(__file__).resolve().parent


def select():
    # Also called from spawned workers. Leave the primary study's module
    # defaults intact for all imports outside this stand-alone command.
    acquire.START=live.START=START


if __name__=="__mp_main__":
    select()


def pair(args):
    select()
    root,folder,g=args
    out=folder/f"main-{g}"
    out.mkdir()
    e=Experiment(root)
    tool=root/acquire.BINARY
    states={m:from_frame(live.timeline(e,folder,g,m,False)[0])for m in live.MODES}
    memo,donors,events,runs,samples={},[],[],[],defaultdict(set)
    for i in (2,3):
        proposals={}
        for m,s in states.items():
            proposals[m]=donor(e,tool,s,s.tree,out,memo,donors)
            _,fresh,released=proposals[m]
            events.append(live.event(m,i,fresh,released,live.EMPTY))
        charts=argmax(tool,out,f"chart-{i}",e,{m:s.free|s.held for m,s in states.items()})
        for m,s in states.items():
            old=s.tree
            u,fresh,_=proposals[m]
            s.tree,p,n,_,fee,_=charts[m]
            s.chart+=fee
            check(p<=min(e.score(old),e.score(u)),"lost witness")
            stall=not fresh and old.key==s.tree.key
            runs.append(live.record(g,m,i,s,old.key.hex(),u.key.hex(),p,n,e.score(u),stall=stall))
            for t in (s.tree,u):
                samples[e.score(t)].add(proper(t))
    e.verify(samples)
    for name,header,rows in (("runs",live.RUNS,runs),("events",live.EVENTS,events),("donors",DONORS,donors)):
        table(out/(name+".tsv"),header,rows)
    print("confirmation",g,len(donors),len(runs),flush=True)


def manifest(root,files):
    return "".join(digest(root/p)+"  "+str(p)+"\n"for p in files)


def run(phase,root,folder,lock,workers):
    select()
    check(1<=workers<=2 and digest(root/acquire.BINARY)==acquire.TOOL,"workers or tool")
    os.environ["TMPDIR"]=str(folder)
    if phase=="open":
        check(lock is None,"lock supplied too early")
        folder.mkdir(parents=True)
        acquire.acquire(root,folder,workers)
        live.run(root,folder,workers)
        return
    check((folder/"opening.sha256").read_text()==live.seal(folder),"changed opening")
    check(lock is not None and lock.name=="forecast.sha256" and lock.stat().st_size>0,
          "forecast lock required")
    validate_forecast(lock.parent,folder)
    check((lock.parent/"input.sha256").read_text()==manifest(folder,("opening.sha256",)),
          "wrong forecast opening")
    frozen=lock.read_bytes()
    driver=manifest(HERE,("t26_confirmation.py","t26_continue.py"))
    if phase=="continue":
        check(not any(folder.glob("main-*")),"continuation already present")
        with (folder/"forecast.sha256").open("xb")as f:
            f.write(frozen)
        with (folder/"driver.sha256").open("x")as f:
            f.write(driver)
        with ProcessPoolExecutor(max_workers=workers)as pool:
            list(pool.map(pair,((root,folder,g)for g in range(acquire.GROUPS))))
    validate_forecast(lock.parent,folder)
    check(driver==(folder/"driver.sha256").read_text(),"driver drift")
    check(frozen==lock.read_bytes()==(folder/"forecast.sha256").read_bytes(),"forecast drift")
    check((folder/"opening.sha256").read_text()==live.seal(folder),"opening drift")
    e=Experiment(root)
    for g in range(acquire.GROUPS):
        for m in live.MODES:
            frames=live.timeline(e,folder,g,m)
            check([r["wave"]for r in frames]==[1,2,3]and not any(r["bought"]for r in frames[1:]),
                  "wrong continuation")
    files=sorted(p.relative_to(folder)for phase_name in ("prefix","open","main")
                 for g in range(acquire.GROUPS) for p in (folder/f"{phase_name}-{g}").rglob("*")
                 if p.is_file()and p.suffix in (".pb",".tsv",".in",".sha256"))
    archive=manifest(folder,files)
    if phase=="continue":
        with (folder/"archive.sha256").open("x")as f:
            f.write(archive)
    check((folder/"archive.sha256").read_text()==archive,"archive drift")
    pins=manifest(folder,("opening.sha256","forecast.sha256","driver.sha256","archive.sha256"))
    if phase=="continue":
        with (folder/PINS).open("x")as f:
            f.write(pins)
    check((folder/PINS).read_text()==pins,"confirmation drift")
    print(pins,end="")


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("phase",choices=("open","continue","check"))
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("lock",type=Path,nargs="?")
    cli.add_argument("--workers",type=int,default=2)
    a=cli.parse_args()
    run(a.phase,a.root.resolve(),a.folder.resolve(),a.lock,a.workers)
