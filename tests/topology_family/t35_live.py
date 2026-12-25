"""Verify claims, publish T35 tables or reissue the native acquisition."""
from argparse import ArgumentParser
from functools import lru_cache
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory
from unittest.mock import patch

from a15_founder import check
from a15_founder_native import read
from t28_founders import HERE,manifest,seal
from t35_founders import PUBLIC
from t35_examples import examples
from u30_account import Account
import t35_audit as audit
import t35_bills as bills
import t35_effects as effects
import t35_extension as extension
import t35_grants as grants
import t35_prefix as prefix
import t35_receipts as receipts
import t35_time as timing
import t35_witness as witness

SOURCES = ('t35_witness.py','t35_time.py','t35_receipts.py','t35_examples.py','t35_live.sh','t35_live.py',
           't35_effects.py','t35_audit.py','t35_bills.py','t34_audit.py','t34_cache.py',
           't34_bills.py','t33_reuse.py','t33_prefix.py','t33_slack.py','t33_audit.py',
           't33_bills.py','t33_effects.py','t31_founder_replay.py','t28_founder_replay.py',
           't26_replay.py','t22_replay.py','t25_replay.py','t22_audit.py','u30_account.py',
           *prefix.report.DRIVERS)
TABLES = (*prefix.TABLES,*audit.FILES,*receipts.FILES,*bills.FILES,*effects.FILES,*timing.FILES,
          *witness.FILES)
PIN = 't35-archive.sha256'
LOCKS = [*('live/'+k for k in grants.LOCKS),*('extension/'+k for k in extension.LOCKS),
         'analysis/sources.sha256','analysis/tables.sha256']
PUBLISHED = [*('live/'+n for n in grants.PUBLIC_ROWS),*('extension/'+n for n in extension.PUBLIC_ROWS),
             *('analysis/'+n for n in TABLES if n.startswith('t35-'))]
CLOCKS = ['live/'+grants.TIMES,'extension/'+extension.TIMES]


def analyze(root,out,dest):
    prefix.verify(root,out,dest)
    audit.reader(root,out,dest)
    with extension.unpacked(out/'extension') as jobs:
        receipts.reader(root,out,dest,jobs)
    # Account is a frozen value object. Tickets, rejections and actual work
    # are still checked separately at every debit, including on identical states.
    with patch.object(Account,'address',lru_cache(maxsize=256)(Account.address)):
        examples()
        bills.funding(root,out,dest)
    effects.effects(root,out,dest)
    timing.timing(root,out,dest)
    witness.retrospective(root,out,dest)


def run(root,out,mode):
    if mode=='native-founders':
        prefix.attest(root,out)
        prefix.native(root,out)
        return
    grants.verify(root,out)
    extension.verify(out)
    if mode not in ('native','native-live'):
        dest = out/'analysis'
        compute = mode=='report'
        if compute:
            dest.mkdir(exist_ok=True)
            analyze(root,out,dest)
            seal(dest/'tables.sha256',manifest(dest,TABLES))
            seal(dest/'sources.sha256',manifest(HERE,SOURCES))
            seal(dest/'timing.sha256',manifest(out,CLOCKS))
            seal(out/PIN,manifest(out,LOCKS))
        check((dest/'tables.sha256').read_text()==manifest(dest,TABLES),'changed analysis')
        check((dest/'sources.sha256').read_text()==manifest(HERE,SOURCES),'changed analysis sources')
        check((out/PIN).read_text()==manifest(out,LOCKS),'changed T35 receipts')
        check((dest/'timing.sha256').read_text()==manifest(out,CLOCKS),'changed measurements')
        clocks = [r for f in CLOCKS for r in read(out/f)]
        check(len(clocks)==5 and all(int(r['wall_ns'])>0 and int(r['cpu_ns'])>0 for r in clocks),
              'missing timing')
        if mode=='publish':
            PUBLIC.mkdir(exist_ok=True,parents=True)
            for f in (*PUBLISHED,PIN,*CLOCKS):
                copyfile(out/f,PUBLIC/Path(f).name)
        if not compute:
            for f in (*PUBLISHED,PIN):
                check((out/f).read_bytes()==(PUBLIC/Path(f).name).read_bytes(),'public drift '+f)
        if mode in ('check','audit'):
            with TemporaryDirectory() as work:
                tmp = Path(work)
                analyze(root,out,tmp)
                check(manifest(tmp,TABLES)==manifest(dest,TABLES),'analysis mismatch')
            print('T35 independent reconstruction verified',len(PUBLISHED),'public tables',flush=True)
    if mode in ('audit','native'):
        prefix.native(root,out)
    if mode in ('audit','native','native-live'):
        with extension.unpacked(out/'extension') as jobs:
            audit.reissue(root,out,jobs)


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('mode',choices=('report','check','audit','native','publish',
                                    'native-founders','native-live'))
    cli.add_argument('out',type=Path)
    cli.add_argument('root',type=Path)
    args = cli.parse_args()
    run(args.root.resolve(),args.out.resolve(),args.mode)
