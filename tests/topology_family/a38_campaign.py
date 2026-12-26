"""Resolve the next d10 disjoint slice at 628 without changing the constructive score."""
from pathlib import Path
import sys
from a37_campaign import sweep
from a38_proof import first,incoming,init,PANEL,BUDGET,SPLITS
from a38_bands import run


if __name__=='__main__':
    root,data=map(Path,sys.argv[1:3])
    sweep(root,data,sys.argv[3],first,run,incoming,init,PANEL,work=BUDGET,splits=SPLITS)
