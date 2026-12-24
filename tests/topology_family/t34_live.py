"""Reissue or verify the blind T34 acquisitions, transactions and outcome tables."""
from argparse import ArgumentParser
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import read
from t28_founders import HERE,manifest,seal
from t34_founders import PUBLIC
from t34_examples import examples
import t34_audit as audit
import t34_bills as bills
import t34_effects as effects
import t34_grants as grants
import t34_prefix as prefix
import t34_cache as cache
import t34_regression as regression

SOURCES = ('t34_regression.py','t34_cache.py','t34_examples.py','t34_live.sh','t34_live.py','t34_effects.py','t34_audit.py',
           't34_bills.py','t33_reuse.py','t33_prefix.py','t33_slack.py','t33_audit.py',
           't33_bills.py','t33_effects.py','t31_founder_replay.py','t28_founder_replay.py','t26_replay.py',
           't22_replay.py','t25_replay.py','t22_audit.py','u30_account.py',*prefix.report.DRIVERS)
TABLES = (*prefix.TABLES,*audit.FILES,*bills.FILES,*effects.FILES,*cache.FILES,*regression.FILES)
PIN = 't34-archive.sha256'
LOCKS = [*('live/'+k for k in grants.LOCKS),'analysis/sources.sha256','analysis/tables.sha256']
PUBLISHED = [*('live/'+n for n in grants.PUBLIC_ROWS),
             *('analysis/'+n for n in TABLES if n.startswith('t34-'))]


def analyze(root,out,dest):
    examples()
    prefix.verify(root,out,dest)
    audit.reader(root,out,dest)
    bills.funding(out,dest)
    effects.effects(out,dest)
    regression.replay(root,out,dest)


def run(root,out,mode):
    if mode=='native-founders':
        prefix.attest(root,out)
        prefix.native(root,out)
        return
    if mode=='acquire':
        grants.acquire(root,out)
        return
    grants.verify(root,out)
    if mode not in ('native','native-live'):
        dest = out/'analysis'
        compute = mode=='report'
        if compute:
            dest.mkdir(exist_ok=True)
            analyze(root,out,dest)
            seal(dest/'tables.sha256',manifest(dest,TABLES))
            seal(dest/'sources.sha256',manifest(HERE,SOURCES))
            seal(dest/'timing.sha256',manifest(out/'live',[grants.TIMES]))
            seal(out/PIN,manifest(out,LOCKS))
        check((dest/'tables.sha256').read_text()==manifest(dest,TABLES),'changed analysis')
        check((dest/'sources.sha256').read_text()==manifest(HERE,SOURCES),'changed analysis sources')
        check((out/PIN).read_text()==manifest(out,LOCKS),'changed T34 receipts')
        check((dest/'timing.sha256').read_text()==manifest(out/'live',[grants.TIMES]),
              'changed measurements')
        clocks = read(out/'live'/grants.TIMES)
        check(len(clocks)==4 and all(int(r['wall_ns'])>0 and int(r['cpu_ns'])>0 for r in clocks),
              'missing timing')
        if mode=='publish':
            PUBLIC.mkdir(exist_ok=True,parents=True)
            for f in (*PUBLISHED,PIN,'live/'+grants.TIMES):
                copyfile(out/f,PUBLIC/Path(f).name)
        if not compute:
            for f in (*PUBLISHED,PIN):
                check((out/f).read_bytes()==(PUBLIC/Path(f).name).read_bytes(),'public drift '+f)
        if mode in ('check','audit'):
            with TemporaryDirectory() as work:
                tmp = Path(work)
                analyze(root,out,tmp)
                check(manifest(tmp,TABLES)==manifest(dest,TABLES),'analysis mismatch')
            print('T34 independent reconstruction verified',len(PUBLISHED),'public tables',flush=True)
    if mode in ('audit','native'):
        prefix.native(root,out)
    if mode in ('audit','native','native-live'):
        audit.reissue(root,out)


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('mode',choices=('acquire','report','check','audit','native','publish',
                                    'native-founders','native-live'))
    cli.add_argument('out',type=Path)
    cli.add_argument('root',type=Path)
    args = cli.parse_args()
    run(args.root.resolve(),args.out.resolve(),args.mode)
