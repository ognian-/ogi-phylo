"""A27/B27 records on the same aligned named tips, score levels and old populations."""
from decimal import Decimal
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A26-B26',PUB/'A27-B27'


def upper(name,columns,previous,prior,current,n):
    def indexed(src):
        out = {}
        for r in rows(src,name):
            if r['box']=='all':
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
    d2 = upper('d2-upper',['box'],'best','A26','best',97)
    check(d2==tuple(int(one(d,'d2-upper',box='all')['best']) for d in (PREV,NOW)),'d2 total')
    yield 'd2',493,'optimal_upper',*d2
    d6 = upper('d6-ledgers',['box','class'],'joint','previous','joint',552)
    check(d6==tuple(int(one(d,'d6-final')['joint']) for d in (PREV,NOW)),'d6 total')
    yield 'd6',853,'optimal_upper',*d6

    boxes = rows(NOW,'d10-boxes')
    b = {r['box']:r['effective'] for r in rows(PREV,'d10-final-boxes')}
    start = int(one(PREV,'d10-final',stage='refreshed')['effective'])
    finish = sum(int(r['effective']) for r in boxes)
    stages = rows(NOW,'d10-frontier')
    check(len(b)==len(boxes)==16 and {r['box']:r['A26'] for r in boxes}==b and
          sum(map(int,b.values()))==start==int(stages[0]['effective']) and
          int(stages[-1]['effective'])==finish and stages[-1]['stage']=='soft','wrong d10 frontier')
    for row in stages:
        check(int(row['effective'])==sum(int(r[row['stage']]) for r in boxes),'unmatched proof stage')
    check(all(int(r['effective'])==min(int(r['best_alone']),int(r['soft'])) and
              int(r['effective'])<=int(r['follow']) for r in boxes),'unmatched box cap')
    yield 'd10',628,'candidate_upper',start,finish

    anchor = int(one(PREV,'b26-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b27-enrich-result',phase='direct',score='629')
    check(anchor==int(new['common']) and int(new['lost'])==0 and
          anchor+int(new['new'])==int(new['total']),'named winner overlap')
    yield 'd10',629,'constructed_lower',anchor,int(new['total'])

    two = [int(one(src,'d10-distance-coverage',score='629',strict_at_radius_two='0')['trees'])
           for src in (PREV,NOW)]
    check(two[-1]==anchor,'two-NNI anchor')
    yield 'd10',629,'safe_starts_2',*two
    u = one(NOW,'d10-distance-union',score='629',strict_at_radius_three='0')
    before,after = int(u['previous']),int(u['trees'])
    check(int(one(PREV,'d10-distance-union')['trees'])==before and
          before+int(u['additional'])==after==int(u['common_B25'])+int(u['new_since_B25'])
          and int(u['common_B25'])<=two[0] and after<=anchor,'RF union')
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
