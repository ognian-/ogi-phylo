"""Replay all deterministic columns, including keys within timing reports."""
from pathlib import Path
import math
import sys
from optimal import check


def timing(saved,replayed):
    left,right=[f.read_text().splitlines()for f in (saved,replayed)]
    check(left and right and left[0]==right[0],'different clock fields')
    names=left[0].split('\t')
    variable=[any(q in k for q in ('cpu','wall','rss'))for k in names]
    check(any(variable) and not all(variable),'unrecognized clock')
    for x,y in zip(left[1:],right[1:],strict=True):
        for v,a,b in zip(variable,x.split('\t'),y.split('\t'),strict=True):
            if v:
                check(all(math.isfinite(float(z)) and float(z)>=0 for z in (a,b)),'clock domain')
            else:
                check(a==b,'changed replay identity or work '+str(saved))


def compare(raw,replay,parts):
    def entries(root):
        return {f.relative_to(root) for p in parts for f in (root/p).rglob('*') if f.is_file()}
    files=entries(raw)
    check(files and files==entries(replay),'different replay file set')
    clocks=0
    for f in sorted(files):
        if f.parts[0]=='unified' and (f.name in ('catalogue.tsv','stamps.tsv') or f.name.endswith('time.tsv')):
            timing(raw/f,replay/f)
            clocks+=1
        else:
            check((raw/f).read_bytes()==(replay/f).read_bytes(),'changed replay '+str(f))
    print(len(files),'matching files including',clocks,'sets of timing keys')


if __name__=='__main__':
    compare(Path(sys.argv[1]),Path(sys.argv[2]),sys.argv[3:])
