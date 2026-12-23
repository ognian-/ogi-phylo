"""Reconcile each population against the previous frontier before taking ratios."""
from decimal import Decimal
import sys
from optimal import check
from a25_records import PUB, rows, one

PREV, NOW = PUB/'A25-B25', PUB/'A26-B26'


def upper(name,columns,previous,prior,current,n):
    def indexed(src):
        out = {}
        for r in rows(src,name):
            if r['box']=='all' or (src==PREV and name=='d2-upper' and r['box']=='focus'):
                continue
            k = tuple(int(r[f]) for f in columns)
            check(k not in out,'repeated counting class')
            out[k] = r
        return out
    old,new = indexed(PREV),indexed(NOW)
    check(old.keys()==new.keys() and len(old)==n,'wrong population')
    for k,r in new.items():
        check(int(old[k][previous])==int(r[prior])>=int(r[current])>=0,'wrong class budget')
    return sum(int(r[prior]) for r in new.values()),sum(int(r[current]) for r in new.values())


def compare():
    old = rows(PREV,'scores')
    check(old==rows(NOW,'scores') and [r['case'] for r in old]==[f'd{i}' for i in range(1,11)],
          'changed score baseline')
    scores = {}
    for r in old:
        lo,hi = int(r['lower']),int(r['tree'])
        check(hi-lo==int(r['gap'])>=0,'wrong score interval')
        scores[r['case']] = lo,hi
    check((scores['d2'],scores['d6'],scores['d10'])==((493,493),(853,853),(628,629)),
          'wrong counting scope')
    d2 = upper('d2-upper',['box'],'best','A25','best',97)
    check(d2==tuple(int(one(d,'d2-upper',box='all')['best']) for d in (PREV,NOW)),'d2 total')
    yield 'd2',493,'optimal_upper',*d2
    d6 = upper('d6-ledgers',['box','class'],'joint','prior','joint',552)
    check(d6==tuple(int(one(d,'d6-final')['joint']) for d in (PREV,NOW)),'d6 total')
    yield 'd6',853,'optimal_upper',*d6

    boxes = rows(NOW,'d10-boxes')
    before = int(rows(PREV,'d10-frontier')[-1]['effective'])
    after = sum(int(r['effective']) for r in boxes)
    ledger = rows(NOW,'d10-frontier')
    check(len({int(r['box']) for r in boxes})==len(boxes)==16 and
          sum(int(r['before']) for r in boxes)==before==int(ledger[0]['effective'])
          and after==int(ledger[-1]['effective']),'d10 totals')
    last = rows(NOW,'d10-final-boxes')
    check(len(last)==len(boxes) and {r['box']:r['before'] for r in last}==
          {r['box']:r['effective'] for r in boxes},'unmatched final box')
    sealed = sum(int(r['effective']) for r in last)
    check(int(one(NOW,'d10-final',stage='parent')['effective'])==after>=sealed==
          int(one(NOW,'d10-final',stage='refreshed')['effective']),'wrong final amount')
    yield 'd10',628,'candidate_upper',before,sealed

    anchor = int(one(PREV,'b25-enrich-result',price='629')['total'])
    def retain(phase,previous):
        r = one(NOW,'b26-enrich-result',phase=phase,score='629')
        check(previous==int(r['common']) and int(r['lost'])==0 and
              previous+int(r['new'])==int(r['total']),'named winner overlap')
        return int(r['total'])
    total = retain('direct',anchor)
    check(retain('full',retain('prefix',anchor))==total,'inconsistent enrichment')
    yield 'd10',629,'constructed_lower',anchor,total
    two = [int(one(src,'d10-distance-coverage',score='629',strict_at_radius_two='0')['trees'])
           for src in (PREV,NOW)]
    check(two[-1]==anchor,'two-NNI anchor')
    yield 'd10',629,'safe_starts_2',*two
    u = one(NOW,'d10-distance-union',score='629',strict_at_radius_three='0')
    before,after = int(u['previous']),int(u['trees'])
    check(int(one(PREV,'d10-distance-union')['trees'])==before and
          before+int(u['additional'])==after==int(u['common_B24'])+int(u['new_since_B24'])
          and int(u['common_B24'])<=two[0],'RF union')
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
