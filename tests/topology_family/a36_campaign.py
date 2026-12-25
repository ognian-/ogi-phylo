"""Reprice signed leaves, integer covers, and their intersections in order."""
from argparse import ArgumentParser
from pathlib import Path
from unittest.mock import patch
from a19_repack import check
from a28_reprice import Results
from a35_profiles import run as profile
from a36_proof import build,price
from a36_slack import run as slack
from a36_words import Study
import a36_integer


def search(root,data,states,panel,roots,post,mode,study=Study,work=383,waves=7):
    early,_=profile(root,states,roots,post,panel,mode,'start',data)
    with patch.multiple(a36_integer,Study=study,BUDGET=work,WAVES=waves):
        updated=a36_integer.run(root,data,states,early[-1],mode)
    late,_=profile(root,states,roots,updated,panel,mode,'finish',data)
    return early,updated,late


def sweep(root,data,mode):
    states=build(root,data,'fit'if mode=='fit'else'check')
    panel,_,roots,first,signed,_=price(root,data,states,'fit'if mode=='fit'else'check')
    post=slack(root,data,states,panel,roots,signed,'fit'if mode in ('fit','bands')else'check')
    check(all(0<=post[n]<=signed[n]<=first[n]<=panel.limits[n]for n in panel.ranks),
          'weaker signed ceiling')
    early,updated,late=search(root,data,states,panel,roots,post,'check'if mode=='check'else'fit')
    summary=Results(root/'d10-targets.tsv','rank box piece path groups surviving pending point prior seed '
                    'roots signed bands shallow start integer finish inner',mode=='check')
    for n in panel.ranks:
        cap=panel.limits[n]
        surviving=[t for a,t in roots.items()if a[0]==n]
        values=[cap,cap if surviving else 0,first[n],signed[n],post[n],early[0][n],early[-1][n],
                updated[n],late[1][n],late[-1][n]]
        check(all(l>=r>=0 for l,r in zip(values,values[1:])),'increased final bound')
        summary.add((n,*panel.keys[n],len(surviving),sum(t.upper()>0 for t in surviving),
                     len(states[n].pending),int(states[n].cover.terminal is not None),*values))
    summary.finish()


if __name__=='__main__':
    args=ArgumentParser()
    args.add_argument('dest',type=Path)
    args.add_argument('data',type=Path)
    args.add_argument('mode',choices=('fit','check','carry','bands'))
    a=args.parse_args()
    sweep(a.dest,a.data,a.mode)
