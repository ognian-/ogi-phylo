"""Increment to the independently verified A22 primary and ancestor cover."""
from hashlib import sha256
from pathlib import Path
import sys

from a19_repack import check, records, table
from a19_repack_branch import ledger


def key(r):
    return int(r['box']),int(r['piece']),r['path']


def main(run,out):
    base = run/'forecast'
    wave = ledger(run/'proof',12)
    covered = {key(r) for name in ('excluded.tsv','ancestor-excluded.tsv') for r in records(base/name)}
    control = {int(r['parent']):key(r) for r in records(base/'control.tsv') if r['strict']=='0'}
    seen,authorized = set(),set()
    for r in records(out/'paired-cases.tsv'):
        if r['method']!='paired-union':
            continue
        p = int(r['parent'])
        check(p not in seen and control[p]==key(r),'bad supplementary domain')
        seen.add(p)
        if r['strict']=='1':
            check(r['paid']!='-','empty supplemental payment')
            authorized.add(key(r))
    check(seen==control.keys() and covered|authorized<=wave.keys(),'unverified address')
    extra = authorized-covered
    table(out/'paired-excluded.tsv','box piece path',sorted(authorized))
    table(out/'new-excluded.tsv','box piece path',sorted(extra))
    summary = []
    for name,panel in (('wave',set()),('primary_ancestor',covered),('supplemented',covered|authorized)):
        summary.append((name,len(wave)-len(panel),sum(row[2] for k,row in wave.items() if k not in panel)))
    table(out/'d10-modes-frontier.tsv','stage cells mass',summary)
    with (out/'frontier.sha256').open('w') as stream:
        for directory,prefix,files in (
            (run/'proof','proof',['leaves-12.tsv']),
            (base,'forecast',['control.tsv','excluded.tsv','ancestor-excluded.tsv']),
            (out,'modes',['paired.sha256','paired-cases.tsv','paired-prices.tsv','paired-excluded.tsv',
                          'new-excluded.tsv','d10-modes-frontier.tsv'])):
            for name in files:
                print(sha256((directory/name).read_bytes()).hexdigest(),' '+prefix+'/'+name,file=stream)
    print(len(authorized),'secondary strict',len(extra),'additional')


if __name__ == '__main__':
    main(*map(Path,sys.argv[1:]))
