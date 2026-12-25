"""Public C37 tables plus exact attribution to C36 populations."""
from pathlib import Path
import shutil
import sys
from optimal import check
from c36_tables import ledger


def collect(raw,heavy,dest,n=37):
    dest.mkdir(exist_ok=True,parents=True)
    def include(f,alias=None):
        target=dest/(alias or f.name)
        check(f.is_file() and not target.exists(),str(target))
        shutil.copyfile(f,target)
    include(raw/'scores/scores.tsv')
    for part in ('d2','d6','symbolic','distance','proof','leaf','unified','obstructions'):
        for f in sorted((raw/part).glob('*.tsv')):
            if f.name in ('d6-rows.tsv','d2-pair-screen.tsv'):
                continue
            if part=='proof' and (not f.name.startswith('d10-') or f.stat().st_size>600000):
                continue
            if part=='leaf' and not f.name.endswith('-pool.tsv'):
                continue
            if part=='obstructions' and f.name.endswith('-path.tsv'):
                continue
            if part=='unified' and (f.stat().st_size>320000 or f.name=='catalogue.tsv'):
                continue
            name=f.name
            if part=='obstructions' and not name.startswith('u'):
                name=f'u{n}-'+name
            include(f,name)
    include(raw/'unified/catalogue.tsv',f'u{n}-build-time.tsv')
    for name in ('protocol.sha256','registered.txt'):
        include(raw/'unified'/name,f'u{n}-'+name)
    enc=heavy/'enrichment'
    for f in sorted(enc.iterdir()):
        if f.suffix=='.tsv' and f.stat().st_size<290000 or f.name in ('lock.sha256','holdout.sha256'):
            include(f,f'b{n}-enrich-'+f.name)
    for f in sorted((heavy/'distance').glob('V-*.tsv')):
        if f.stat().st_size<250000:
            include(f,'d10-next-'+f.name[2:])
    for f in sorted((raw/'replies').glob('*')):
        if f.is_file():
            include(f,f'b{n}-reply-'+f.name)
    for f in ('trim.tsv','unreached.tsv'):
        include(heavy/'replies'/f,f'b{n}-reply-'+f)
    for f in sorted((heavy/'replies').glob('reply-*.tsv')):
        if f.stat().st_size<270000 and not f.name.endswith('-remote.tsv'):
            include(f,f'b{n}-'+f.name)
    for f in sorted((heavy/'replies').glob('test-*/*.tsv')):
        include(f,f'b{n}-'+f.parent.name+'-'+f.name)
    for f in sorted((heavy/f't{n}').glob('*.tsv')):
        if f.stat().st_size<240000:
            include(f)
    for f in sorted((heavy/'temporal/analysis').glob('t35-*.tsv')):
        if f.stat().st_size<130000:
            include(f,f't{n}-live-'+f.name[4:])
    ledger(dest,n)


if __name__=='__main__':
    if not __debug__:
        sys.exit('assertions required')
    collect(*map(Path,sys.argv[1:4]))
