"""Two-sided V proposals on the B37 chart, compared with a fourth major alternative."""
from pathlib import Path
import sys
from c38_sources import A37,A36,PUB
from b37_distance import measure,inputs,card
from functools import partial
from unittest.mock import patch
from b37_coverage import work
from b38_verify_delta import delta
from b36_overlap import history
from c36_tables import rows
from optimal import check

PICKS=(18462,29119,31630,31997)
ANCHORS=(2000,12093,44353)
PREVIOUS=(1949,11485,43716)
ORIGIN=37041


def run(root,data,phase,*args):
    if phase in ('proofs','audit','union','two'):
        panels=[*history(data),('A36',data/A36/'distance/duo/41272-all.tsv'),
                ('D36',data/A36/'distance/batch/41272-all.tsv')]
        dest=Path(args[0])
        with patch('b37_coverage.incremental',partial(delta,dest=dest)):
            work(root,data,dest,phase,38,A37,ORIGIN,PICKS,ANCHORS,PREVIOUS,panels)
    else:
        if phase=='prepare':
            choice,=[r for r in rows(PUB/'A37-B37/d10-distance-shortlist.tsv')
                     if int(r['minor']) and int(r['slots'])==4 and int(r['best_in_class'])]
            check(PICKS==(int(choice['minor']),*map(int,choice['major'].split(','))),'wrong prior menu')
        measure(38,A37,ORIGIN,PICKS,ANCHORS,root,data,phase,*args)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:3]),*sys.argv[3:])
