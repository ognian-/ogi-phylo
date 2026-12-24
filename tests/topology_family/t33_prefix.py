"""Reconstruct the T33 blind gate, inherited charges and physical probe states."""
from collections import Counter
from hashlib import sha256
from random import Random
from tempfile import TemporaryDirectory
from pathlib import Path
from unittest.mock import patch

from a15_founder import check,proper,tags
from a15_founder_native import digest,read
from t24_predict import distribution
from t28_founders import HERE,manifest,seal
from t29_live_open import save
from t32_plan import T31
from t33_founders import SEEDS,START,SCRIPTS,cohort,f,token,policy
import t30_founder_states as states
import t31_founder_report as report

PREFIX = ('charges','paired','fallback','lanes','grants','states','overlap')
TABLES = tuple('t33-founder-'+x+'.tsv' for x in PREFIX)
LOCK = '74a9e285776fbf6d9933d044d4c5afcd2e832f4f76256d7f7425d002e992498b'


def audit_draw(e,g,view,lane):
    value,n,pick,work = distribution(e,view['menu'])
    name = f'T33/{g}/{lane}/fixed'
    check(token(g,lane)==name and (value,n)==(view['price'],view['count']),'founder pool')
    rng = Random(int(sha256(name.encode()).hexdigest(),16))
    rows,seen = [],set()
    while len(rows)<min(2,n-1):
        j = rng.randrange(n)
        if j in seen:
            continue
        seen.add(j)
        work += e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
        tree = pick(j)
        if proper(tree)!=proper(view['tree']):
            check(e.score(tree)==value,'founder score')
            rows.append([g,len(rows)+1,j,tree.key.hex(),value,work,tags(proper(tree))])
    return rows,work


def attest(root,out):
    base = out/'founders/temporal'
    check(digest(base/'t31-founder-policy.sha256')==LOCK,'changed prior T33 decision')
    with cohort(), patch.multiple(report,SCRIPTS=SCRIPTS,policy=policy):
        report.attest(root,base)


def evidence(out):
    base = out/'founders/temporal'
    names = [p.relative_to(base) for p in base.rglob('*') if p.is_file()
             and p.suffix in ('.pb','.in','.tsv','.sha256')]
    return manifest(base,names)


def verify(root,out,dest):
    attest(root,out)
    with TemporaryDirectory() as work, cohort(), patch.object(states,'audit_draw',audit_draw), \
         patch.multiple(report,START=START,SEEDS=SEEDS,histories=states.histories):
        tmp = Path(work)
        report.collect(root,out/'founders/temporal',tmp)
        for tag,new in zip(PREFIX,TABLES,strict=True):
            rows = read(tmp/f't31-founder-{tag}.tsv')
            for row in rows:
                for k,v in row.items():
                    if v.startswith('T30/'):
                        row[k] = 'T33/'+v[4:]
            save(dest/new,rows)
    first = read(dest/'t33-founder-states.tsv')
    old = read(root/T31/'temporal/founder-release/t31-founder-states.tsv')
    states_by_id = {r['id']:r for r in [*first,*old]}
    lanes = {r['group']:r for r in read(dest/'t33-founder-lanes.tsv')}
    for r in read(out/'live/t33-triggers.tsv'):
        s = states_by_id[r['parent']]
        check((s['grammar'],s['payments'],s['witness'],s['price'],s['count'])==
              (r['grammar'],r['due'],r['winner'],r['price'],r['count']),'foreign handoff')
        check(all(s[k]==r[k] for k in ('profile','tbr','screen','quotes','chart','probe')),
              'inherited cost drift')
        if r['panel']!='fixed':
            check(lanes[r['group']]['bank']==r['bank'],'changed paid bank')


def native(root,out):
    from t31_founder_replay import native as repeat
    from t26_acquire import BINARY
    with TemporaryDirectory() as path:
        repeat(root/BINARY,out/'founders/temporal',root,Path(path)/'normalized.tsv')
