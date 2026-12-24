"""Acquire T33 with the archived T31 founder engine, confined to this output."""
from contextlib import contextmanager
from pathlib import Path
from unittest.mock import patch

from a15_founder import check
from a15_founder_native import digest
from t26_acquire import BINARY,TOOL
from t28_founders import HERE,manifest
from t32_plan import T31
from t33_rule import START
import t31_founders as f

PUBLIC = HERE.parents[1]/'publication/A33-B33'
T32 = 'larch3-A32-B32.KvjqtxmH/temporal'
SEEDS = range(START,START+40)
RULE = ['t33_protocol.txt','t33_rule.py','t33_founders.py','t32_fan.py','t30_forecast.py',
        't28_live_open.py','t24_predict.py','t31_live_open.py','t30_live_open.py',
        't19_replan.py','t32_plan.py','t28_live_run.py','t18_policy.py']
SCRIPTS = tuple(dict.fromkeys((*f.SCRIPTS,*RULE)))
older = f.history


def history():
    yield from older()
    yield T31+'/temporal',[f'{T31}/temporal/prefix-{g}/native.tsv' for g in range(10)]


def policy(folder):
    return manifest(HERE,RULE)


def token(g,lane):
    return f'T33/{g}/{lane}/fixed'


@contextmanager
def cohort():
    # Keep T31 receipts and global settings unmodified between stages. The
    # subdirectory intentionally uses the producer's original filenames.
    with patch.multiple(f,START=START,SEEDS=SEEDS,history=history,policy=policy,
                        token=token,SCRIPTS=SCRIPTS):
        yield


def acquire(root,out):
    check(digest(root/BINARY)==TOOL,'changed binary')
    check(not out.exists() or not any(out.iterdir()),'expected empty output')
    with cohort():
        f.run(root/BINARY,out/'founders/temporal',root)


if __name__=='__main__':
    import sys
    acquire(Path(sys.argv[2]).resolve(),Path(sys.argv[1]).resolve())
