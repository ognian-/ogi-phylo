"""T35 d10 starts, pair controls and revised founder collision audit."""
from contextlib import contextmanager
from pathlib import Path
from unittest.mock import patch

from a15_founder import check
from a15_founder_native import digest
from t26_acquire import BINARY,TOOL
from t28_founders import HERE,manifest
from t35_rule import START
import t31_founders as f
import t34_founders as prior

PUBLIC = HERE.parents[1]/'publication/A35-B35'
T34 = 'larch3-A34-B34.5CDG4dw9/temporal'
SEEDS = range(START,START+40)
RULE = ['t35_protocol.txt','t35_rule.py','t35_founders.py',*prior.RULE,'t34_grants.py']
SCRIPTS = tuple(dict.fromkeys((*f.SCRIPTS,*RULE)))


def history():
    yield from prior.history()
    folder = T34+'/founders/temporal'
    yield folder,[f'{folder}/prefix-{g}/native.tsv' for g in range(10)]


def policy(folder):
    return manifest(HERE,RULE)


def token(g,lane):
    return f'T35/{g}/{lane}/fixed'


@contextmanager
def cohort():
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
