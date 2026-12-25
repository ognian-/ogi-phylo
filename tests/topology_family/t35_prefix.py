"""Reconstruct the T35 blind gate, inherited charges and physical probe states."""
from hashlib import sha256
from random import Random
from tempfile import TemporaryDirectory
from pathlib import Path
from unittest.mock import patch

from a15_founder import check,proper,tags
from a15_founder_native import digest,read
from t24_predict import distribution
from t29_live_open import save
from t33_prefix import PREFIX,evidence,native
from t35_founders import SEEDS,START,SCRIPTS,cohort,token,policy
import t30_founder_states as states
import t31_founder_report as report

TABLES = tuple('t35-founder-'+x+'.tsv' for x in PREFIX)
LOCK = '608aec6ce2ac4a646c0268e654e63b6abc99ca1cd94573ffeb047e5704c20885'


def audit_draw(e,g,view,lane):
    value,n,pick,work = distribution(e,view['menu'])
    name = f'T35/{g}/{lane}/fixed'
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
    check(digest(base/'t31-founder-policy.sha256')==LOCK,'changed prior T35 decision')
    with cohort(), patch.multiple(report,SCRIPTS=SCRIPTS,policy=policy):
        report.attest(root,base)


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
                        row[k] = 'T35/'+v[4:]
            save(dest/new,rows)
    first = read(dest/'t35-founder-states.tsv')
    states_by_id = {r['id']:r for r in first}
    lanes = {r['group']:r for r in read(dest/'t35-founder-lanes.tsv')}
    for r in read(out/'live/t35-triggers.tsv'):
        s = states_by_id[r['parent']]
        check((s['grammar'],s['payments'],s['witness'],s['price'],s['count'])==
              (r['grammar'],r['due'],r['winner'],r['price'],r['count']),'foreign handoff')
        check(all(s[k]==r[k] for k in ('profile','tbr','screen','quotes','chart','probe')),
              'inherited cost drift')
        check(lanes[r['group']]['bank']==r['bank'],'changed paid bank')
