"""Literal and retained payment codes. No code ever licenses a transaction."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
from unittest.mock import patch
import json
import sys
from optimal import check
from t29_live_open import save
from t36_reads import payments
from t37_fit import contrasts,fit
from t37_depth import apply
from c37_sources import HERE,A35,A36,PUB
import u36_refill


def load(path):
    return {k:(list(map(tuple,z['questions'])),z['masks'])for k,z in json.loads(path.read_text()).items()}


def history(root,studies):
    frames=[]
    for i,tag in enumerate(studies,35):
        frames.append((root/tag/'temporal',PUB/f'A{i}-B{i}/u{i}-refill.tsv',f'T{i}'))
    return frames


def broad(frames):
    samples=[(d,r)for src,controls,_ in frames for d,r in contrasts(src,controls)]
    result={}
    for k in ('count','room','all'):
        keys=sorted(set().union(*(d for d,r in samples if r[k])))
        # Untrained binary control on the complete historical vocabulary.
        codes=[1+int.from_bytes(sha256(('/'.join(q)).encode()).digest()[:8])%3 for q in keys]
        result[k]=keys,[sum(1<<j for j,c in enumerate(codes)if c>>i&1)for i in range(2)]
    return result


def census(root,src,dest,number):
    table=u36_refill.table
    def write(path,*args):
        table(path.with_name(path.name.replace('u36-',f'u{number}-')),*args)
    with patch.object(u36_refill,'table',write):
        u36_refill.census(root,src,dest)


def run(root,src,dest,number=37,studies=(A35,A36),more=()):
    dest.mkdir(exist_ok=True,parents=True)
    fitfile=HERE/f't{number}_fitted.json'
    check(fit(root,studies)==fitfile.read_text(),'changed training cohort')
    apply(root,src,dest,number,studies,HERE/f't{number}_depth.json')
    census(root,src,dest,number)
    frames=history(root,studies)
    panels={'first':load(HERE/'t36_panels.json'),'fit':load(fitfile),'broad':broad(frames),**dict(more)}
    details=[]
    summary=[]
    for label,model in panels.items():
        check(all(len(z[1])==2 for z in model.values()),'changed parity width')
        for s,f,cohort in [*frames,(src,dest/f'u{number}-refill.tsv','current')]:
            pairs,tallies=payments(s,f,model,cohort)
            for r in pairs:
                if label=='fit' and cohort!='current':
                    check(r['parity'] and r['mask'],'lost trained contrast')
                if label=='broad' and cohort!='current':
                    check(r['mask'],'missing historical literal')
                details.append(dict(model=label,**r))
            summary.extend(dict(model=label,**r)for r in tallies)
    save(dest/f't{number}-contrasts.tsv',details)
    save(dest/f't{number}-panels.tsv',summary)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
