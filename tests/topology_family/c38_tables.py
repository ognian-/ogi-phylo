"""Public C38 tables including the five-choice physical union."""
from pathlib import Path
import shutil
import sys
from optimal import check
from collections import Counter
from campaign import table
from c36_tables import ledger,rows


def collect(raw,heavy,dest,n=38):
    dest.mkdir(exist_ok=True,parents=True)
    def include(f,alias=None):
        target=dest/(alias or f.name)
        check(f.is_file() and not target.exists(),str(target))
        shutil.copyfile(f,target)
    include(raw/'scores/scores.tsv')
    for f in sorted((raw/'scores').glob('s38-sites-*.tsv')):
        include(f)
    for part in ('d2','d6','symbolic','distance','proof','unified','obstructions'):
        for f in sorted((raw/part).glob('*.tsv')):
            if f.name in ('d6-rows.tsv','d2-pair-screen.tsv'):
                continue
            if part=='proof' and (not f.name.startswith('d10-') or f.stat().st_size>600000):
                continue
            if f.name=='s38-failures-5.tsv':
                continue
            if part=='obstructions' and f.name.endswith('-path.tsv'):
                continue
            if part=='unified' and (f.stat().st_size>320000 or f.name=='catalogue.tsv'):
                continue
            name=f.name
            if part=='obstructions' and not name.startswith('u'):
                name=f'u{n}-'+name
            include(f,name)
    for mode in ('narrow','full'):
        for name in ('products','queries'):
            include(raw/f'd6/{mode}/child/d6-{name}.tsv',f'd6-child-{mode}-{name}.tsv')
    include(raw/'unified/u38-pool.sha256')
    for count in (4,5):
        fields=['level'+str(j) for j in range(1,count+1)]+['siblings','chain','disconnected','separate']
        by={}
        identifiers={}
        for r in rows(raw/f'symbolic/s38-failures-{count}.tsv'):
            z=by.setdefault(int(r['n']),Counter())
            z['families']+=1
            z['failures']+=int(int(r['level'+str(count)])>0)
            identifiers.setdefault(int(r['n']),set()).add(int(r['idx']))
            for k in fields:z[k]+=int(r[k])
        result=[]
        for size,z in sorted(by.items()):
            # IDs need not be consecutive. Count actual alignment IDs.
            indexes=identifiers[size]
            result.append((size,len(indexes),z['families'],z['failures'],*(z[k]for k in fields)))
        table(dest/f's38-levels-{count}.tsv','n alignments families failing '+' '.join(fields),result)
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
