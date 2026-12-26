"""Independent streams and historical conflicts, using the T35 receipt format."""
from pathlib import Path
import sys
from t37_stream import collect
from c38_sources import A36,A37

HISTORY=(A36+'/temporal',A37+'/temporal')

if __name__=='__main__':
    mode,out,root=sys.argv[1:]
    collect(38,80101,HISTORY,Path(root).resolve(),Path(out).resolve(),mode)
