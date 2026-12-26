"""Private starts and pre-permission donors through T37."""
from pathlib import Path
import sys
from c38_sources import A37
from u37_frame import PREVIOUS as HISTORY,Frame,GROUPS

PREVIOUS=(*HISTORY,A37)


if __name__=='__main__':
    Frame(Path(sys.argv[1]),PREVIOUS).prepare(Path(sys.argv[2]))
