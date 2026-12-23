"""One-index regeneration and integer replay of A26 d10."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check
from a26_cover_check import controls
from a26_modes_base import acquire,current
from a26_lift import generate
from a26_modes import run_trial,seal
from a26_lift_chain import run_chain
from a26_cover_min import minimize
from a26_cover_finish import refine
from a26_lift_reserve import reserve
from a26_modes_report import report


def run(root,data,fit,regenerate):
    controls()
    s = current(root,data)
    acquire(root,s,fit)
    if fit or regenerate:
        generate(root,data,s)
        (root/"seal.sha256").write_text(seal(root))
    published = Path(__file__).resolve().parents[2]/"publication"/"A26-B26"/"d10-modes-seal.sha256"
    check(published.read_text()==(root/"seal.sha256").read_text()==seal(root),"different pre-price study")
    run_trial(root,data,s,fit)
    followup(root,data,s,fit)


def followup(root,data,s,fit):
    run_chain(root,s,fit)
    minimize(root,s,fit)
    refine(root,s,fit)
    reserve(root,s,fit)
    report(root,data,s)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    p.add_argument("--regenerate",action="store_true")
    a = p.parse_args()
    run(a.run,a.data,a.fit,a.regenerate)
