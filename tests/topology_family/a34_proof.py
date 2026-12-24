"""A34 d10 acquisition, integer proof replay and signed ledger."""
from argparse import ArgumentParser
from pathlib import Path

from a34_audit import all_visits, stage
from a34_frontier import run as covers, RANKS
from a34_gates import run as gates
from a34_groups import panel
from a34_meter import replay
from a34_price import common
from a34_projection import run as colours, subsets
from a34_refine import price as refine
from a34_report import run as report
from a34_reserve import run as reserve
from a34_screen import screen


def run(root,data,mode):
    if mode=='ledger':
        report(root,data,True)
        return
    models = {}
    for name in RANKS:
        covers(root,data,mode=='fit',name)
        models.update(replay(root,data,mode=='check',name))
    states = all_visits(root,data)
    p = panel(data)
    posted,_ = common(root,data,mode,p,states)
    active,regions,_ = screen(root,data,p,posted,mode)
    colours(root,data,mode)
    subsets(root,data,mode=="check")
    _,roots,_,caps,_,_ = refine(root,data,mode,p,states,active,regions)
    gates(root,data,models,states,roots,caps,p,mode)
    covers(root,data,mode=='fit','reserve')
    replay(root,data,mode=='check','reserve')
    reserve(root,data,stage(root,data,'reserve'),mode)
    report(root,data,mode=='check')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','measure','check','ledger'))
    a = cli.parse_args()
    run(a.out,a.data,a.mode)
