"""Cross-check native d10 prices, witness leaves and exact control outcomes."""
from collections import Counter
from pathlib import Path
from sys import argv

from a15_founder import Experiment, check, table
from a17_expand_report import sha, read, rows
from signals import measurements


def collect(root, out):
    e=Experiment(root)
    m=root/'larch3-A18-B18.gDtsiCTc/pool/panel-640'
    baseline=read(m/'RESULT.json')
    controls={r['policy']:r for r in rows(out/'d10-enrich-orders.tsv')}
    initial=int(controls['mask_0']['count'])
    check(initial==int(baseline['named_count']),'incumbent')
    files=[out/f for f in ('obs.txt','offers.tsv','prices.tsv','frozen.tsv','flat.tsv',
                            'recovered.tsv','dormant.tsv','uphill.tsv','d10-enrich-lift.tsv',
                            'd10-enrich-orders.tsv','d10-enrich-contacts.tsv')]
    reports=[]
    counts={}
    for name in ('first','compact','wave','third'):
        folder=out/name
        runs=rows(folder/'batches.tsv')
        r=runs[-1]
        data=read(folder/'RESULT.json')
        for k in ('reference_sha256','observations_sha256','mask_order','score'):
            check(data[k]==baseline[k],f'changed {k}')
        check(data['complete'] and not data['global_coverage'],'wrong coverage')
        witness=folder/data['witness']
        score,_,clades,_=measurements(witness,e.ranks,e.identity,e.columns)
        check(score==629 and len(clades)==593 and sha(witness)==data['witness_sha256'],'literal tree')
        counts[name]=int(data['named_count'])
        check(counts[name]==int(r['optimum']) and int(r['best'])==score,'result mismatch')
        if name in ('first','compact'):
            check(counts[name]==int(controls['mask_15']['count']),'subset mismatch')
        else:
            before=counts['first' if name=='wave' else 'wave']
            check(before==int(runs[0]['optimum'])<counts[name],'old projection changed')
        work=[]
        for phase in ('produce','verify'):
            row=read(out/f'{name}-{phase}.json')
            check(row['complete'] and row['operation']==('symbolic-topologies' if phase=='produce'
                                                        else 'verify-symbolic'),'replay')
            work.extend(row[k] for k in ('work','peak_bytes','elapsed_ns'))
        reports.append((name,*r.values(),*work,score))
        files.extend(sorted(folder.glob('*')))
    table(out/'d10-enrich.tsv','study '+' '.join(r)+' work peak_bytes elapsed_ns verify_work '
          'verify_peak verify_ns literal',reports)

    # Every sampled orientation uses one accepting exterior. Group only by
    # shape and price here. The archived ledger also records path length.
    prices=Counter()
    for r in rows(out/'prices.tsv'):
        prices[tuple(int(r[k]) for k in ('fork','a_price','b_price','final'))]+=int(r['draws'])
    check(sum(prices.values())==5983682 and min(k[-1] for k in prices)==629,'distant prices')
    table(out/'d10-enrich-contacts.tsv','fork first second together draws',
          [(*key,n) for key,n in sorted(prices.items())])
    lifts=rows(out/'d10-enrich-lift.tsv')
    check(sum(int(r['exact']) for r in lifts if r['depth']=='2')==967,'changed capped outcomes')
    for tag in ('N1','N2','N3','N4','J'):
        files.extend(out/f'{tag}.{name}.tsv' for name in ('capped','lift'))
    screen=out/'d10-enrich-distance.tsv'
    if screen.is_file() and screen.stat().st_size:
        panel,=rows(screen)
        check(int(panel['oriented'])==17559334520,'orientation mismatch')
        files.append(screen)
    with (out/'d10-enrich.sha256').open('w') as stream:
        for path in files:
            print(sha(path),' enrichment/'+str(path.relative_to(out)),file=stream)


if __name__=='__main__':
    collect(*(Path(s).resolve() for s in argv[1:]))
