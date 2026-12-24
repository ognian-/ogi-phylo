"""A28/B28 records on the same aligned named tips, score levels and old populations."""
from decimal import Decimal
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A27-B27',PUB/'A28-B28'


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
    d2 = upper('d2-upper',['box'],'best','A27','best',97)
    check(d2==tuple(int(one(d,'d2-upper',box='all')['best']) for d in (PREV,NOW)),'d2 total')
    yield 'd2',493,'optimal_upper',*d2
    d6 = upper('d6-ledgers',['box','class'],'joint','previous','joint',552)
    check(d6==tuple(int(one(d,'d6-final')['joint']) for d in (PREV,NOW)),'d6 total')
    yield 'd6',853,'optimal_upper',*d6

    boxes = rows(NOW,'d10-cuts-boxes')
    b = {r['box']:r['effective'] for r in rows(PREV,'d10-boxes') if int(r['effective'])}
    start = int(one(PREV,'d10-frontier',stage='soft')['effective'])
    tight = sum(int(r['compatible']) for r in boxes)
    finish = sum(int(r['effective']) for r in boxes)
    stages = rows(NOW,'d10-cuts-union')
    check(len(b)==len(boxes)==11 and {r['box']:r['prior'] for r in boxes}==b and
          sum(map(int,b.values()))==start and sum(int(r['parents']) for r in boxes)==2092,
          'wrong d10 frontier')
    paired = int(one(NOW,'d10-price-stages',panel='all',stage='best')['remaining'])
    check(sum(int(r['paired']) for r in boxes)==paired,'wrong pricing total')
    series = ['prior','paired']+[r['stage'] for r in stages]+['naive','compatible','same','effective']
    for row in stages:
        check(int(row['effective'])==sum(int(r[row['stage']]) for r in boxes),'unmatched proof stage')
    for r in boxes:
        trace = [int(r[k]) for k in series]
        check(trace==sorted(trace,reverse=True) and trace[-1]>=0,'nonmonotone box')
    extra = rows(NOW,'d10-cuts-round')
    check(len({r['rank'] for r in extra})==len(extra)==64 and
          int(stages[-1]['effective'])-tight==sum(int(r['initial'])-int(r['compatible']) for r in extra),
          'unmatched compatible rounding')
    sparse = rows(NOW,'d10-cuts-sparse')
    check(len({r['rank'] for r in sparse})==len(sparse)==16 and
          tight-finish==sum(int(r['initial'])-int(r['effective']) for r in sparse),'unmatched sparse cap')
    yield 'd10',628,'candidate_upper',start,finish

    anchor = int(one(PREV,'b27-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b28-enrich-result',phase='direct',score='629')
    check(anchor==int(new['common']) and int(new['lost'])==0 and
          anchor+int(new['new'])==int(new['total']),'named winner overlap')
    yield 'd10',629,'constructed_lower',anchor,int(new['total'])

    two = [int(one(src,'d10-distance-coverage',score='629',strict_at_radius_two='0')['trees'])
           for src in (PREV,NOW)]
    coverage = one(NOW,'d10-distance-coverage')
    check(two[-1]==anchor and two[0]==int(coverage['previous']) and
          two[0]+int(coverage['additional'])==anchor,'two-NNI anchor')
    yield 'd10',629,'safe_starts_2',*two
    u = one(NOW,'d10-distance-union',score='629',strict_at_radius_three='0')
    before,after = int(u['previous']),int(u['trees'])
    increments = [int(u[name]) for name in ('larger_70','second_33','second_20','both_extra')]
    check(min(increments)>0 and sum(increments)==int(u['additional']),'overlapping graft gains')
    check(int(one(PREV,'d10-distance-union')['trees'])==before and
          before+int(u['additional'])==after==int(u['common_B26'])+int(u['new_since_B26'])
          and int(u['common_B26'])<=two[0] and after+int(u['uncertified_at_three'])==anchor,'RF union')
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
