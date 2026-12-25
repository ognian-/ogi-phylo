"""Expose packed campaign inputs in a private results root.

Every unchanged study is read through its old path. Older temporal views can
be unpacked alone. Only the immediate predecessor needs the large charts.
"""
from pathlib import Path
import subprocess as sp
import sys
from optimal import check

HERE=Path(__file__).parent.resolve()
PUB=HERE.parents[1]/'publication'
A36='larch3-A36-B36.csBR6g6O'
A35='larch3-A35-B35.uaa3dHT0'


def verify(data,name,number,parts=None):
    rows=(PUB/f'A{number}-B{number}/receipts.sha256').read_text().splitlines()
    if parts:
        rows=[z for z in rows if z.split()[1].split('/')[0] in parts]
    check(rows,'no matching source locks')
    sp.run(['sha256sum','-c','--quiet','-'],cwd=data/name,input='\n'.join(rows)+'\n',text=True,check=True)


def view(data,dest,predecessors,external=(),parts=None):
    dest.mkdir(parents=True)
    for entry in data.iterdir():
        if entry.name not in predecessors:
            (dest/entry.name).symlink_to(entry)
    for j,study in enumerate(predecessors):
        old=data/study
        n=36+j
        verify(data,study,n)
        new=dest/study
        new.mkdir()
        needs=parts or (('enrichment','distance','temporal','replies') if j+1==len(predecessors)
                        else ('temporal',))
        for sub in old.iterdir():
            if sub.name not in needs:
                (new/sub.name).symlink_to(sub)
        if external:
            for part in needs:
                (new/part).symlink_to(external[j]/part)
        else:
            sp.run(['bash',HERE/'c36_store.sh','extract',str(n),old/'packs',new,*needs],check=True)


if __name__=='__main__':
    data,dest=map(Path,sys.argv[1:3])
    view(data.resolve(),dest.resolve(),(A36,),[Path(x).resolve() for x in sys.argv[3:]])
