"""A35 d10 acquisition, integer proof replay, signed population and physical probe."""
from argparse import ArgumentParser
from pathlib import Path

from a35_seed import build
from a35_signed import run as price
from a35_profiles import run as profiles
from a35_integer import run as integer
from a35_credit import run as credit
from a35_report import run as report
from a35_steer import run as steer
from a35_leaf import run as tips, strata
from a35_center import run as centers, subsets


def run(root,data,mode):
    if mode!='ledger':
        states = build(root,data,mode)
        p,_,roots,_,post,_ = price(root,data,states,mode)
        early,_ = profiles(root,states,roots,post,p,mode,'start',data)
        before = {n:s.model[1].copy() for n,s in states.items()}
        cap = integer(root,data,states,early[-1],mode)
        credit(root,states,before,mode)
        profiles(root,states,roots,cap,p,mode,'finish',data)
    report(root,data,mode in ('ledger','check'))
    steer(root,data,mode)
    tips(root,data,mode)
    strata(root,data,mode)
    centers(root,data,mode)
    subsets(root,data,mode)


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','measure','check','ledger'))
    a = cli.parse_args()
    run(a.out,a.data,a.mode)
