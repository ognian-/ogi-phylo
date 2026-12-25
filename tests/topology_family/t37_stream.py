"""Fresh prefixes and physical receipt collection, preserving old cohort identifiers."""
from pathlib import Path
import sys
from c37_sources import A36
from t36_stream import run
from t36_audit import audit

HISTORY=(A36+'/temporal',)


def collect(number,start,earlier,root,out,mode):
    if mode in ('founders','local','extension','verify'):
        run(number,start,earlier,root,out,mode)
    elif mode in ('report','native','native-founders','native-live'):
        audit(number,start,earlier,root,out,mode)
    else:
        raise ValueError(mode)


if __name__=='__main__':
    mode,out,root=sys.argv[1:]
    collect(37,70101,HISTORY,Path(root).resolve(),Path(out).resolve(),mode)
