"""One-worker derivative confirmation opening, independent of all previous labels."""
from pathlib import Path
import os
import sys
from a15_founder import check
from a15_founder_native import digest
from t25_response_acquire import writepins,checkpins
from t27_response_frame import HERE
import t26_confirmation as pair
import t26_live as live
import t26_acquire as acquire

START=51101
CODE=('t27_response_confirm.txt','t27_response_prefix.py','t26_acquire.py','t26_live.py',
      't26_confirmation.py','t26_continue.py','t27_response_influence.py')


def select(root,dest):
    check(digest(root/acquire.BINARY)==acquire.TOOL,'native binary drift')
    pair.START=START
    pair.select()
    os.environ['TMPDIR']=str(dest/'temporal')


def open_prefix(root,dest):
    select(root,dest)
    dest.mkdir()
    raw=dest/'temporal'
    raw.mkdir()
    (dest/'acquire.sha256').write_text(writepins(HERE,CODE))
    for g in range(10):
        acquire.group((root,raw,g))
        live.opening((root,raw,g))
    checkpins(HERE,dest/'acquire.sha256')
    (raw/'opening.sha256').write_text(live.seal(raw))


if __name__=='__main__':
    open_prefix(*(Path(x).resolve() for x in sys.argv[1:3]))
