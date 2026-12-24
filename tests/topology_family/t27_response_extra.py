"""One-worker collection of ten separate d10 histories with two physical waves."""
import os
from pathlib import Path
import sys

from a15_founder import check
from a15_founder_native import digest
from t25_response_acquire import writepins,checkpins
from t27_response_frame import HERE,OLD,PRIMARY,EXTRA
import t26_confirmation as pair
import t26_live as live
import t26_acquire as acquire

CODE=('t27_response_extra.py','t26_acquire.py','t26_live.py','t26_confirmation.py','t26_continue.py')


def locked(root,archive,dest,opening):
    checkpins(dest,dest/'forecast.sha256')
    checkpins(HERE,dest/'code.sha256')
    checkpins(HERE,archive/'frame.sha256')
    checkpins(archive,dest/'model.sha256')
    checkpins(root/OLD,archive/'training.sha256')
    checkpins(opening,dest/'input.sha256')
    check((opening/'opening.sha256').read_text()==live.seal(opening),'opening seal drift')


def extra(root,archive):
    from t27_response_fit import freeze
    check(digest(root/acquire.BINARY)==acquire.TOOL,'native binary drift')
    locked(root,archive,archive,archive.parent/'temporal')
    pair.START=EXTRA
    pair.select()
    folder=archive/'extra'
    folder.mkdir()
    raw=folder/'temporal'
    raw.mkdir()
    os.environ['TMPDIR']=str(raw)
    (folder/'acquire.sha256').write_text(writepins(HERE,CODE))
    for g in range(10):
        acquire.group((root,raw,g))
        live.opening((root,raw,g))
    (raw/'opening.sha256').write_text(live.seal(raw))
    freeze(root,raw,archive,folder,EXTRA)
    locked(root,archive,folder,raw)
    (raw/'prospective.sha256').write_text(writepins(folder,['forecast.sha256','acquire.sha256']))
    for g in range(10):
        pair.pair((root,raw,g))
    checkpins(folder,raw/'prospective.sha256')
    checkpins(HERE,folder/'acquire.sha256')
    locked(root,archive,folder,raw)


if __name__=='__main__':
    extra(*(Path(x).resolve() for x in sys.argv[1:3]))
