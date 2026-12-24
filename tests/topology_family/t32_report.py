"""Recompute the deterministic T32 panel and its funded comparisons."""
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

from a15_founder import check
from a15_founder_native import read
from t28_founders import manifest, seal
from t29_live_open import save
from t32_plan import HERE, PUBLIC, PLAN, CLOCK, freeze
from t32_audit import payments
import t32_score as cost
import t32_outcomes as effect
import t32_tail as tail

CORE = ('t32_audit.py','t32_report.py','t32_outcomes.py','t32_score.py','t32_tail.py','t32_live.py',
        't22_audit.py','t22_replay.py','t25_replay.py','u30_account.py')
REPORTS = (*cost.FILES,*effect.FILES,*tail.FILES,'t32-checks.tsv','t32-jobs.tsv',
           'payload.sha256','t32-payload.sha256')
LOCKS = ('protocol.sha256','inputs.sha256','prospective.sha256','second.sha256',
         'raw.sha256','analysis.sha256','reports.sha256')
PIN = 't32-archive.sha256'
OBSERVATIONS = (CLOCK,'t32-physical-clock.tsv')
PUBLICATIONS = (*PLAN,'t32-second.tsv',
                *(tag for tag in REPORTS if tag.startswith('t32-')))


def jobs(out,tmp,result):
    """Reconstruct the physical acquisition bill directly from named receipts."""
    bills = []
    for r in result:
        g,b = r['group'],r['lane']
        folder = out/f'lane-{g}-{b}'
        calls = read(folder/'donors.tsv')
        charts = [z for file in sorted((folder/'native').glob('*.tsv')) for z in read(file)]
        check(len(calls)==r['donors'] and len(charts)==r['charts'], 'wrong job counts')
        bills.append(dict(group=g,lane=b,first=r['repairs'],second=r['grants']-r['repairs'],
                          calls=len(calls),charts=len(charts),
                          menus=sum(int(x['group'])==g and int(x['lane'])==b for x in read(out/'menus.tsv')),
                          tbr=sum(int(x['tbr']) for x in calls),
                          profile=sum(int(x['profile']) for x in calls),
                          chart=sum(int(x['work']) for x in charts)))
    save(tmp/'t32-jobs.tsv',bills)
    if not (out/'registered').exists():
        check((out/'t32-work.tsv').read_bytes()==(tmp/'t32-jobs.tsv').read_bytes(),
              'wrong fresh acquisition bill')
    # This digest stays invariant under the diagnostic column correction.
    # Bind every branch, draw and job directly. Verify both locks separately.
    omit = {'t32-work.tsv','second.sha256','prospective.sha256'}
    lines = (out/'raw.sha256').read_text().splitlines(keepends=True)
    evidence = ''.join(row for row in lines if row.strip().split('  ',1)[1] not in omit)
    (tmp/'payload.sha256').write_text(evidence)
    (tmp/'t32-payload.sha256').write_text(manifest(tmp,['payload.sha256']))


def examples():
    # A paid sibling has a real cost and comes from the same repair as
    # every other sibling. It cannot inherit a previous sibling's budget.
    def test(name,p,n,t,work):
        return dict(state=name,parent='repair',stage='grant2',price=p,count=n,tbr=t,
                    profile=work,grammar_work=work,version=name,grammar='m',payment='p',
                    room=2,held='a',inherited='b')
    source = dict(test('repair',630,4,0,0),stage='repair')
    first = test('first',630,6,2,1)
    second = test('second',629,1,6,3)
    path = [(source,first,(2,1,1),(2,1,1)),(source,second,(6,3,3),(8,4,4))]
    from collections import Counter
    for limit,answer in [((1,9,9),'repair'),((7,4,4),'first'),((8,3,4),'first'),
                         ((8,4,3),'first'),((8,4,4),'second')]:
        row = cost.funded({'trial':'tiny','release':'b','choice':'a'},path,'first','policy','two','test',limit,Counter(),[])
        check(row['winner']==answer,'wrong funded sibling')
    # A tempting endpoint with a larger volume cannot beat a better price.
    check(cost.merit(first)<cost.merit(second),'wrong objective order')


def derive(root,out,tmp):
    examples()
    result,screens = payments(root,out)
    save(tmp/'t32-checks.tsv',result)
    jobs(out,tmp,result)
    cost.score(out,tmp)
    effect.outcomes(root,out,tmp)
    tail.diagnostic(out,tmp,screens)
    print('T32 verified',sum(r['visits'] for r in result),'visits',
          sum(r['grants'] for r in result),'grants',sum(r['repairs'] for r in result),
          'repairs',flush=True)


def report(root,out,mode):
    for name in OBSERVATIONS:
        entries = read(out/name)
        check(all(int(v)>0 for r in entries for k,v in r.items() if k.endswith('_ns')) and
              len(entries)==(3 if name==CLOCK else 6), 'incomplete timing observations')
    if mode in ('run','report'):
        derive(root,out,out)
        seal(out/'reports.sha256',manifest(out,REPORTS))
        seal(out/'analysis.sha256',manifest(HERE,CORE))
    check((out/'reports.sha256').read_text()==manifest(out,REPORTS) and
          (out/'analysis.sha256').read_text()==manifest(HERE,CORE),'analysis drift')
    if mode=='publish':
        PUBLIC.mkdir(parents=True,exist_ok=True)
        for tag in (*PUBLICATIONS,*OBSERVATIONS):
            copyfile(out/tag,PUBLIC/tag)
        (PUBLIC/PIN).write_text(manifest(out,LOCKS))
    if mode in ('publish','check','audit'):
        locked = (PUBLIC/PIN).read_text()
        if (out/'registered').exists():
            check(locked==manifest(out,LOCKS), 'changed historical release')
        else:
            for line in manifest(out,['inputs.sha256','analysis.sha256','reports.sha256']).splitlines():
                check(line in locked.splitlines(), 'changed fresh release')
        check(manifest(out,PUBLICATIONS)==manifest(PUBLIC,PUBLICATIONS), 'changed T32 release')
    if mode in ('check','audit'):
        with TemporaryDirectory() as work:
            scratch = Path(work)
            freeze(root,scratch)
            check(manifest(scratch,PLAN)==manifest(out,PLAN),'different prospective rank sample')
            derive(root,out,scratch)
            check(manifest(scratch,REPORTS)==manifest(out,REPORTS),'different funded replay')
