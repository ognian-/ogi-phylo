"""Reissue A18 capped boundaries, withholding solo gains until all predictions close."""
from pathlib import Path
import subprocess
from sys import argv

from a18_accept_lock import baseline, count, check, read, write


def run(root, out, tool):
    old = root / 'larch3-A18-B18.gDtsiCTc/acceptance'
    tags = ('N1','N2','N3','N4','J')
    capped = 0
    for tag in tags:
        base, grammar = baseline(root, old, tag)
        chosen = []
        for f, r in zip(read(old / f'{tag}.features.tsv'), read(old / f'{tag}.lift.tsv'), strict=True):
            check(f['id']==r['offer'], 'offer order changed')
            if r['capped'] == '1':
                p, m, x, y, z = (int(f[k],16) for k in ('p','m','x','y','z'))
                check(x+y==m==x|y and m+z==p==m|z and m not in (p,x,y,z), 'invalid package')
                chosen.append(tuple(f[k] for k in ('id','p','x','y','z')))
        capped += len(chosen)
        request = out / f'{tag}.capped.tsv'
        write(request,'id p x y z',chosen)
        with (out / f'{tag}.lift.tsv').open('w') as stream:
            subprocess.run([tool,out/'obs.txt',base/grammar,count(base),request],stdout=stream,check=True)
    check(capped==967,'changed control panel')
    records = []
    for tag in tags:
        old_lift = read(old / f'{tag}.lift.tsv')
        actual = read(old / f'{tag}.solo.tsv')
        proposals = read(out / f'{tag}.lift.tsv')
        for level in ('0','2'):
            section = [r for r in proposals if r['depth']==level]
            values = []
            for row in section:
                i=int(row['offer'])
                check(str(i)==actual[i]['offer']==old_lift[i]['offer'] and old_lift[i]['capped']=='1','offer')
                value,old_value,full = int(row['bound']),int(old_lift[i]['d2']),int(actual[i]['actual'])
                check(0<=value<=full and 0<=old_value<=full,'unsound result')
                values.append((value,old_value,full))
            aggregate = [sum(int(r[k]) for r in section) for k in
                         ('cut','triples','joins','visits','hits','landings','folds','unknown')]
            records.append((tag,level,len(section),sum(t==h for _,t,h in values),
                            sum(v==h for v,_,h in values),*aggregate,
                            *(sum(c) for c in zip(*values)),section[-1]['keys'],
                            section[-1]['domains'],section[-1]['projections']))
    write(out / 'd10-enrich-lift.tsv',
          'panel depth offers prior_exact exact cut triples joins calls hits raw folded unresolved '
          'lower prior total memo domains projections',records)


if __name__=='__main__':
    run(*(Path(s).resolve() for s in argv[1:]))
