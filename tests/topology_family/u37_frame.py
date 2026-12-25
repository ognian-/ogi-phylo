"""Frozen U37 inputs. Each additional campaign contributes one donor archive."""
from pathlib import Path
import sys
from c37_sources import A36
from u36_inputs import Frame,A33,A34,A35,GROUPS

PREVIOUS=(A33,A34,A35,A36)


if __name__=='__main__':
    data,out=map(Path,sys.argv[1:])
    Frame(data,PREVIOUS).prepare(out)
