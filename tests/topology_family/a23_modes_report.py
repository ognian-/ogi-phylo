"""Cross-check the independent A23 price arms and summarize effects."""
from collections import Counter, defaultdict
from pathlib import Path
import sys

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a21_forecast_oracle import decode
from a21_modes import digest
from a22_modes import location
from a22_modes_grade import save
from a23_modes import EXTRA, METHODS
from a23_modes_checks import validate

PANEL = 'd10-modes-'


def merge(run,out,wave,scope):
    other = scope=='siblings'
    left = run/'forecast'/('siblings-cases.tsv' if other else 'cases.tsv')
    right = out/('aux-siblings-cases.tsv' if other else 'aux-cases.tsv')
    cases = defaultdict(dict)
    for path in (left,right):
        for r in records(path):
            k = location(r)
            m = r['method']
            check(k in wave,'foreign signed address')
            if m in cases[k]:
                fields = ('parent','offered','shared','dead','pair','violated','strict')
                check(all(cases[k][m][v]==r[v] for v in fields),'inconsistent independent solve')
            else:
                cases[k][m] = r
    methods = ('first',*METHODS,'direct-union','union','pooled','bank')
    if not other:
        methods += ('refreshed',*EXTRA)
    check(all(set(v)==set(methods) for v in cases.values()),'missing policy')
    return cases,methods


def effects(run,out,wave):
    report,diff,tallies = [],[],[]
    all_banks = set()
    for scope in ('main','siblings'):
        cases,methods = merge(run,out,wave,scope)
        strict = {m:{k for k,v in cases.items() if v[m]['strict']=='1'} for m in methods}
        both = strict['direct']|strict['matched']
        three = both|strict['residual-direct']
        check(both<=strict['direct-union']<=strict['union']<=strict['pooled']<=strict['bank'],
              'nonmonotone policy')
        all_banks.update(strict['bank'])
        weight = sum(wave[k][2] for k in cases)
        for m in methods:
            c = strict[m]
            mass = sum(wave[k][2] for k in c)
            totals = Counter()
            for v in cases.values():
                totals.update({field:int(v[m][field]) for field in ('offered','shared','violated')})
                totals['paid'] += len(decode(v[m]['paid']))
            report.append((scope,m,len(cases),totals['offered'],totals['shared'],totals['violated'],
                          len(c),len(c-both),len(both-c),len(c-three),len(c-strict['direct-union']),
                          len(c-strict['first']),totals['paid'],f'{mass/weight:.10g}'))
        for k in sorted(strict['bank']-both):
            methods_on = [m for m in methods if k in strict[m]]
            diff.append((scope,cases[k]['bank']['parent'],*k,','.join(methods_on),wave[k][2]))
    table(out/(PANEL+'exact.tsv'),'cohort method addresses offered shared violated strict beyond_either '
          'lost_either beyond_three beyond_direct_pool beyond_prefix paid closed_mass_fraction',report)
    table(out/(PANEL+'exceptional.tsv'),'cohort parent box piece path closed_by mass',diff)
    for key in ('control','first','siblings','siblings-first','parent-pairs','menu','siblings-menu',
                'aux','aux-siblings','fresh','hidden','need'):
        path = (out if key in ('aux','aux-siblings','fresh','hidden','need') else run/'forecast')/(key+'-prices.tsv')
        rows = list(records(path))
        fields = ('rounds','pivots','comparisons','new_edges','strict')
        tallies.append((key,len(rows),*(sum(int(r[f]) for r in rows) for f in fields)))
    table(out/(PANEL+'work.tsv'),'stage models rounds pivots comparisons new_edges strict',tallies)
    return all_banks


def crosscheck(out):
    check((out/'hidden.tsv').read_bytes()==(out/'cycles.tsv').read_bytes(),'triangle enumerators differ')
    hidden = {location(r):r for r in records(out/(PANEL+'hidden.tsv')) if r['iteration']=='1'}
    first = {location(r):r for r in records(out/(PANEL+'cycles.tsv'))}
    check(hidden.keys()==first.keys() and all(v['missing']==hidden[k]['fresh'] for k,v in first.items()),
          'wrong first iteration')
    for stage in ('fresh','hidden'):
        found = [location(r) for r in records(out/(PANEL+stage+'.tsv')) if r['status']=='strict']
        check(sorted(found)==[location(r) for r in records(out/(stage+'-excluded.tsv'))],'wrong incremental cover')


def collect(data,run,out):
    validate(data,run,out)
    crosscheck(out)
    wave = ledger(run/'proof',14)
    bank = effects(run,out,wave)
    def keys(path):
        return {location(r) for r in records(path)}
    check(bank==keys(out/'aux-excluded.tsv')|keys(out/'aux-siblings-excluded.tsv'),'wrong bank keys')
    prior = keys(run/'forecast/excluded.tsv')|keys(run/'forecast/ancestor-excluded.tsv')
    fresh = keys(out/'fresh-excluded.tsv')
    hidden = keys(out/'hidden-excluded.tsv')
    check((prior|bank|fresh|hidden)<=wave.keys() and not (fresh|hidden)&(prior|bank) and not fresh&hidden,
          'overlap in new addresses')
    added = (bank|fresh|hidden)-prior
    table(out/'new-excluded.tsv','box piece path',sorted(added))
    table(out/(PANEL+'frontier.tsv'),'stage newly_excluded explicit_mass',
          [(tag,len(x),sum(wave[k][2] for k in x)) for tag,x in
           (('over_forecast',bank-prior),('after_hub',fresh),('after_exact',hidden),('all_additional',added))])
    files = ['new-excluded.tsv','responses.sha256','dormant-grade.sha256','cycles.sha256','hidden.sha256',
             'necessity.sha256',*(PANEL+t+'.tsv' for t in ('exact','frontier','exceptional','work'))]
    save(out,run,'results',files,['forecast/excluded.tsv','forecast/ancestor-excluded.tsv'])
    manifests = sorted(path for path in out.glob('*.sha256') if path.name not in ('seal.sha256','report.sha256'))
    items = {}
    for manifest in manifests:
        items['modes/'+manifest.name] = digest(manifest)
        for line in manifest.read_text().splitlines():
            sha,tag = line.split()
            pin(out/Path(tag).name if tag.startswith('modes/') else run/tag,sha)
            items[tag] = sha
    with (out/'report.sha256').open('w') as stream:
        for tag,sha in sorted(items.items()):
            print(sha,' '+tag,file=stream)
    print('additional verified',len(added),'sha256',digest(out/'report.sha256'))


if __name__ == '__main__':
    collect(*map(Path,sys.argv[1:]))
