"""Independent second query family for the four-unit residuals."""
from pathlib import Path
from unittest.mock import patch
import sys
import a36_d6 as base

WIDER={46:('2222222222122',4),50:('2222222222112',4),
       90:('2122222222212',4),139:('2222222222121',4)}


def run(data,build,dest,keys,reverse):
    with patch.dict(base.QUERIES,WIDER):
        base.solve(data,build,dest/'wider',keys or WIDER,reverse)


if __name__=='__main__':
    data,build,dest=map(Path,sys.argv[1:4])
    run(data,build,dest,list(map(int,sys.argv[5:])),bool(int(sys.argv[4])))
