"""One-process acquisition and exact verification for the A32 d10 population."""
from argparse import ArgumentParser
from pathlib import Path

from a28_reprice import key
from a32_audit import all_visits
from a32_boxes import solve
from a32_frontier import RANKS, run as certificates
from a32_join import incoming
from a32_meter import replay
from a32_live import endpoint
from a32_queue import run as selection
from a32_report import run as report
from a32_transfer import strengthen


def branch_models(root,data,check_only):
    models = {}
    for name in RANKS:
        models.update(replay(root,data,check_only,name))
    return models


def price_boxes(root,data,models,study,mode):
    first,carry = all_visits(root,data)
    strengthen(root,data,models,{**first,**carry},mode=="check")
    limits,_ = incoming(data)
    caps = {int(r['rank']):int(r['effective']) for r in limits}
    keys = {int(r['rank']):key(r) for r in limits}
    states = {**first,**carry}
    boxes = solve(root,data,models,states,study,caps,keys,mode)
    return endpoint(root,data,states,study,boxes,mode)


def run(root,data,mode):
    if mode=='ledger':
        report(root,data,True)
        return
    if mode!='adopt':
        for name in RANKS:
            certificates(root,data,mode=='fit',name)
    models = branch_models(root,data,mode=='check')
    study = selection(root,data,'ledger' if mode=='adopt' else mode)
    price_boxes(root,data,models,study,'fit' if mode=='adopt' else mode)
    report(root,data,mode=='check')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','measure','check','adopt','ledger'))
    a = cli.parse_args()
    run(a.out,a.data,a.mode)
