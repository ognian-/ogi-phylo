"""Fresh B38 offers and exact grant comparisons against the paid B37 chart."""
from pathlib import Path
import sys
from c38_sources import A37
from b37_enrich import acquire

BONUSES=(144,288,576,1152)


if __name__=='__main__':
    mode=sys.argv[1]
    folder,data,*rest=map(Path,sys.argv[2:])
    acquire(38,mode,folder,data,A37,BONUSES,*rest)
