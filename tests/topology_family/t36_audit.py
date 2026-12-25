"""Replay a sealed cohort. The audit callback takes lane by keyword."""
from functools import partial
from pathlib import Path
import sys
from unittest.mock import patch

from t36_stream import streams, replay_draw, prefix, live


def audit(number,start,earlier,root,out,mode):
    with streams(number,start,earlier), patch.object(
            prefix,'audit_draw',partial(replay_draw,'T'+str(number))):
        live.run(root,out,mode)


if __name__=='__main__':
    mode,out,root = sys.argv[1:]
    audit(36,60101,(),Path(root).resolve(),Path(out).resolve(),mode)
