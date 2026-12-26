"""Restore both donor generations and the entire local protection history."""
from pathlib import Path
import subprocess as sp
import sys
from c37_sources import A35,A36,PUB,HERE,view
from optimal import check

A37='larch3-A37-B37.6OgQcjBT'


def restore(data,dest,scratch=()):
    check(not scratch or len(scratch)==2,'supply both working generations')
    view(data.resolve(),dest.resolve(),(A36,A37),scratch)
    # A36 stores public distance summaries at the same relative path.
    # Replace the private pointer before restoring the complete history.
    link=dest/A36/'distance'
    check(link.is_symlink() and link.resolve()==(data/A36/'distance').resolve(),'wrong summary pointer')
    link.unlink()
    if scratch:
        (dest/A36/'distance').symlink_to(scratch[0]/'distance')
    else:
        sp.run(['bash',HERE/'c36_store.sh','extract','36',data/A36/'packs',dest/A36,'distance'],check=True)


if __name__=='__main__':
    data,dest,*sources=[Path(x).resolve()for x in sys.argv[1:]]
    restore(data,dest,sources)
