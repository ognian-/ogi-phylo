"""Verify every distinct fresh ninth-row lower bound without the price catalogue."""
from argparse import ArgumentParser
from math import comb
from pathlib import Path
from campaign import table
from optimal import check
from u30_run import rows
from u31_windows import Local
from u34_nine import literal
from u35_inputs import GROUPS
from u35_walk import solve, depth


def run(root,out):
    results=[]
    for group in GROUPS:
        for raw in rows(root/group/"inputs.tsv"):
            r=Local(raw)
            if depth(r,"select")!=9:
                continue
            info,bill,lines,prices=solve(root,r,9,r.score,0)
            answers=[tuple(map(int,z.split())) for z in prices]
            masks={z[0] for z in answers}
            check(not bill and not lines and len(masks)==info["sets"]==comb(r.size+1,9) and
                  all(m.bit_count()==9 and 0<m<=(r.all<<1)+1 for m in masks),"distinct masks")
            literal(root/"centroid",r,answers)
            results.extend((group,r.name,*z) for z in answers)
            print(r.name,len(answers),flush=True)
    table(out/"u35-ninth.tsv","group region mask excess",results)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    a=p.parse_args()
    run(a.root,a.dest)
