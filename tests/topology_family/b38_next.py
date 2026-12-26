"""Quote the next unpriced panel from the complete five-choice prefix."""
from pathlib import Path
import subprocess as sp
import sys
from optimal import check
from b36_next import prepare,records,report
from b37_distance import orient
from b37_menu import shortlist
from b38_distance import PICKS,ANCHORS
from b38_extra import EXTRA


def run(out,dest,grammar=None):
    picks=(*PICKS,EXTRA)
    file=out/f'batch/{EXTRA}-all.tsv'
    base=out/'plus/prefix.tsv'
    if grammar is not None:
        if not file.exists():file.hardlink_to(base)
        sp.run(['cmp',base,file],check=True)
        prepare(out,grammar,picks,ANCHORS)
    else:
        sp.run(['cmp',base,file],check=True)
    raw=records(out/'V-interactions.tsv')
    left,right=[len({q[k]for q in raw})for k in ('left','right')]
    check(0<min(left,right)<=16,'no small side')
    price=orient if left<right else report
    if grammar is not None:price(out,False,picks,ANCHORS)
    price(out,True,picks,ANCHORS)
    dest.mkdir(exist_ok=True,parents=True)
    shortlist(out,dest)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
