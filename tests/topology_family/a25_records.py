"""Reconcile counts under the same score and population before reporting a change."""
import csv
from decimal import Decimal
from pathlib import Path
import sys
from optimal import check

PUB = Path(__file__).resolve().parents[2]/'publication'
PREVIOUS, NOW = PUB/'A24-B24', PUB/'A25-B25'


def rows(src, name):
    with (src/(name+'.tsv')).open() as stream:
        return list(csv.DictReader(stream,delimiter='\t'))


def one(src,name,**filtering):
    [row] = [r for r in rows(src,name) if all(r[k]==v for k,v in filtering.items())]
    return row


def compare():
    old = rows(PREVIOUS,'scores')
    check(old==rows(NOW,'scores') and [r['case'] for r in old]==[f'd{i}' for i in range(1,11)],
          'changed score baseline')
    scores = {}
    for r in old:
        lo,hi = int(r['lower']),int(r['tree'])
        check(hi-lo==int(r['gap'])>=0,'wrong score interval')
        scores[r['case']] = lo,hi
    check((scores['d2'],scores['d6'],scores['d10'])==((493,493),(853,853),(628,629)),
          'wrong counting scope')
    d2 = [r for r in rows(NOW,'d2-upper') if r['box'].isdigit()]
    check(len(set(r['box'] for r in d2))==len(d2)==97,'wrong d2 population')
    before,after = (sum(int(r[f]) for r in d2) for f in ('A24','best'))
    check(before==int(one(PREVIOUS,'d2-joint-upper',box='all')['best'])
          and after==int(one(NOW,'d2-upper',box='all')['best']),'d2 totals')
    yield 'd2',493,'optimal_upper',before,after

    d6 = rows(NOW,'d6-ledgers')
    check(len(set((r['box'],r['class']) for r in d6))==len(d6)==552,'wrong d6 population')
    before,after = (sum(int(r[f]) for r in d6) for f in ('prior','joint'))
    check(before==int(one(PREVIOUS,'d6-final',scope='all')['deeper'])
          and after==int(one(NOW,'d6-final')['joint']),'d6 totals')
    yield 'd6',853,'optimal_upper',before,after

    before = int(rows(PREVIOUS,'d10-frontier')[-1]['effective'])
    after = sum(int(r['effective']) for r in rows(NOW,'d10-boxes'))
    ledger = rows(NOW,'d10-frontier')
    check(before==int(ledger[0]['effective']) and after==int(ledger[-1]['effective']),'d10 totals')
    yield 'd10',628,'candidate_upper',before,after

    family = one(NOW,'b25-enrich-result',price='629')
    prev = int(one(PREVIOUS,'b24-counts',arm='full')['count'])
    total = int(family['total'])
    check(prev==int(family['old'])==int(family['common']) and int(family['lost'])==0 and
          total==prev+int(family['new']),'winner overlap')
    yield 'd10',629,'constructed_lower',prev,total
    two = [int(one(src,'d10-distance-coverage',score='629',strict_at_radius_two='0')['trees'])
           for src in (PREVIOUS,NOW)]
    check(two[-1]==prev,'radius-two anchor')
    yield 'd10',629,'safe_starts_2',*two
    u = one(NOW,'d10-distance-union',score='629',strict_at_radius_three='0')
    before,after = int(u['previous']),int(u['trees'])
    check(int(one(PREVIOUS,'d10-distance-union')['trees'])==before and
          before+int(u['additional'])==after<=prev,'radius-three union')
    yield 'd10',629,'safe_starts_3',before,after


def run():
    report = ['case\tscore\tpopulation\tprevious\tcurrent\tfactor']
    for case,score,kind,before,after in compare():
        a,b = (before,after) if kind.endswith('_upper') else (after,before)
        check(a>=b>0,'nonpositive count or regression')
        report.append('\t'.join(map(str,(case,score,kind,before,after,format(Decimal(a)/b,'.8f')))))
    data = ('\n'.join(report)+'\n').encode()
    if sys.argv[1:]==['--check']:
        check((NOW/'frontier.tsv').read_bytes()==data,'changed population ledger')
    else:
        check(not sys.argv[1:],'expected --check or no argument')
        sys.stdout.buffer.write(data)


if __name__=='__main__':
    run()
