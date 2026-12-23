"""Reconstruct the 80 A23 witnesses for the complete one-unit triple family."""
from collections import Counter
from pathlib import Path
import sys
import zlib

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_rows import Bank, parse_terms, terms
from a20_crossprice import Atlas
from a20_separate import UNIT, verify_primal
from a21_forecast_oracle import Domain, FIELDS, encode, decode
from a21_modes import digest
from a22_modes import location
from a23_modes_fresh import load, seed
from a23_modes_grade import rows
from a23_modes_checks import validate

A23='larch3-A23-B23.7YViPMG3'
REPORT='8381d686bf3b28f2cac94080bbbe47dc0b9efcaa0b5eab381c2d29e7c803e953'


def payload(model,point):
    events = []
    alternatives = {}
    clades = {}
    for i,c in model.gaps(point).items():
        if c<UNIT:
            opts = model.live(i)
            check(opts and 0<=c==int(c), 'unpaid or fractional unary')
            ids = [alternatives.setdefault(t,len(alternatives)) for t in opts]
            events.append((i,int(c),len(ids),*ids))
    bodies = []
    for option in alternatives:
        indices = [clades.setdefault(x,len(clades)) for x in model.atlas.decode(option)]
        bodies.append((len(indices),*indices))
    split = [(model.bank.bit[x].bit_length()-1,format(model.bank.rule(x),'x')) for x in clades]
    data = [(len(split),len(bodies),len(events)),*split,*bodies,*events]
    return ''.join(' '.join(map(str,row))+'\n' for row in data).encode()


def inputs(data,out):
    old = data/A23
    root = old/'modes'
    pin(root/'report.sha256',REPORT)
    for line in (root/'report.sha256').read_text().splitlines():
        sha,path = line.split()
        pin(old/path,sha)
    panel = [r for r in records(root/'d10-modes-hidden.tsv') if r['status']=='fixed']
    check(len(panel)==80 and len({location(r) for r in panel})==80,'unrecognized panel')
    wave = ledger(old/'proof',14)
    problem = Atlas(Bank(data))
    main,other = load(root,'aux'),load(root,'aux-siblings')
    scope,prices = main[0]|other[0],main[1]|other[1]
    controls = rows(old,'control')|rows(old,'siblings')
    first = rows(old,'first')|rows(old,'siblings-first')
    endpoints = {location(r):r for tag in ('fresh','hidden')
                 for r in records(root/(tag+'-prices.tsv'),FIELDS.split())}
    out.mkdir(exist_ok=True,parents=True)
    (out/'inputs').mkdir(exist_ok=True)
    known = []
    for t,r in enumerate(panel,1):
        k = location(r)
        model = Domain(problem,wave[k])
        if k in endpoints:
            source=endpoints[k]
        else:
            prior = scope[k]
            choices = dict(pairs=controls[k],first=first[k],**prices.get(k,{}))
            source = choices[prior['reference']]
            check(source['witness']==terms(seed(prior,choices)),'unexpected mixed point')
        point = verify_primal(problem.b,model.cond,source['witness'])
        raw = payload(model,point)
        path=out/'inputs'/f'{t}.z'
        path.write_bytes(zlib.compress(raw,1))
        known.append((t,r['cohort'],r['parent'],*k,source['stage'],source['witness'],source['clauses'],digest(path)))
        if t==1 or t%8==0:
            print(t,len(raw),raw.splitlines()[0],flush=True)
    table(out/'inputs.tsv','case cohort parent box piece path stage witness clauses digest',known)
    print('inputs',digest(out/'inputs.tsv'))


if __name__ == '__main__':
    inputs(*map(Path,sys.argv[1:]))
