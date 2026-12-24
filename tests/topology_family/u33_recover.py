"""Reissue abstentions on a separate allowance without changing primary outcomes."""
from argparse import ArgumentParser
from pathlib import Path

from optimal import check
from u30_run import rows
from u31_windows import Local
from u33_walk import attempt, save_case


def recover(root,group,partial):
    dest = root/"recovery"
    dest.mkdir(exist_ok=True)
    for raw in rows(root/group/"inputs.tsv"):
        r = Local(raw)
        folder = root/group/r.name
        if partial and (not (folder/"runs.tsv").exists() or (dest/r.name).exists()):
            continue
        if not any(z["status"]=="complete" for z in rows(folder/"runs.tsv")):
            result = attempt(r,"BLOCKS",4096)
            check(result[0][-8]=="complete","recovery overflow")
            save_case(dest/r.name,[result])
            print(r.name,result[0][-10],result[1][-1][4],flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("groups",nargs="+")
    p.add_argument("--partial",action="store_true")
    a = p.parse_args()
    for group in a.groups:
        recover(a.folder,group,a.partial)
