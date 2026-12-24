"""Install T27's fresh cohort in the unchanged T26 opening and continuation."""
from argparse import ArgumentParser
from pathlib import Path
import os

from a15_founder import check
from a15_founder_native import digest
import t26_acquire as acquire
import t26_live as live
import t26_continue as advance

START=49101
HERE=Path(__file__).resolve().parent


def select():
    acquire.START=live.START=START


if __name__=="__mp_main__":
    select()


def protocol():
    return "".join(digest(HERE/k)+"  "+k+"\n"for k in
                   ("t27_protocol.txt","t27_acquire.py","t26_continue.py","t26_branches.py"))


def run(root,folder,phase,locks,workers):
    select()
    os.environ["TMPDIR"]=str(folder)
    path=folder/"t27-protocol.sha256"
    if phase=="open":
        folder.mkdir(parents=True)
        path.write_text(protocol())
        acquire.acquire(root,folder,workers)
        live.run(root,folder,workers)
        return
    check(path.read_text()==protocol(),"T27 protocol drift")
    check(not any(folder.glob("main-*")),"continuation already run")
    if phase=="continue":
        check(len(locks)==2 and len(set(locks))==2,"two forecast locks required")
        for lock in locks:
            check(lock.is_file()and lock.stat().st_size>0,"empty lock")
            for line in lock.read_text().splitlines():
                sha,name=line.split("  ",1)
                check(digest(lock.parent/name)==sha,"broken forecast lock")
    else:
        check(phase=="replay"and not locks,"unexpected locks")
    advance.schedule(root,folder,workers,locks)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("phase",choices=("open","continue","replay"))
    cli.add_argument("root",type=Path)
    cli.add_argument("folder",type=Path)
    cli.add_argument("locks",type=Path,nargs="*")
    cli.add_argument("--workers",type=int,default=1)
    a=cli.parse_args()
    run(a.root.resolve(),a.folder.resolve(),a.phase,[x.resolve()for x in a.locks],a.workers)
