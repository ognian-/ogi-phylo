"""Reconstruct the prominent d6 menus and acquire scalar controls."""
from argparse import ArgumentParser
from pathlib import Path
from a21_marked import ROOT
from a23_marked_input import serialize, controls

TARGET=(23,26,65,67,172,179,180)
EXTEND=(108,109,112,113)

if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    p.add_argument('--engine',type=Path)
    p.add_argument('--extend',action='store_true')
    a = p.parse_args()
    serialize(a.data,a.out/'source',EXTEND if a.extend else TARGET)
    controls(a.out/'source',a.out/'control',a.data,a.engine)
