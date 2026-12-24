"""A33 acquisition, integer proof replay and signed ledger."""
from argparse import ArgumentParser
from pathlib import Path

from a33_audit import all_visits
from a33_boxes import run as boxes
from a33_frontier import run as covers, RANKS
from a33_groups import panel
from a33_meter import replay
from a33_price import run as common
from a33_refine import price as refine
from a33_report import run as report
from a33_screen import screen
from a33_terminal import run as returns


def run(root,data,mode):
    if mode=='ledger':
        report(root,data,True)
        return
    if mode!='adopt':
        for name in RANKS:
            covers(root,data,mode=='fit',name)
    models = {}
    for name in RANKS:
        models.update(replay(root,data,mode=='check',name))
    states = all_visits(root,data)
    p = panel(data)
    before = 'ledger' if mode=='adopt' else mode
    after = 'fit' if mode=='adopt' else mode
    posted,_ = common(root,data,before)
    active,regions,_ = screen(root,data,p,posted,before)
    _,roots,_,_,caps = refine(root,data,after,p,states,active,regions)
    boxes(root,data,models,states,roots,caps,p,after)
    returns(root,data,regions,mode=='check')
    report(root,data,mode=='check')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','measure','check','adopt','ledger'))
    a = cli.parse_args()
    run(a.out,a.data,a.mode)
