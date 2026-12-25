"""Independent temporal cohorts with unchanged T35 acquisition and receipt format.

Only stream labels, the registered policy and collision history change.
Internal T35 identifiers are local to the directory containing the receipt.
"""
from argparse import ArgumentParser
from contextlib import contextmanager, ExitStack
from hashlib import sha256
from pathlib import Path
from random import Random
from unittest.mock import patch

from a15_founder import check,proper,tags
from a15_founder_native import digest
from t24_predict import distribution
from t28_founders import HERE,manifest
import t35_founders as original
import t35_prefix as prefix
import t35_rule as rule
import t35_grants as grants
import t35_extension as extension
import t35_live as live

T35 = 'larch3-A35-B35.uaa3dHT0/temporal'


def cohort_history(paths):
    yield from original.history()
    for path in (T35,*paths):
        folder = path+'/founders/temporal'
        yield folder,[f'{folder}/prefix-{i}/native.tsv' for i in range(10)]


def replay_draw(label,e,g,view,lane):
    value,n,pick,work = distribution(e,view['menu'])
    name = f'{label}/{g}/{lane}/fixed'
    check((value,n)==(view['price'],view['count']),'founder pool')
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


@contextmanager
def streams(number,start,earlier):
    label = 'T'+str(number)
    rules = [f't{number}_protocol.txt','t36_stream.py',*original.RULE]
    scripts = tuple(dict.fromkeys((*original.SCRIPTS,*rules)))
    seeds = range(start,start+40)

    def policy(folder):
        return manifest(HERE,rules)

    @contextmanager
    def cohort():
        with patch.multiple(original.f,START=start,SEEDS=seeds,
                            history=lambda:cohort_history(earlier),policy=policy,
                            token=lambda g,l:f'{label}/{g}/{l}/fixed',SCRIPTS=scripts):
            yield

    def stream(s):
        check(s.startswith('T35/'),'unexpected stream')
        return Random(label+s[3:])

    def audit(s):
        family,tail = s.split('/',1)
        check(family=='T35','unexpected receipt')
        return Random(f'T{number}/{tail}')

    with ExitStack() as stack:
        stack.enter_context(patch.multiple(prefix,START=start,SEEDS=seeds,SCRIPTS=scripts,
            policy=policy,cohort=cohort,LOCK=sha256(policy(None).encode()).hexdigest(),
            audit_draw=lambda *a:replay_draw(label,*a)))
        stack.enter_context(patch.object(original,'cohort',cohort))
        stack.enter_context(patch.object(grants,'cohort',cohort))
        stack.enter_context(patch.object(rule,'Random',stream))
        for module in (live.audit,live.receipts):
            stack.enter_context(patch.object(module,'Random',audit))
        yield


def run(number,start,earlier,root,out,mode):
    with streams(number,start,earlier):
        if mode=='founders':
            original.acquire(root,out)
            prefix.attest(root,out)
        elif mode=='local':
            grants.acquire(root,out)
        elif mode=='extension':
            extension.acquire(root,out)
        elif mode=='verify':
            grants.verify(root,out)
            extension.verify(out)
            dest = out/'analysis'
            for lock,base,items in [('sources.sha256',HERE,live.SOURCES),
                                    ('tables.sha256',dest,live.TABLES)]:
                check((dest/lock).read_text()==manifest(base,items),'temporal lock')
        else:
            check(mode in ('report','native','native-founders','native-live'),'unknown mode')
            live.run(root,out,mode)


if __name__=='__main__':
    p = ArgumentParser()
    p.add_argument('mode')
    p.add_argument('out',type=Path)
    p.add_argument('root',type=Path)
    args = p.parse_args()
    run(36,60101,(),args.root.resolve(),args.out.resolve(),args.mode)
