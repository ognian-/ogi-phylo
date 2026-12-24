"""One-index prospective schedule regeneration, integer proof replay and exact address merge."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import check
from a27_cover_check import controls
from a27_modes_base import acquire,current
from a27_lift import generate
from a27_modes import run_trial,seal
from a27_lift_chain import run_chain
from a27_lift_reserve import seed
from a27_lift_reprice import small
from a27_lift_deep import deep
from a27_modes_report import report


def run(root,data,fit,regenerate):
    controls()
    s = current(root,data)
    acquire(root,s,fit)
    if fit or regenerate:
        generate(root,data,s)
        (root/"seal.sha256").write_text(seal(root))
    published = Path(__file__).resolve().parents[2]/"publication"/"A27-B27"/"d10-modes-seal.sha256"
    check(published.read_text()==(root/"seal.sha256").read_text()==seal(root),"different pre-price study")
    run_trial(root,data,s,fit)
    run_chain(root,s,fit)
    seed(root,s,fit)
    small(root,s,fit)
    deep(root,s,fit)
    report(root,s)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("--fit",action="store_true")
    p.add_argument("--regenerate",action="store_true")
    a = p.parse_args()
    run(a.run,a.data,a.fit,a.regenerate)
